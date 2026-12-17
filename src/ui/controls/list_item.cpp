#include <jewel/ui/controls/list_item.hpp>

#include <jewel/ui/controls/vector_image.hpp>

#include <utility>

namespace jewel {

namespace {

// 自定义正文只负责呈现：整行的命中与焦点归列表项，内层控件不能再抢走点击或 Tab。
void disableBodyInteraction(Widget& widget) {
    widget.hitTestVisible(false);
    if (auto* control = dynamic_cast<Control*>(&widget)) {
        control->focusable(false);
    }
    for (const Ref<Widget>& child : widget.children()) {
        if (child != nullptr) {
            disableBodyInteraction(*child);
        }
    }
}

} // namespace

ListItem::ListItem(std::string text) : Button(std::move(text)) {}

ListItem::ListItem(Element body) : Button() { this->body(std::move(body)); }

ListItem::ListItem(Dispatcher& dispatcher) : Button(dispatcher) {}

style::ListItemView ListItem::view() const {
    const CommonState state = commonState();
    return style::ListItemView{
        .theme = theme(),
        .text = text(),
        .supportingText = supporting_,
        .trailingText = trailing_,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        // 前置内容会不会真的画出来、它有多大，只有控件知道：文字块从哪儿开始排跟着它走。
        .hasLeading = !customBody_ && !children().empty(),
        .leadingSize =
            customBody_ || children().empty() ? Size{} : children().front()->desiredSize(),
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .selected = selected_,
        .showDivider = showDivider_,
        .customBody = customBody_,
    };
}

ListItem& ListItem::supportingText(std::string value) {
    setProperty(SupportingTextKey, std::move(value));
    return *this;
}

void ListItem::writeSupportingText(std::string value) {
    if (supporting_ == value) {
        return;
    }
    supporting_ = std::move(value);
    // 有没有辅助文本决定这一行是单行项还是两行项，最小高度跟着变。
    invalidateMeasure();
}

ListItem& ListItem::trailingText(std::string value) {
    setProperty(TrailingTextKey, std::move(value));
    return *this;
}

void ListItem::writeTrailingText(std::string value) {
    if (trailing_ == value) {
        return;
    }
    trailing_ = std::move(value);
    // 尾部文本占掉宽度，标题的可排宽度因此也跟着变。
    invalidateMeasure();
}

ListItem& ListItem::selected(bool value) {
    setProperty(SelectedKey, value);
    return *this;
}

void ListItem::writeSelected(bool value) {
    if (selected_ == value) {
        return;
    }
    selected_ = value;
    // 选中只换容器与文本令牌，不改几何。
    invalidatePaint();
}

ListItem& ListItem::showDivider(bool value) {
    setProperty(ShowDividerKey, value);
    return *this;
}

void ListItem::writeShowDivider(bool value) {
    if (showDivider_ == value) {
        return;
    }
    showDivider_ = value;
    // 线画在行内部：只重绘，不重测。
    invalidatePaint();
}

ListItem& ListItem::body(Element value) {
    setProperty(CustomBodyKey, true);
    ContentControl::content(std::move(value));
    return *this;
}

void ListItem::writeCustomBody(bool value) {
    if (customBody_ == value) {
        return;
    }
    customBody_ = value;
    // 自定义模式与默认模式共用子内容槽，但排版方式不同。
    invalidateMeasure();
}

Size ListItem::measure(Size availableSize) {
    // 挂载后的内容住在 `children()` 里：元素通道的 `content()` 只在声明式构建期非空。
    std::optional<Size> content;
    if (!children().empty()) {
        content = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), content);
}

void ListItem::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect slot = customBody_ ? contentSlot() : visual_->leadingBounds(view());
    for (const Ref<Widget>& child : children()) {
        if (customBody_) {
            disableBodyInteraction(*child);
            detail::arrangeWidget(*child, slot);
            continue;
        }
        // 内容只是这一行的内容：指针事件归列表项。子控件默认也会成为命中目标，
        // 按在图标或自定义正文上事件就到不了列表项的 Target 阶段，这一行因此永远收不到点击。
        child->hitTestVisible(false);
        // 焦点也归列表项：整行只有一个 Tab 停靠点。
        if (auto* control = dynamic_cast<Control*>(child.get())) {
            control->focusable(false);
        }
        // 前置内容按自己的期望尺寸在实现给出的盒子里居中：24 DIP 的图标放进 24 DIP 的槽位
        // 正好，40 DIP 的头像则把槽位撑成 40，不会缩回 24。
        const Size wanted = child->margin().grow(child->desiredSize());
        const Rect childSlot{slot.x + (slot.width - wanted.width) * 0.5f,
                             slot.y + (slot.height - wanted.height) * 0.5f,
                             wanted.width,
                             wanted.height};
        detail::arrangeWidget(*child, childSlot);
    }
}

void ListItem::applyLeadingColor() {
    if (customBody_) {
        return;
    }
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

void ListItem::paint(PaintContext& context) {
    // 先给前置内容上色再画容器：子控件在本控件之后绘制，同一帧就能用上新颜色。
    applyLeadingColor();
    visual_->paint(context, view());
}

void ListItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    Button::collectProperties(properties);
    addProperty(properties, SupportingTextKey, supporting_);
    addProperty(properties, TrailingTextKey, trailing_);
    addProperty(properties, SelectedKey, selected_);
    addProperty(properties, ShowDividerKey, showDivider_);
    addProperty(properties, CustomBodyKey, customBody_);
}

} // namespace jewel
