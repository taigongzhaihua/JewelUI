#include <jewel/ui/controls/toggle_button.hpp>

#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

const char* nameOf(ToggleButton::CheckState state) noexcept {
    return state == ToggleButton::CheckState::Checked ? "Checked" : "Unchecked";
}

} // namespace

ToggleButton::ToggleButton(std::string text) : Button(std::move(text)) {}

ToggleButton::ToggleButton(Dispatcher& dispatcher) : Button(dispatcher) {}

VisualStateManager ToggleButton::buildStates() {
    // 只声明勾选这一组：悬停/按下/焦点由基类的状态组负责，两组各自通知同一个外观实现，
    // 因此勾选与按压可以同时成立、过渡互不打断。
    return VisualStateManager::builder("ToggleButton")
        .group(StateGroupDecl<CheckState>("CheckStates", CheckState::Unchecked)
                   .names([](CheckState state) { return std::string(nameOf(state)); }))
        .onChange([this] {
            invalidatePaint();
            // 状态变了才通知实现：它自己按快照差异决定起哪些过渡。
            visualStateChanged();
        })
        .build();
}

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
    setProperty(IsCheckedKey, value);
    return *this;
}

void ToggleButton::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    // 勾选也是一组视觉状态：切过去，外观实现自己决定这一段怎么过渡。
    checkStates_.goToState(checked_ ? CheckState::Checked : CheckState::Unchecked);
    invalidatePaint();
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
    if (content().isValid()) {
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

void ToggleButton::collectProperties(std::vector<PropertyEntry>& properties) const {
    Button::collectProperties(properties);
    addProperty(properties, IsCheckedKey, checked_);
}

std::shared_ptr<const detail::ElementPayload> ToggleButton::snapshotPayload() const {
    auto payload = std::make_shared<detail::ToggleButtonPayload>();
    // 点击处理器住在基类的载荷里（控件没有能比较 `std::function` 的键，回调只能随载荷走），
    // 这里把它抄进派生载荷，重建时才不会丢。
    if (const std::shared_ptr<const detail::ElementPayload> base = Button::snapshotPayload()) {
        if (const auto* button = dynamic_cast<const detail::ButtonPayload*>(base.get())) {
            payload->onClick = button->onClick;
        }
    }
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
