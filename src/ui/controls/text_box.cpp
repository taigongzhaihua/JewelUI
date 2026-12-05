#include <jewel/ui/controls/text_box.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <utility>



namespace jewel {

namespace {

// MD3 填充文本框度量位于 4 DIP 网格；圆角是形状 token 而非字面量，设计语言
// 因此可以重新设计文本框。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 120.0f;
constexpr float kCaretWidth = 2.0f;

// 从 `offset` 的首字节开始的 UTF-8 序列字节长度。
std::size_t sequenceLength(unsigned char lead) noexcept {
    if ((lead & 0x80u) == 0u) {
        return 1;
    }
    if ((lead & 0xE0u) == 0xC0u) {
        return 2;
    }
    if ((lead & 0xF0u) == 0xE0u) {
        return 3;
    }
    if ((lead & 0xF8u) == 0xF0u) {
        return 4;
    }
    return 1;
}

} // namespace

// 输入控件是唯一一类"指针按下就该拿到焦点"的控件：没有焦点就没法打字。其余控件把
// 焦点留给键盘与程序化请求（设计 05 §9.2）。
TextBox::TextBox() noexcept {
    focusOnPress(true);
}

TextBox::TextBox(std::string text) : text_(std::move(text)), caret_(text_.size()), anchor_(caret_) {
    focusOnPress(true);
}

TextBox::TextBox(Dispatcher& dispatcher) : Control(dispatcher) {
    focusOnPress(true);
}

TextBox& TextBox::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

TextBox& TextBox::placeholder(std::string value) {
    setProperty(PlaceholderKey, std::move(value));
    return *this;
}

void TextBox::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    caret_ = text_.size();
    anchor_ = caret_;
    invalidateMeasure();
}

void TextBox::writePlaceholder(std::string value) {
    if (placeholder_ == value) {
        return;
    }
    placeholder_ = std::move(value);
    invalidatePaint();
}

std::size_t TextBox::selectionStart() const noexcept {
    return (std::min)(caret_, anchor_);
}

std::size_t TextBox::selectionLength() const noexcept {
    return (std::max)(caret_, anchor_) - (std::min)(caret_, anchor_);
}

void TextBox::selectAll() {
    anchor_ = 0;
    caret_ = text_.size();
    invalidatePaint();
}

std::size_t TextBox::previousBoundary(std::size_t offset) const {
    if (offset == 0) {
        return 0;
    }
    std::size_t previous = offset - 1;
    // Walk back over continuation bytes to the lead of the cluster.
    while (previous > 0 && (static_cast<unsigned char>(text_[previous]) & 0xC0u) == 0x80u) {
        --previous;
    }
    return previous;
}

std::size_t TextBox::nextBoundary(std::size_t offset) const {
    if (offset >= text_.size()) {
        return text_.size();
    }
    return (std::min)(offset + sequenceLength(static_cast<unsigned char>(text_[offset])),
                      text_.size());
}

TextLayout TextBox::buildLayout(float width, bool usePlaceholder) const {
    const style::TypeStyle& body = theme().typography(style::TypeScale::BodyLarge);
    TextStyle style;
    style.font = resolveFont(body.font);
    style.lineHeight = body.lineHeight;
    style.letterSpacing = body.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.foreground = usePlaceholder
                           ? resolveForeground(theme().brush(style::ColorRole::OnSurfaceVariant))
                           : resolveForeground(theme().brush(style::ColorRole::OnSurface));
    return TextLayout::create(usePlaceholder ? std::string_view(placeholder_)
                                             : std::string_view(text_),
                              style,
                              width,
                              dpiScale());
}

Size TextBox::measure(Size availableSize) {    const Size inner = contentConstraint(availableSize);
    const float bounded = std::isfinite(inner.width) ? inner.width : 0.0f;
    const float width =
        bounded > 0.0f ? (std::max)(bounded - 2.0f * kHorizontalPadding, 0.0f) : 0.0f;
    const TextLayout layout = buildLayout(width, false);
    const float textWidth = layout.width() + 2.0f * kHorizontalPadding;
    const float height = (std::max)(layout.height() + 2.0f * kVerticalPadding, kMinHeight);
    // Width grows with the text but never shrinks below the field minimum; a stretch
    // slot still wins over both.
    return Size{(std::max)(textWidth, kMinWidth), height};
}

