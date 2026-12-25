#include <jewel/ui/controls/scroll_bar.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/element_internal.hpp"

namespace jewel {

namespace {

float finiteThickness(float value) {
    return std::isfinite(value) ? (std::max)(value, 0.0f) : 0.0f;
}

} // namespace

ScrollBar::ScrollBar() = default;

ScrollBar::ScrollBar(Dispatcher& dispatcher) : Control(dispatcher) {}

ScrollBar::~ScrollBar() = default;

ScrollBar& ScrollBar::orientation(Orientation value) {
    if (orientation_ == value) {
        return *this;
    }
    orientation_ = value;
    // 主轴换了，厚度就换到另一条轴上。
    invalidateMeasure();
    return *this;
}

ScrollBar& ScrollBar::value(float value) {
    // 宿主写回的通道：夹取值域但不再回调，否则内容与滚动条会互相推。
    const float next = std::clamp(value, minimum_, (std::max)(maximum_, minimum_));
    if (value_ == next) {
        return *this;
    }
    value_ = next;
    invalidatePaint();
    return *this;
}

ScrollBar& ScrollBar::minimum(float value) {
    if (minimum_ == value) {
        return *this;
    }
    minimum_ = value;
    value_ = std::clamp(value_, minimum_, (std::max)(maximum_, minimum_));
    invalidatePaint();
    return *this;
}

ScrollBar& ScrollBar::maximum(float value) {
    if (maximum_ == value) {
        return *this;
    }
    maximum_ = value;
    value_ = std::clamp(value_, minimum_, (std::max)(maximum_, minimum_));
    invalidatePaint();
    return *this;
}

ScrollBar& ScrollBar::viewportSize(float value) {
    if (viewportSize_ == value) {
        return *this;
    }
    viewportSize_ = value;
    // 滑块占比变了，命中区域也跟着变，但布局不变。
    invalidatePaint();
    return *this;
}

ScrollBar& ScrollBar::thickness(float value) {
    const float next = finiteThickness(value);
    if (thickness_.has_value() && *thickness_ == next) {
        return *this;
    }
    thickness_ = next;
    invalidateMeasure();
    return *this;
}

ScrollBar& ScrollBar::thumbBrush(Brush value) {
    if (thumbBrush_ == value) {
        return *this;
    }
    thumbBrush_ = std::move(value);
    invalidatePaint();
    return *this;
}

float ScrollBar::thickness() const noexcept {
    return thickness_ ? *thickness_ : visual_->thickness(theme());
}

void ScrollBar::writeOrientation(Orientation value) { orientation(value); }
void ScrollBar::writeValue(float value) { this->value(value); }
void ScrollBar::writeMinimum(float value) { minimum(value); }
void ScrollBar::writeMaximum(float value) { maximum(value); }
void ScrollBar::writeViewportSize(float value) { viewportSize(value); }

std::shared_ptr<const detail::ElementPayload> ScrollBar::snapshotPayload() const {
    return std::make_shared<detail::EventPayload>(nullptr, TypeId{},
        [handler = valueChanged_](Widget& widget) {
            dynamic_cast<ScrollBar&>(widget).onValueChanged(handler);
        });
}

void ScrollBar::onValueChanged(std::function<void(float)> handler) {
    valueChanged_ = std::move(handler);
}

void ScrollBar::setValue(float value, bool notify) {
    const float next = std::clamp(value, minimum_, (std::max)(maximum_, minimum_));
    if (value_ == next) {
        return;
    }
    value_ = next;
    invalidatePaint();
    if (notify && valueChanged_) {
        valueChanged_(value_);
    }
}

style::ScrollBarView ScrollBar::view() const {
    return style::ScrollBarView{
        .theme = theme(),
        .bounds = Rect{0.0f, 0.0f, layoutBounds().width, layoutBounds().height},
        .dpiScale = dpiScale(),
        .thumbBrush = thumbBrush_,
        .vertical = orientation_ == Orientation::Vertical,
        .minimum = minimum_,
        .maximum = maximum_,
        .viewportSize = viewportSize_,
        .value = value_,
        .enabled = isEnabled(),
        .hovered = isPointerOver(),
        .pressed = dragging_,
    };
}

Size ScrollBar::measure(Size availableSize) {
    (void)availableSize;
    // 主轴长度由容器决定，交叉轴只报厚度。
    const float cross = thickness();
    return orientation_ == Orientation::Vertical ? Size{cross, 0.0f} : Size{0.0f, cross};
}

void ScrollBar::paint(PaintContext& context) {
    const style::ScrollBarView snapshot = view();
    visual_->stateChanged(snapshot);
    visual_->paint(context, snapshot);
}

void ScrollBar::onPointerEvent(PointerEventArgs& args) {
    // 拖动期间指针被捕获，事件仍以自己为目标送达，所以只认 Target 阶段。
    if (args.phase != RoutingPhase::Target) {
        return;
    }
    const bool vertical = orientation_ == Orientation::Vertical;
    if (args.action == PointerAction::Move) {
        if (!dragging_) {
            return;
        }
        const float along =
            vertical ? args.position.y - dragPointer_.y : args.position.x - dragPointer_.x;
        setValue(dragValue_ + along * dragScale_, true);
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        if (!dragging_) {
            return;
        }
        dragging_ = false;
        releasePointer();
        invalidatePaint();
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：拖动到此为止，值留在取消的地方。
        if (!dragging_) {
            return;
        }
        dragging_ = false;
        releasePointer();
        invalidatePaint();
        args.handled = true;
        return;
    }
    if (args.action != PointerAction::Down || args.button != PointerButton::Left) {
        return;
    }

    const style::ScrollBarView snapshot = view();
    const style::ScrollBarGeometry geometry = visual_->geometry(snapshot);
    if (geometry.track.isEmpty() || !geometry.track.contains(args.position)) {
        return;
    }
    const float trackLength = vertical ? geometry.track.height : geometry.track.width;
    const float thumbLength = vertical ? geometry.thumb.height : geometry.thumb.width;
    const float travel = trackLength - thumbLength;
    if (!geometry.thumb.isEmpty() && geometry.thumb.contains(args.position)) {
        dragging_ = true;
        dragPointer_ = args.position;
        dragValue_ = value_;
        // 滑块走多远对应值走多远：比例就是"值域 ÷ 滑块行程"。
        dragScale_ = travel > 0.0f ? (maximum_ - minimum_) / travel : 0.0f;
        capturePointer();
        invalidatePaint();
        args.handled = true;
        return;
    }
    // 点轨道空白处翻一屏，方向由落点在滑块哪边决定。
    const float pointerAlong = vertical ? args.position.y : args.position.x;
    const float thumbAlong = vertical ? geometry.thumb.y : geometry.thumb.x;
    const bool forward = pointerAlong > thumbAlong;
    setValue(value_ + (forward ? viewportSize_ : -viewportSize_), true);
    args.handled = true;
}

} // namespace jewel
