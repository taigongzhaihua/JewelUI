#include <jewel/ui/controls/text_block.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <utility>

#include "ui/controls/control_paint.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

TextBlock::TextBlock() noexcept {
    // A label never takes the pointer or the keyboard; the control that owns it does.
    hitTestVisible(false);
    focusable(false);
}

TextBlock::TextBlock(std::string text) : TextBlock() {
    text_ = std::move(text);
}

TextBlock::TextBlock(Dispatcher& dispatcher) : Control(dispatcher) {
    hitTestVisible(false);
    focusable(false);
}

TextBlock& TextBlock::text(std::string value) {
    if (text_ == value) {
        return *this;
    }
    text_ = std::move(value);
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::typeScale(style::TypeScale value) {
    if (typeScale_ == value) {
        return *this;
    }
    typeScale_ = value;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::font(Font value) {
    StyleOverrides overrides = styleOverrides();
    if (overrides.font == value) {
        return *this;
    }
    overrides.font = std::move(value);
    styleOverrides(std::move(overrides));
    return *this;
}

TextBlock& TextBlock::foreground(Brush value) {
    StyleOverrides overrides = styleOverrides();
    if (overrides.foreground == value) {
        return *this;
    }
    overrides.foreground = std::move(value);
    styleOverrides(std::move(overrides));
    return *this;
}

Brush TextBlock::foreground() const {
    return styleOverrides().foreground.value_or(Brush{});
}

TextBlock& TextBlock::lineHeight(float multiplier) {
    lineHeight_ = multiplier;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::letterSpacing(float dip) {
    letterSpacing_ = dip;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::alignment(TextAlignment value) {
    if (alignment_ == value) {
        return *this;
    }
    alignment_ = value;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::wrapping(TextWrapping value) {
    if (wrapping_ == value) {
        return *this;
    }
    wrapping_ = value;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::trimming(TextTrimming value) {
    if (trimming_ == value) {
        return *this;
    }
    trimming_ = value;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::maxLines(std::uint32_t value) {
    if (maxLines_ == value) {
        return *this;
    }
    maxLines_ = value;
    invalidateMeasure();
    return *this;
}

TextBlock& TextBlock::decorations(std::initializer_list<TextDecoration> value) {
    decorations_.assign(value.begin(), value.end());
    invalidateMeasure();
    return *this;
}

Brush TextBlock::textForeground() const {
    return resolveForeground(theme().brush(style::ColorRole::OnSurface));
}

TextStyle TextBlock::resolveStyle() const {
    const style::TypeStyle& token = theme().typography(typeScale_);
    TextStyle style;
    style.font = resolveFont(token.font);
    style.lineHeight = lineHeight_.value_or(token.lineHeight);
    style.letterSpacing = letterSpacing_.value_or(token.letterSpacing);
    style.alignment = alignment_;
    style.wrapping = wrapping_;
    style.trimming = trimming_;
    style.maxLines = maxLines_;
    style.decorations = decorations_;
    // Paint-only, so it never reaches the layout cache key; keeping it here means
    // `TextLayout::foreground()` already carries the right brush.
    style.foreground = textForeground();
    return style;
}

void TextBlock::updateLayout(float availableWidth) {
    if (layoutWidth_ == availableWidth && !layout_.empty()) {
        // The geometry is unchanged, but the theme may have handed out a new brush.
        const TextStyle style = resolveStyle();
        if (layout_.style().key() == style.key() && layout_.foreground() == style.foreground) {
            return;
        }
    }
    layoutWidth_ = availableWidth;
    layout_ = TextLayout::create(text_, resolveStyle(), availableWidth, dpiScale());
}

Size TextBlock::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    updateLayout(inner.width);
    return Size{layout_.width(), layout_.height()};
}

void TextBlock::paint(PaintContext& context) {
    const Rect content = contentSlot();
    // A stretched block can be given a different width after measure, so the final
    // box decides the wrap width; the layout cache makes the second pass cheap.
    updateLayout(content.width);

    const Point origin{content.x, content.y};
    context.drawText(layout_, origin, textForeground());

    // Decorations are rules in layout space, painted with their own brush when they
    // carry one and with the text foreground otherwise.
    const TextStyle& style = layout_.style();
    for (const TextDecorationRect& rule : layout_.decorationRects()) {
        const Brush paint =
            rule.decoration < style.decorations.size() &&
                    !style.decorations[rule.decoration].brush.isNone()
                ? style.decorations[rule.decoration].brush
                : textForeground();
        const Rect bounds{origin.x + rule.bounds.x,
                          origin.y + rule.bounds.y,
                          rule.bounds.width,
                          rule.bounds.height};
        context.drawShape(rectShape(bounds), paint);
    }
}

std::shared_ptr<const detail::ElementPayload> TextBlock::snapshotPayload() const {
    auto payload = std::make_shared<detail::TextBlockPayload>();
    payload->capture(*this);
    payload->captureControl(*this);
    payload->text = text_;
    payload->typeScale = typeScale_;
    payload->lineHeight = lineHeight_;
    payload->letterSpacing = letterSpacing_;
    payload->alignment = alignment_;
    payload->wrapping = wrapping_;
    payload->trimming = trimming_;
    payload->maxLines = maxLines_;
    payload->decorations = decorations_;
    return payload;
}

void TextBlock::applyElement(const detail::ElementPayload& payload) {
    Control::applyElement(payload);
    if (const auto* block = dynamic_cast<const detail::TextBlockPayload*>(&payload)) {
        text(block->text);
        typeScale(block->typeScale);
        if (block->lineHeight) {
            lineHeight(*block->lineHeight);
        }
        if (block->letterSpacing) {
            letterSpacing(*block->letterSpacing);
        }
        alignment(block->alignment);
        wrapping(block->wrapping);
        trimming(block->trimming);
        maxLines(block->maxLines);
        decorations_.assign(block->decorations.begin(), block->decorations.end());
        invalidateMeasure();
    }
}

} // namespace jewel
