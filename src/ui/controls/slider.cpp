#include <jewel/ui/controls/slider.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/properties.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/controls/range_util.hpp"
#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

namespace {
void collectSliderValues(const Slider& slider, std::vector<PropertyEntry>& entries) {
    detail::snapshotProperties(slider, entries, Slider::MinimumProperty, Slider::MaximumProperty,
                               Slider::ValueProperty, Slider::StepProperty, Slider::LargeStepProperty);
}
} // namespace

detail::PropertyPipe::PropertyPipe(const Slider& widget)
    : PropertyPipe(widget, typeid(widget) == typeid(Slider) ? &PropertyDefaults::seed<Slider>() : nullptr) {
    if (data_->properties) {
        collectSliderValues(widget, entries_);
    }
}

namespace {

// 步长：负值与非有限值按 0 处理，方向键因此不再改变取值（而不是反向走）。
float sanitizeStep(float value) noexcept {
    return std::isfinite(value) && value > 0.0f ? value : 0.0f;
}

} // namespace

Slider::Slider() = default;

Slider::Slider(Dispatcher& dispatcher) : Control(dispatcher) {}

Slider::~Slider() = default;

void Slider::setCommonState(CommonState value) {
    if (commonState_ != value) {
        commonState_ = value;
        invalidatePaint();
        visual_->stateChanged(view());
    }
}

style::SliderView Slider::view() const {
    const CommonState state = commonState_;
    return style::SliderView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed || dragging_,
        .focused = isFocused(),
        .progress = progress(),
    };
}

float Slider::progress() const noexcept {
    return detail::normalizedProgress(value_, minimum_, maximum_);
}

Slider& Slider::minimum(float value) {
    setProperty(MinimumProperty, value);
    return *this;
}

void Slider::writeMinimum(float value) {
    if (minimum_ == value) {
        return;
    }
    detail::writeRangeMinimum(minimum_, maximum_, value);
    clampValue();
    invalidatePaint();
}

Slider& Slider::maximum(float value) {
    setProperty(MaximumProperty, value);
    return *this;
}

void Slider::writeMaximum(float value) {
    if (maximum_ == (std::max)(value, minimum_)) {
        return;
    }
    detail::writeRangeMaximum(minimum_, maximum_, value);
    clampValue();
    invalidatePaint();
}

Slider& Slider::value(float value) {
    setProperty(ValueProperty, value);
    return *this;
}

void Slider::writeValue(float value) {
    const float clamped = detail::clampToRange(value, minimum_, maximum_);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    invalidatePaint();
}

Slider& Slider::step(float value) {
    setProperty(StepProperty, value);
    return *this;
}

void Slider::writeStep(float value) {
    step_ = sanitizeStep(value);
}

Slider& Slider::largeStep(float value) {
    setProperty(LargeStepProperty, value);
    return *this;
}

void Slider::writeLargeStep(float value) {
    largeStep_ = sanitizeStep(value);
}

void Slider::clampValue() {
    value_ = detail::clampToRange(value_, minimum_, maximum_);
}

Slider& Slider::onValueChanged(ValueHandler handler) {
    changed_ = std::move(handler);
    return *this;
}

void Slider::setFromInput(float value) {
    const float before = value_;
    // 走属性通道：夹取与失效都在那里，两条入口因此不会写出不一样的值。
    this->value(value);
    if (value_ != before && changed_) {
        changed_(value_);
    }
}

void Slider::setFromPointer(float positionX) {
    const style::SliderGeometry geometry = visual_->geometry(view());
    if (!(geometry.track.width > 0.0f)) {
        return;
    }
    // 拇指中心沿轨道从一端走到另一端：指针落在哪儿就是哪个比例。
    const float ratio = (std::clamp)((positionX - geometry.track.x) / geometry.track.width, 0.0f,
                                    1.0f);
    setFromInput(minimum_ + ratio * (maximum_ - minimum_));
}

Size Slider::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void Slider::paint(PaintContext& context) {
    visual_->paint(context, view());
}

void Slider::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter) {
        setCommonState(isPressed() || dragging_ ? CommonState::Pressed
                                                   : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        // 拖着的时候指针离开控件是常态：状态留在按下，值继续跟手。
        if (!dragging_) {
            setCommonState(CommonState::Normal);
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：拖动到此为止，值留在取消的地方。
        if (!dragging_) {
            return;
        }
        dragging_ = false;
        releasePointer();
        setCommonState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        args.handled = true;
        return;
    }
    // 拖动期间指针被捕获，事件仍以自己为目标送达，所以只认 Target 阶段。移动事件不带
    // 按键（`button` 是 None），因此它必须排在按键判断之前。
    if (args.action == PointerAction::Move) {
        if (!dragging_) {
            return;
        }
        args.handled = true;
        setFromPointer(args.position.x);
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        dragging_ = true;
        // 轨道上任意一点按下都直接落到那一点（MD3 / WPF 的滑杆都是这个手感）。
        setCommonState(CommonState::Pressed);
        capturePointer();
        setFromPointer(args.position.x);
        return;
    }
    if (args.action == PointerAction::Up) {
        if (!dragging_) {
            return;
        }
        dragging_ = false;
        releasePointer();
        args.handled = true;
        setFromPointer(args.position.x);
        setCommonState(localBounds().contains(args.position) ? CommonState::PointerOver
                                                              : CommonState::Normal);
    }
}

void Slider::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    switch (args.code) {
    case KeyCode::Left:
    case KeyCode::Down:
        setFromInput(value_ - step_);
        break;
    case KeyCode::Right:
    case KeyCode::Up:
        setFromInput(value_ + step_);
        break;
    case KeyCode::PageDown:
        setFromInput(value_ - largeStep_);
        break;
    case KeyCode::PageUp:
        setFromInput(value_ + largeStep_);
        break;
    case KeyCode::Home:
        setFromInput(minimum_);
        break;
    case KeyCode::End:
        setFromInput(maximum_);
        break;
    default:
        return;
    }
    args.handled = true;
}

void Slider::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    const auto next = isFocused() ? FocusState::Focused : FocusState::Unfocused;
    if (focusState_ != next) {
        focusState_ = next;
        invalidatePaint();
        visual_->stateChanged(view());
    }
}

Shape Slider::surfaceGeometry() const {
    // 整行可点：轨道上下都是触摸目标。
    return rectShape(localBounds(), CornerRadii{});
}

void Slider::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onValueChanged([command](float) { command(); });
}

void Slider::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    collectSliderValues(*this, properties);
}

std::shared_ptr<const detail::ElementPayload> Slider::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::SliderPayload>();
    payload->onValueChanged = changed_;
    return payload;
}

void Slider::applyElement(const detail::ElementPayload& payload) {
    if (const auto* slider = dynamic_cast<const detail::SliderPayload*>(&payload)) {
        onValueChanged(slider->onValueChanged);
    }
}

} // namespace jewel
