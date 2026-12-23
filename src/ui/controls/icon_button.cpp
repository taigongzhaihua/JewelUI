#include <jewel/ui/controls/icon_button.hpp>

#include <jewel/ui/controls/vector_image.hpp>

#include <algorithm>
#include <utility>

#include "ui/element_payloads.hpp"

namespace jewel {

IconButton::IconButton(Element icon) : Button(std::move(icon)) {}

IconButton::IconButton(Dispatcher& dispatcher) : Button(dispatcher) {}

style::IconButtonView IconButton::view() const {
    const CommonState state = commonState();
    return style::IconButtonView{
        .theme = theme(),
        .bounds = localBounds(),
        .contentBounds = contentSlot(),
        .dpiScale = dpiScale(),
        // 样式名原样交给包：框架不认识 "filled" 这些名字，也就不该替包解释。
        .variant = variant(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .checked = checked_,
    };
}

IconButton& IconButton::toggleable(bool value) {
    setProperty(ToggleableProperty, value);
    return *this;
}

void IconButton::writeToggleable(bool value) {
    toggleable_ = value;
}

IconButton& IconButton::checked(bool value) {
    setProperty(IsCheckedProperty, value);
    return *this;
}

void IconButton::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    invalidatePaint();
    if (isAttached()) {
        visualStateChanged();
    }
}

void IconButton::toggle() {
    checked(!checked_);
    if (toggled_) {
        toggled_(checked_);
    }
}

IconButton& IconButton::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

void IconButton::performClick() {
    if (!isEnabled()) {
        return;
    }
    // 只有可选中形态才在用户操作时切换；普通动作按钮只执行点击。
    if (toggleable_) {
        toggle();
    }
    Button::performClick();
}

Size IconButton::measure(Size availableSize) {
    // 挂载后的图标住在 `children()` 里：元素通道的 `content()` 只在声明式构建期非空，
    // 协调器挂载写的是子列表。因此按子控件测量（与 `Chip` 同一条路），内边距留给
    // `measureWidget` 统一加回，这里加一次就重复了。
    std::optional<Size> measured;
    if (!children().empty()) {
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void IconButton::arrange(Rect finalRect) {
    (void)finalRect;
    // 图标按自己的期望尺寸居中，而不是撑满内边距盒：24 DIP 的图标放进 40 DIP 的容器里
    // 应该四周各留 8 DIP，撑满会把它放大到 40 并贴住边缘。
    const Rect slot = contentSlot();
    for (const Ref<Widget>& child : children()) {
        // 图标只是按钮的内容：指针事件归按钮。子控件默认也会成为命中目标，按在图标上
        // 事件就到不了按钮的 Target 阶段，按钮因此永远收不到点击。
        child->hitTestVisible(false);
        // 焦点也归按钮：图标不该在 Tab 序列里多出一个停靠点（整只控件只有一个）。
        if (auto* control = dynamic_cast<Control*>(child.get())) {
            control->focusable(false);
        }
        const Size wanted = child->margin().grow(child->desiredSize());
        const Rect childSlot{slot.x + (slot.width - wanted.width) * 0.5f,
                             slot.y + (slot.height - wanted.height) * 0.5f,
                             wanted.width,
                             wanted.height};
        detail::arrangeWidget(*child, childSlot);
    }
}

void IconButton::applyIconColor() {
    // 图标是子控件、由它自己绘制，实现给的画刷到不了它手里；把颜色写进它的
    // `currentColor` 是最短的通道，页面因此不必按样式名再抄一份令牌。
    const Color color = visual_->iconColor(view());
    for (const Ref<Widget>& child : children()) {
        auto* icon = dynamic_cast<VectorImage*>(child.get());
        if (icon == nullptr) {
            continue;
        }
        SvgPalette palette = icon->palette();
        if (palette.currentColor == color) {
            continue;
        }
        palette.currentColor = color;
        icon->palette(std::move(palette));
    }
}

void IconButton::paint(PaintContext& context) {
    // 先给图标上色再画容器：子控件在本控件之后绘制，同一帧就能用上新颜色。
    applyIconColor();
    visual_->paint(context, view());
}

void IconButton::visualStateChanged() { visual_->stateChanged(view()); }

void IconButton::visualPressed(Point position) { visual_->pressed(view(), position); }

void IconButton::visualReleased() { visual_->released(view()); }

void IconButton::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // 命令接到点击：可选中形态先切换再执行，动作形态直接执行。
    Button::applyCommand(command);
}

void IconButton::collectProperties(std::vector<PropertyEntry>& properties) const {
    Button::collectProperties(properties);
    addProperty(properties, ToggleableProperty, toggleable_);
    addProperty(properties, IsCheckedProperty, checked_);
}

std::shared_ptr<const detail::ElementPayload> IconButton::snapshotPayload() const {
    auto payload = std::make_shared<detail::IconButtonPayload>();
    payload->captureClick(*this);
    payload->onToggled = toggled_;
    return payload;
}

void IconButton::applyElement(const detail::ElementPayload& payload) {
    if (const auto* icon = dynamic_cast<const detail::IconButtonPayload*>(&payload)) {
        onToggled(icon->onToggled);
    }
    // 派生载荷也是按钮载荷：点击处理器走基类那条路径。
    Button::applyElement(payload);
}

} // namespace jewel
