#include <jewel/ui/controls/range_slider.hpp>

#include <jewel/graphics/box_shape.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/controls/range_util.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

constexpr int kLow = style::RangeSliderView::kLowThumb;
constexpr int kHigh = style::RangeSliderView::kHighThumb;
constexpr int kNoThumb = style::RangeSliderView::kNoThumb;

// 步长：负值与非有限值按 0 处理，方向键因此不再改变取值（而不是反向走）。
float sanitizeStep(float value) noexcept {
    return std::isfinite(value) && value > 0.0f ? value : 0.0f;
}

} // namespace

RangeSlider::RangeSlider() = default;

RangeSlider::RangeSlider(Dispatcher& dispatcher) : Control(dispatcher) {}

RangeSlider::~RangeSlider() = default;

style::RangeSliderView RangeSlider::view() const {
    return style::RangeSliderView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .focused = isFocused(),
        .lowProgress = lowProgress(),
        .highProgress = highProgress(),
        .hoveredThumb = hoveredThumb_,
        .pressedThumb = pressedThumb_,
        .activeThumb = activeThumb_ == Thumb::Low ? kLow : kHigh,
    };
}

float RangeSlider::lowProgress() const noexcept {
    return detail::normalizedProgress(low_, minimum_, maximum_);
}

float RangeSlider::highProgress() const noexcept {
    return detail::normalizedProgress(high_, minimum_, maximum_);
}

RangeSlider& RangeSlider::minimum(float value) {
    setProperty(MinimumKey, value);
    return *this;
}

void RangeSlider::writeMinimum(float value) {
    if (minimum_ == value) {
        return;
    }
    detail::writeRangeMinimum(minimum_, maximum_, value);
    normalizeValues();
    invalidatePaint();
}

RangeSlider& RangeSlider::maximum(float value) {
    setProperty(MaximumKey, value);
    return *this;
}

void RangeSlider::writeMaximum(float value) {
    if (maximum_ == (std::max)(value, minimum_)) {
        return;
    }
    detail::writeRangeMaximum(minimum_, maximum_, value);
    normalizeValues();
    invalidatePaint();
}

RangeSlider& RangeSlider::low(float value) {
    setProperty(LowKey, value);
    return *this;
}

void RangeSlider::writeLow(float value) {
    const float clamped = (std::clamp)(value, minimum_, high_);
    if (low_ == clamped) {
        return;
    }
    low_ = clamped;
    invalidatePaint();
}

RangeSlider& RangeSlider::high(float value) {
    setProperty(HighKey, value);
    return *this;
}

void RangeSlider::writeHigh(float value) {
    const float clamped = (std::clamp)(value, low_, maximum_);
    if (high_ == clamped) {
        return;
    }
    high_ = clamped;
    invalidatePaint();
}

RangeSlider& RangeSlider::step(float value) {
    setProperty(StepKey, value);
    return *this;
}

void RangeSlider::writeStep(float value) { step_ = sanitizeStep(value); }

RangeSlider& RangeSlider::largeStep(float value) {
    setProperty(LargeStepKey, value);
    return *this;
}

void RangeSlider::writeLargeStep(float value) { largeStep_ = sanitizeStep(value); }

void RangeSlider::normalizeValues() {
    // 范围已经保证 minimum <= maximum：先夹下界，再让上界不小于下界。
    low_ = detail::clampToRange(low_, minimum_, maximum_);
    high_ = detail::clampToRange(high_, low_, maximum_);
}

RangeSlider& RangeSlider::onValueChanged(ValueHandler handler) {
    changed_ = std::move(handler);
    return *this;
}

RangeSlider& RangeSlider::activeThumb(Thumb value) {
    if (activeThumb_ == value) {
        return *this;
    }
    activeThumb_ = value;
    invalidatePaint();
    visual_->stateChanged(view());
    return *this;
}

void RangeSlider::setFromInput(Thumb thumb, float value) {
    const float beforeLow = low_;
    const float beforeHigh = high_;
    // 走属性通道：夹取与失效都在那里，几条入口因此不会写出不一样的值。
    if (thumb == Thumb::Low) {
        this->low(value);
    } else {
        this->high(value);
    }
    if ((low_ != beforeLow || high_ != beforeHigh) && changed_) {
        changed_(low_, high_);
    }
}

void RangeSlider::setFromPointer(Thumb thumb, float positionX) {
    const style::RangeSliderGeometry geometry = visual_->geometry(view());
    if (!(geometry.track.width > 0.0f)) {
        return;
    }
    setFromInput(thumb, valueAtX(geometry, positionX));
}

void RangeSlider::stepActive(float delta) {
    const float current = activeThumb_ == Thumb::Low ? low_ : high_;
    setFromInput(activeThumb_, current + delta);
}

void RangeSlider::setInteraction(int hovered, int pressed) {
    if (hoveredThumb_ == hovered && pressedThumb_ == pressed) {
        return;
    }
    hoveredThumb_ = hovered;
    pressedThumb_ = pressed;
    invalidatePaint();
    visual_->stateChanged(view());
}

int RangeSlider::thumbAt(const style::RangeSliderGeometry& geometry,
                         Point position) const noexcept {
    const bool inLow = geometry.lowThumb.contains(position);
    const bool inHigh = geometry.highThumb.contains(position);
    if (inLow != inHigh) {
        return inLow ? kLow : kHigh;
    }
    const float lowCenter = geometry.lowThumb.x + geometry.lowThumb.width * 0.5f;
    const float highCenter = geometry.highThumb.x + geometry.highThumb.width * 0.5f;
    // 两个拇指重合：按中心左右分——往右拖上界、往左拖下界，正好把区间向两边张开。
    if (std::abs(lowCenter - highCenter) < 0.001f) {
        return position.x >= lowCenter ? kHigh : kLow;
    }
    // 都不在拇指矩形里（点在 44 DIP 触摸行的上下边缘或两拇指之间）：按水平距离取近的。
    const float right = geometry.track.x + geometry.track.width;
    const float pointerX = (std::clamp)(position.x, geometry.track.x, right);
    return std::abs(pointerX - lowCenter) <= std::abs(pointerX - highCenter) ? kLow : kHigh;
}

