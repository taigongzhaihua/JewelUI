#include <jewel/ui/controls/toggle_switch.hpp>

#include <utility>

#include "ui/behaviors/activation.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

ToggleSwitch::ToggleSwitch(Dispatcher& dispatcher) : Control(dispatcher) {}

void ToggleSwitch::setCommonState(CommonState value) {
    if (commonState_ != value) {
        commonState_ = value;
        invalidatePaint();
        visual_->stateChanged(view());
    }
}

style::ToggleSwitchView ToggleSwitch::view() const {
    const CommonState state = commonState_;
    return style::ToggleSwitchView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .checked = checked_,
    };
}

ToggleSwitch& ToggleSwitch::checked(bool value) {
    setProperty(CheckedProperty, value);
    return *this;
}

void ToggleSwitch::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    invalidatePaint();
    if (isAttached()) {
        visual_->stateChanged(view());
    }
}

void ToggleSwitch::toggle() {
    checked(!checked_);
    if (toggled_) {
        toggled_(checked_);
    }
}

ToggleSwitch& ToggleSwitch::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

Size ToggleSwitch::measure(Size availableSize) {
    return visual_->measure(view(), availableSize);
}

void ToggleSwitch::paint(PaintContext& context) {
    const auto snapshot = view();
    if (!isAttached()) {
        visual_->stateChanged(snapshot);
    }
    visual_->paint(context, snapshot);
}

void ToggleSwitch::onPointerEvent(PointerEventArgs& args) {
    detail::handlePress<&ToggleSwitch::setCommonState>(*this, args, [this] { toggle(); });
}

void ToggleSwitch::onKeyEvent(KeyEventArgs& args) {
    if (detail::targetKeyDown(*this, args) && detail::activationKey(args.code)) {
        toggle();
        args.handled = true;
    }
}

void ToggleSwitch::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    if (detail::updateFocusState(*this, focusState_)) {
        visual_->stateChanged(view());
    }
}

void ToggleSwitch::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onToggled([command](bool) { command(); });
}

void ToggleSwitch::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, CheckedProperty, checked_);
}

std::shared_ptr<const detail::ElementPayload> ToggleSwitch::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::ToggleSwitchPayload>();
    payload->onToggled = toggled_;
    return payload;
}

void ToggleSwitch::applyElement(const detail::ElementPayload& payload) {
    if (const auto* toggle = dynamic_cast<const detail::ToggleSwitchPayload*>(&payload)) {
        onToggled(toggle->onToggled);
    }
}

} // namespace jewel
