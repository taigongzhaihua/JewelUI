#include <jewel/ui/controls/fab.hpp>

#include <jewel/ui/controls/vector_image.hpp>

#include <optional>
#include <utility>

namespace jewel {

Fab::Fab(Element icon) : Button(std::move(icon)) {}

Fab::Fab(Element icon, std::string label) : Button(std::move(icon)) {
    text(std::move(label));
}

Fab::Fab(std::string label) : Button(std::move(label)) {}

Fab::Fab(Dispatcher& dispatcher) : Button(dispatcher) {}

Fab& Fab::size(style::FabSize value) {
    setProperty(SizeProperty, value);
    return *this;
}

void Fab::writeSize(style::FabSize value) {
    if (size_ == value) {
        return;
    }
    size_ = value;
    // 尺寸可能改变形态（方形 / 扩展）与图标槽，必须同时重测与重录绘制列表。
    detail::invalidateMeasureAndPaint(*this);
}

Fab& Fab::label(std::string value) {
    text(std::move(value));
    return *this;
}

Fab& Fab::variant(std::string value) {
    Button::variant(std::move(value));
    return *this;
}

style::FabView Fab::view() const {
    const CommonState state = commonState();
    return style::FabView{
        .theme = theme(),
        .label = text(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .size = size_,
        .variant = Button::variant(),
        .hasIcon = !children().empty(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
    };
}

Size Fab::measure(Size availableSize) {
    std::optional<Size> measured;
    if (!children().empty()) {
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void Fab::arrange(Rect finalRect) {
    (void)finalRect;
    // 图标槽由外观实现给出（方形居中，扩展形态在标签左侧），子元素填满槽位：
    // `VectorImage` 默认等比缩放，24 DIP 的图标在 Large 的 36 DIP 槽里自然放大。
    const Rect slot = visual_->iconBounds(view());
    if (slot.width <= 0.0f || slot.height <= 0.0f) {
        return;
    }
    for (const Ref<Widget>& child : children()) {
        // 图标只是 FAB 的内容：指针与焦点都归整只控件。
        child->hitTestVisible(false);
        if (auto* control = dynamic_cast<Control*>(child.get())) {
            control->focusable(false);
        }
        detail::arrangeWidget(*child, slot);
    }
}

void Fab::applyIconColor() {
    // 图标是子控件、由它自己绘制，把颜色写进 `currentColor` 是最短的通道。
    const Color color = visual_->contentColor(view());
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

void Fab::paint(PaintContext& context) {
    // 先给图标上色再画容器：子控件在本控件之后绘制，同一帧就能用上新颜色。
    applyIconColor();
    visual_->paint(context, view());
}

void Fab::visualStateChanged() { visual_->stateChanged(view()); }

void Fab::visualPressed(Point position) { visual_->pressed(view(), position); }

void Fab::visualReleased() { visual_->released(view()); }

void Fab::collectProperties(std::vector<PropertyEntry>& properties) const {
    Button::collectProperties(properties);
    addProperty(properties, SizeProperty, size_);
}

} // namespace jewel