float RangeSlider::valueAtX(const style::RangeSliderGeometry& geometry,
                            float x) const noexcept {
    if (!(geometry.track.width > 0.0f)) {
        return minimum_;
    }
    const float ratio = (std::clamp)((x - geometry.track.x) / geometry.track.width, 0.0f, 1.0f);
    return minimum_ + ratio * (maximum_ - minimum_);
}

Size RangeSlider::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void RangeSlider::paint(PaintContext& context) { visual_->paint(context, view()); }

void RangeSlider::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    const style::RangeSliderGeometry geometry = visual_->geometry(view());
    if (args.action == PointerAction::Enter) {
        const int thumb = draggingThumb_ >= 0 ? draggingThumb_
                                              : thumbAt(geometry, args.position);
        setInteraction(thumb, draggingThumb_ >= 0 ? draggingThumb_ : kNoThumb);
        return;
    }
    if (args.action == PointerAction::Leave) {
        // 拖着的时候指针离开控件是常态：状态留在按下，值继续跟手。
        if (draggingThumb_ < 0) {
            setInteraction(kNoThumb, kNoThumb);
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：拖动到此为止，值留在取消的地方。
        if (draggingThumb_ < 0) {
            return;
        }
        draggingThumb_ = kNoThumb;
        releasePointer();
        setInteraction(kNoThumb, kNoThumb);
        args.handled = true;
        return;
    }
    // 拖动期间指针被捕获，事件仍以自己为目标送达，所以只认 Target 阶段。移动事件不带
    // 按键（`button` 是 None），因此它必须排在按键判断之前。
    if (args.action == PointerAction::Move) {
        if (draggingThumb_ < 0) {
            const int thumb = localBounds().contains(args.position)
                                  ? thumbAt(geometry, args.position)
                                  : kNoThumb;
            setInteraction(thumb, kNoThumb);
            return;
        }
        args.handled = true;
        setFromPointer(draggingThumb_ == kLow ? Thumb::Low : Thumb::High, args.position.x);
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        const int thumb = thumbAt(geometry, args.position);
        activeThumb(thumb == kLow ? Thumb::Low : Thumb::High);
        draggingThumb_ = thumb;
        capturePointer();
        setInteraction(thumb, thumb);
        // 按下的拇指直接落到指针那里（与 Slider 同手感）。
        setFromPointer(activeThumb_, args.position.x);
        return;
    }
    if (args.action == PointerAction::Up) {
        if (draggingThumb_ < 0) {
            return;
        }
        args.handled = true;
        const Thumb thumb = draggingThumb_ == kLow ? Thumb::Low : Thumb::High;
        const int hovered = localBounds().contains(args.position)
                                ? thumbAt(geometry, args.position)
                                : kNoThumb;
        draggingThumb_ = kNoThumb;
        releasePointer();
        setInteraction(hovered, kNoThumb);
        setFromPointer(thumb, args.position.x);
    }
}

void RangeSlider::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Left:
    case KeyCode::Down:
        stepActive(-step_);
        break;
    case KeyCode::Right:
    case KeyCode::Up:
        stepActive(step_);
        break;
    case KeyCode::PageDown:
        stepActive(-largeStep_);
        break;
    case KeyCode::PageUp:
        stepActive(largeStep_);
        break;
    case KeyCode::Home:
        setFromInput(activeThumb_, minimum_);
        break;
    case KeyCode::End:
        setFromInput(activeThumb_, maximum_);
        break;
    case KeyCode::Tab: {
        // 两个拇指共用一个焦点停靠点：Tab 在它们之间走，走到末端才把焦点交出去。
        const bool shift = hasModifier(args.modifiers, Modifier::Shift);
        if (shift) {
            if (activeThumb_ == Thumb::High) {
                activeThumb(Thumb::Low);
                args.handled = true;
            }
        } else if (activeThumb_ == Thumb::Low) {
            activeThumb(Thumb::High);
            args.handled = true;
        }
        return;
    }
    default:
        return;
    }
    args.handled = true;
}

void RangeSlider::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    invalidatePaint();
    visual_->stateChanged(view());
}

Shape RangeSlider::surfaceGeometry() const {
    // 整行可点：轨道上下都是触摸目标。
    return rectShape(localBounds(), CornerRadii{});
}

void RangeSlider::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onValueChanged([command](float, float) { command(); });
}

void RangeSlider::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, MinimumKey, minimum_);
    addProperty(properties, MaximumKey, maximum_);
    addProperty(properties, LowKey, low_);
    addProperty(properties, HighKey, high_);
    addProperty(properties, StepKey, step_);
    addProperty(properties, LargeStepKey, largeStep_);
}

std::shared_ptr<const detail::ElementPayload> RangeSlider::snapshotPayload() const {
    // 回调是行为不是值：键无法比较 `std::function`，因此随载荷走。
    auto payload = std::make_shared<detail::RangeSliderPayload>();
    payload->onValueChanged = changed_;
    return payload;
}

void RangeSlider::applyElement(const detail::ElementPayload& payload) {
    if (const auto* slider = dynamic_cast<const detail::RangeSliderPayload*>(&payload)) {
        onValueChanged(slider->onValueChanged);
    }
}

} // namespace jewel
