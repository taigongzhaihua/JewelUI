#include <jewel/ui/controls/chip.hpp>

#include <string_view>
#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

const char* nameOf(Chip::CheckState state) noexcept {
    return state == Chip::CheckState::Checked ? "Checked" : "Unchecked";
}

// 唯一被控件认识、并且带行为的样式名：其余名字都只是"包自己的外观名字"。
constexpr std::string_view kFilterVariant = "filter";

} // namespace

Chip::Chip(std::string text) : Button(std::move(text)) {}

Chip::Chip(Dispatcher& dispatcher) : Button(dispatcher) {}

VisualStateManager Chip::buildStates() {
    // 只声明勾选这一组：悬停/按下/焦点由基类的状态组负责，两组各自通知同一个外观实现，
    // 因此勾选与按压可以同时成立、过渡互不打断。
    return VisualStateManager::builder("Chip")
        .group(StateGroupDecl<CheckState>("CheckStates", CheckState::Unchecked)
                   .names([](CheckState state) { return std::string(nameOf(state)); }))
        .onChange([this] {
            invalidatePaint();
            // 状态变了才通知实现：它自己按快照差异决定起哪些过渡。
            visualStateChanged();
        })
        .build();
}

bool Chip::toggleable() const noexcept {
    // "能不能切换"是行为，不是外观，设计包没有地方表达它——因此这一个名字由控件解释；
    // 空字符串、默认的 "assist" 与认识不了的名字都只当点击。
    return variant() == kFilterVariant;
}

style::ChipView Chip::view() const {
    const CommonState state = commonState();
    return style::ChipView{
        .theme = theme(),
        .text = text(),
        .bounds = localBounds(),
        .contentBounds = contentSlot(),
        .dpiScale = dpiScale(),
        // 样式名原样交给包：框架不认识 "assist" 这些名字，也就不该替包解释。
        .variant = variant(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .checked = checked_,
    };
}

Chip& Chip::checked(bool value) {
    setProperty(IsCheckedKey, value);
    return *this;
}

void Chip::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    // 勾选也是一组视觉状态：切过去，外观实现自己决定这一段怎么过渡。
    checkStates_.goToState(value ? CheckState::Checked : CheckState::Unchecked);
    // 选中会多画一个 16 DIP 的对勾并占掉 24 DIP 的宽度，因此不只是重绘，还要重测。
    invalidateMeasure();
}

void Chip::toggle() {
    checked(!checked_);
    if (toggled_) {
        toggled_(checked_);
    }
}

Chip& Chip::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

void Chip::performClick() {
    if (!isEnabled()) {
        return;
    }
    // 用户作用于可切换的芯片 = 切换 + 点击：先改状态，点击处理器看到的已经是新状态。
    if (toggleable()) {
        toggle();
    }
    Button::performClick();
}

Size Chip::measure(Size availableSize) {
    // 挂载后的内容住在 `children()` 里：元素通道的 `content()` 只在声明式构建期非空，
    // 协调器挂载写的是子列表。因此按子控件测量（与 `Card` 同一条路），内边距留给
    // `measureWidget` 统一加回，这里加一次就重复了。
    std::optional<Size> measured;
    if (!children().empty()) {
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void Chip::paint(PaintContext& context) { visual_->paint(context, view()); }

void Chip::visualStateChanged() { visual_->stateChanged(view()); }

void Chip::visualPressed(Point position) { visual_->pressed(view(), position); }

void Chip::visualReleased() { visual_->released(view()); }

void Chip::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 命令描述的是"用户作用于它"：可切换的芯片上这一下就是切换（与 `ToggleButton`
    // 同一条路）；assist 芯片只是一个按钮，命令接到点击上。声明式构建先写属性、后给
    // 命令，因此这里读到的样式名已经是最终值。
    if (toggleable()) {
        onToggled([command](bool) { command(); });
        return;
    }
    Button::applyCommand(command);
}

void Chip::collectProperties(std::vector<PropertyEntry>& properties) const {
    Button::collectProperties(properties);
    addProperty(properties, IsCheckedKey, checked_);
}

std::shared_ptr<const detail::ElementPayload> Chip::snapshotPayload() const {
    auto payload = std::make_shared<detail::ChipPayload>();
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

void Chip::applyElement(const detail::ElementPayload& payload) {
    if (const auto* chip = dynamic_cast<const detail::ChipPayload*>(&payload)) {
        onToggled(chip->onToggled);
    }
    // 派生载荷也是按钮载荷：点击处理器走基类那条路径。
    Button::applyElement(payload);
}

} // namespace jewel