Shape TextBox::surfaceShape() const {
    return rectShape(localBounds(),
                     resolveCornerRadii(CornerRadii::uniform(
                         theme().cornerRadius(style::ShapeScale::ExtraSmall))),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

void TextBox::paint(PaintContext& context) {
    const Theme& theme = this->theme();
    const Rect bounds = localBounds();
    const Shape surface = surfaceShape();
    context.drawShape(surface, resolveBackground(theme.brush(style::ColorRole::SurfaceContainerHighest)));

    // MD3 focus: the outline turns into a 2 DIP primary rule.
    BorderStyle outline;
    for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                  BorderEdge::Left}) {
        EdgeStroke& target = outline.edge(edge);
        target.width = isFocused() ? 2.0f : 1.0f;
        target.brush = theme.brush(isFocused() || isPointerOver() ? style::ColorRole::Primary
                                                                  : style::ColorRole::Outline);
    }
    const BorderStyle border = resolveBorderStyle(outline);
    if (!border.isEmpty()) {
        context.drawBorder(surface, border);
    }

    const Rect content{bounds.x + kHorizontalPadding,
                       bounds.y + kVerticalPadding,
                       (std::max)(bounds.width - 2.0f * kHorizontalPadding, 0.0f),
                       (std::max)(bounds.height - 2.0f * kVerticalPadding, 0.0f)};
    if (content.isEmpty()) {
        return;
    }

    const bool showPlaceholder = text_.empty() && !placeholder_.empty();
    const TextLayout layout = buildLayout(content.width, showPlaceholder);
    const Point origin{content.x,
                       content.y + (content.height - layout.height()) * 0.5f};

    context.pushClip(rectShape(content));
    if (selectionLength() > 0 && !showPlaceholder) {
        const Brush selection =
            SolidBrush{theme.color(style::ColorRole::Primary).withAlpha(0.24f)};
        for (const Rect& rect : layout.selectionRect(selectionStart(),
                                                     selectionStart() + selectionLength())) {
            context.drawShape(rectShape(Rect{origin.x + rect.x,
                                             origin.y + rect.y,
                                             rect.width,
                                             rect.height}),
                              selection);
        }
    }
    context.drawText(layout, origin);
    if (isFocused() && selectionLength() == 0) {
        const Rect caretRect = layout.caretRect(caret_);
        context.drawShape(rectShape(Rect{origin.x + caretRect.x,
                                         origin.y + caretRect.y,
                                         kCaretWidth,
                                         caretRect.height}),
                          theme.brush(style::ColorRole::Primary));
    }
    context.popClip();
}

void TextBox::moveCaretTo(std::size_t offset, bool extend) {
    caret_ = (std::min)(offset, text_.size());
    if (!extend) {
        anchor_ = caret_;
    }
    invalidatePaint();
}

void TextBox::moveCaret(bool forward, bool extend) {
    moveCaretTo(forward ? nextBoundary(caret_) : previousBoundary(caret_), extend);
}

std::size_t TextBox::eraseSelection() {
    const std::size_t start = selectionStart();
    const std::size_t length = selectionLength();
    if (length == 0) {
        return caret_;
    }
    text_.erase(start, length);
    caret_ = start;
    anchor_ = start;
    invalidateMeasure();
    return start;
}

void TextBox::insertAtCaret(std::string_view utf8) {
    const std::size_t start = eraseSelection();
    text_.insert(start, utf8);
    caret_ = start + utf8.size();
    anchor_ = caret_;
    invalidateMeasure();
}

void TextBox::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.button != PointerButton::Left) {
        return;
    }
    const Rect content = contentSlot();
    const float width = (std::max)(content.width - 2.0f * kHorizontalPadding, 0.0f);
    const TextLayout layout = buildLayout(width, text_.empty());
    const Point local{args.position.x - content.x - kHorizontalPadding,
                      args.position.y - content.y - kVerticalPadding};
    if (args.action == PointerAction::Down && args.phase == RoutingPhase::Target) {
        const TextHitResult hit = layout.hitTest(local);
        // Hit testing maps to a cluster start; a click in the right half of the
        // cluster puts the caret after it.
        const std::size_t offset = hit.trailing ? nextBoundary(hit.byteOffset) : hit.byteOffset;
        moveCaretTo(offset, hasModifier(args.modifiers, Modifier::Shift));
        dragging_ = true;
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Move && dragging_) {
        const TextHitResult hit = layout.hitTest(local);
        moveCaretTo(hit.trailing ? nextBoundary(hit.byteOffset) : hit.byteOffset, true);
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        dragging_ = false;
        args.handled = true;
    }
}

void TextBox::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    const bool extend = hasModifier(args.modifiers, Modifier::Shift);
    const bool control = hasModifier(args.modifiers, Modifier::Control);
    switch (args.code) {
    case KeyCode::Left:
        moveCaret(false, extend);
        break;
    case KeyCode::Right:
        moveCaret(true, extend);
        break;
    case KeyCode::Home:
        moveCaretTo(0, extend);
        break;
    case KeyCode::End:
        moveCaretTo(text_.size(), extend);
        break;
    case KeyCode::Backspace: {
        const bool hadSelection = selectionLength() > 0;
        const std::size_t start = eraseSelection();
        if (!hadSelection && start > 0) {
            const std::size_t previous = previousBoundary(start);
            text_.erase(previous, start - previous);
            caret_ = previous;
            anchor_ = previous;
            invalidateMeasure();
        }
        break;
    }
    case KeyCode::Delete: {
        const bool hadSelection = selectionLength() > 0;
        const std::size_t start = eraseSelection();
        if (!hadSelection && start < text_.size()) {
            text_.erase(start, nextBoundary(start) - start);
            invalidateMeasure();
        }
        break;
    }
    case KeyCode::A:
        if (!control) {
            return;
        }
        selectAll();
        break;
    default:
        return;
    }
    args.handled = true;
}

void TextBox::onTextInput(TextInputEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.text.empty()) {
        return;
    }
    insertAtCaret(args.text);
    args.handled = true;
}

void TextBox::onFocusChanged(FocusEventArgs& args) {
    // Focus decides whether the caret and the placeholder show.
    invalidatePaint();
    Control::onFocusChanged(args);
}

void TextBox::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, PlaceholderKey, placeholder_);
}

} // namespace jewel
