#include <jewel/ui/controls/toggle_switch.hpp>

#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

const char* nameOf(ToggleSwitch::CommonState state) noexcept {
    switch (state) {
    case ToggleSwitch::CommonState::Normal:
        return "Normal";
    case ToggleSwitch::CommonState::PointerOver:
        return "PointerOver";
    case ToggleSwitch::CommonState::Pressed:
        return "Pressed";
    }
    return "Normal";
}

const char* nameOf(ToggleSwitch::FocusState state) noexcept {
    return state == ToggleSwitch::FocusState::Focused ? "Focused" : "Unfocused";
}

const char* nameOf(ToggleSwitch::CheckState state) noexcept {
    return state == ToggleSwitch::CheckState::On ? "On" : "Off";
}

} // namespace

ToggleSwitch::ToggleSwitch(Dispatcher& dispatcher) : Control(dispatcher) {}

VisualStateManager ToggleSwitch::buildStates() {
    // 三组互不干扰：悬停/按下、焦点、勾选可以同时成立。状态名保留下来供模板分支与诊断，
    // "这个状态该长什么样"则交给外观实现。
    return VisualStateManager::builder("ToggleSwitch")
        .group(StateGroupDecl<CommonState>("CommonStates", CommonState::Normal)
                   .names([](CommonState state) { return std::string(nameOf(state)); }))
        .group(StateGroupDecl<FocusState>("FocusStates", FocusState::Unfocused)
                   .names([](FocusState state) { return std::string(nameOf(state)); }))
        .group(StateGroupDecl<CheckState>("CheckStates", CheckState::Off)
                   .names([](CheckState state) { return std::string(nameOf(state)); }))
        .onChange([this] {
            invalidatePaint();
            // 状态变了才通知实现：它自己按快照差异决定起哪些过渡。
            visual_->stateChanged(view());
        })
        .build();
}

style::ToggleSwitchView ToggleSwitch::view() const {
    const CommonState state = states_.currentState<CommonState>();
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
    setProperty(CheckedKey, value);
    return *this;
}

void ToggleSwitch::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    // 还没上屏时没有时钟，`animateVisual()` 会直接落到终点，因此不需要在这里特判。
    states_.goToState(value ? CheckState::On : CheckState::Off);
    invalidatePaint();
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

void ToggleSwitch::paint(PaintContext& context) { visual_->paint(context, view()); }

void ToggleSwitch::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter) {
        states_.goToState(isPressed() ? CommonState::Pressed : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        states_.goToState(CommonState::Normal);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了：抬起不会再来，按下态收回去也不算切换。
        states_.goToState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        args.handled = true;
        states_.goToState(CommonState::Pressed);
        return;
    }
    if (args.action == PointerAction::Up) {
        const bool inside = localBounds().contains(args.position);
        states_.goToState(inside ? CommonState::PointerOver : CommonState::Normal);
        if (inside) {
            toggle();
        }
        args.handled = true;
    }
}

void ToggleSwitch::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        toggle();
        args.handled = true;
    }
}

void ToggleSwitch::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
}

void ToggleSwitch::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onToggled([command](bool) { command(); });
}

void ToggleSwitch::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, CheckedKey, checked_);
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
