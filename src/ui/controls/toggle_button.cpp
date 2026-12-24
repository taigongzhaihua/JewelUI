#include <jewel/ui/controls/toggle_button.hpp>

#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

ToggleButton::ToggleButton(std::string text) : Button(std::move(text)) {}

ToggleButton::ToggleButton(Dispatcher& dispatcher) : Button(dispatcher) {}

style::ToggleButtonView ToggleButton::view() const {
    const CommonState state = commonState();
    return style::ToggleButtonView{
        .theme = theme(),
        .text = text(),
        .bounds = localBounds(),
        .contentBounds = contentSlot(),
        .dpiScale = dpiScale(),
        // 样式名原样交给包：框架不认识 "outlined" 这些名字，也就不该替包解释。
        .variant = variant(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .checked = checked_,
    };
}

ToggleButton& ToggleButton::checked(bool value) {
    setProperty(IsCheckedProperty, value);
    return *this;
}

void ToggleButton::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    invalidatePaint();
    if (isAttached()) {
        visualStateChanged();
    }
}

void ToggleButton::toggle() {
    checked(!checked_);
    if (toggled_) {
        toggled_(checked_);
    }
}

ToggleButton& ToggleButton::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

void ToggleButton::performClick() {
    if (!isEnabled()) {
        return;
    }
    // 用户作用于切换按钮 = 切换 + 点击：先改状态，点击处理器看到的已经是新状态。
    toggle();
    Button::performClick();
}

Size ToggleButton::measure(Size availableSize) {
    std::optional<Size> measured;
    if (!children().empty()) {
        // 内容子元素自带尺寸；按钮只保证自己的最小尺寸。
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void ToggleButton::paint(PaintContext& context) { visual_->paint(context, view()); }

void ToggleButton::visualStateChanged() { visual_->stateChanged(view()); }

void ToggleButton::visualPressed(Point position) { visual_->pressed(view(), position); }

void ToggleButton::visualReleased() { visual_->released(view()); }

void ToggleButton::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 命令描述的是"用户作用于它"：切换按钮上这一下就是切换。
    onToggled([command](bool) { command(); });
}

template <>
void detail::collectControlValues(const ToggleButton& button, std::vector<PropertyEntry>& properties) {
    collectControlValues(static_cast<const Button&>(button), properties);
    addProperty(properties, ToggleButton::IsCheckedProperty, button.checked());
}

template JEWEL_API detail::PropertyPipe::PropertyPipe(const ToggleButton&);

void ToggleButton::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::collectControlValues(*this, properties);
}

std::shared_ptr<const detail::ElementPayload> ToggleButton::snapshotPayload() const {
    auto payload = std::make_shared<detail::ToggleButtonPayload>();
    payload->captureClick(*this);
    payload->onToggled = toggled_;
    return payload;
}

void ToggleButton::applyElement(const detail::ElementPayload& payload) {
    if (const auto* toggle = dynamic_cast<const detail::ToggleButtonPayload*>(&payload)) {
        onToggled(toggle->onToggled);
    }
    // 派生载荷也是按钮载荷：点击处理器走基类那条路径。
    Button::applyElement(payload);
}

} // namespace jewel
