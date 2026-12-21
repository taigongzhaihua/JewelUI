#include <jewel/ui/controls/list_item.hpp>

#include <jewel/ui/controls/vector_image.hpp>

#include <algorithm>
#include <string>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/property_snapshot.hpp"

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

ListItem::ListItem(std::string text) : text_(std::move(text)) {}

ListItem::ListItem(Element body) : ContentControl() { this->body(std::move(body)); }

ListItem::ListItem(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

void ListItem::setCommonState(CommonState value) {
    if (commonState_ != value) {
        commonState_ = value;
        invalidatePaint();
        stateChangedVisual();
    }
}

Size ListItem::measureVisual(Size availableSize, std::optional<Size> content) {
    return visual_->measure(view(), availableSize, content);
}

void ListItem::stateChangedVisual() { visual_->stateChanged(view()); }

void ListItem::paintVisual(PaintContext& context) { visual_->paint(context, view()); }

void ListItem::pressedVisual(Point position) { visual_->pressed(view(), position); }

void ListItem::releasedVisual() { visual_->released(view()); }

Rect ListItem::leadingBoundsVisual() const { return visual_->leadingBounds(view()); }

Color ListItem::contentColorVisual() const { return visual_->contentColor(view()); }

style::ListItemView ListItem::view() const {
    const CommonState state = commonState();
    return style::ListItemView{
        .theme = theme(),
        .text = text(),
        .supportingText = supporting_,
        .trailingText = trailing_,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .variant = variant_,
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

ListItem& ListItem::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void ListItem::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    // 标题参与排版，尺寸随之变化。
    detail::invalidateMeasureAndPaint(*this);
}

ListItem& ListItem::variant(std::string value) {
    setProperty(VariantKey, std::move(value));
    return *this;
}

void ListItem::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    detail::invalidateMeasureAndPaint(*this);
}

ListItem& ListItem::onClick(ClickHandler handler) {
    click_ = std::move(handler);
    return *this;
}

void ListItem::performClick() {
    if (!isEnabled()) {
        return;
    }
    if (click_) {
        RoutedEventArgs args;
        args.source = this;
        args.target = this;
        args.phase = RoutingPhase::Target;
        click_(args);
    }
    // 激活的统一出口：身上挂了浮层的列表项，鼠标点与 Space/Enter 走同一条路。
    onActivated();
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
    invalidatePaint();
    if (isAttached()) {
        stateChangedVisual();
    }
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

void ListItem::onContentChanged() {
    const Ref<Widget>& view = contentView();
    setChildren(view != nullptr ? std::vector<Ref<Widget>>{view} : std::vector<Ref<Widget>>{});
}

Size ListItem::measure(Size availableSize) {
    // 挂载后的内容住在 `children()` 里：元素通道的 `content()` 只在声明式构建期非空。
    std::optional<Size> content;
    if (!children().empty()) {
        content = ContentControl::measure(availableSize);
    }
    return measureVisual(contentConstraint(availableSize), content);
}

void ListItem::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect slot = customBody_ ? contentSlot() : leadingBoundsVisual();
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
        // 前置内容按自己的期望尺寸在实现给出的盒子里居中；固定槽位（例如导航项的
        // 16 DIP 图标槽）比内容小时，把内容收进槽位并按自身拉伸策略缩放。
        Size wanted = child->margin().grow(child->desiredSize());
        wanted.width = (std::min)(wanted.width, slot.width);
        wanted.height = (std::min)(wanted.height, slot.height);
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
    const Color color = contentColorVisual();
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
    paintVisual(context);
}

void ListItem::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    // 悬停是"指针在不在"的问题，按下是"捕获在谁手里"的问题，两者属于同一组互斥状态，
    // 因此在这里翻译成组内状态；绘制那边只认状态。
    if (args.action == PointerAction::Enter) {
        setCommonState(isPressed() ? CommonState::Pressed : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        setCommonState(CommonState::Normal);
        return;
    }
    if (args.action == PointerAction::Cancel) {
        // 按下被取消了（捕获被收走、Esc、窗口失活）：抬起不会再来，按下态收回去也不算点击。
        setCommonState(isPointerOver() ? CommonState::PointerOver : CommonState::Normal);
        releasedVisual();
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        // Consumed so an ancestor does not start a drag from a press on the item.
        args.handled = true;
        setCommonState(CommonState::Pressed);
        // 按压反馈从按点开始，因此把位置交给实现。
        pressedVisual(args.position);
        return;
    }
    if (args.action == PointerAction::Up) {
        // The router sends the release to the capture target; the local point decides
        // whether the press ended on the item.
        const bool inside = localBounds().contains(args.position);
        setCommonState(inside ? CommonState::PointerOver : CommonState::Normal);
        releasedVisual();
        if (inside) {
            performClick();
        }
        args.handled = true;
    }
}

void ListItem::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        performClick();
        args.handled = true;
    }
}

void ListItem::onFocusChanged(FocusEventArgs& args) {
    ContentControl::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    const auto next = isFocused() ? FocusState::Focused : FocusState::Unfocused;
    if (focusState_ != next) {
        focusState_ = next;
        invalidatePaint();
        stateChangedVisual();
    }
}

void ListItem::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // The control supplies the meaning of "acted on": a declared command is a click.
    onClick([command](const RoutedEventArgs&) { command(); });
}

void ListItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    detail::snapshotProperties(*this, properties, TextKey, VariantKey, SupportingTextKey,
                               TrailingTextKey, SelectedKey, ShowDividerKey, CustomBodyKey);
}

std::shared_ptr<const detail::ElementPayload> ListItem::snapshotPayload() const {
    auto payload = std::make_shared<detail::ListItemPayload>();
    payload->onClick = click_;
    return payload;
}

void ListItem::applyElement(const detail::ElementPayload& payload) {
    if (const auto* item = dynamic_cast<const detail::ListItemPayload*>(&payload)) {
        onClick(item->onClick);
    }
}

} // namespace jewel
