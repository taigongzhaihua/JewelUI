#include <jewel/ui/controls/text_block.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/controls/control_paint.hpp"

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
    return static_cast<TextBlock&>(setProperty(TextKey, std::move(value)));
}

void TextBlock::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    invalidateMeasure();
}

TextBlock& TextBlock::typeScale(style::TypeScale value) {
    return static_cast<TextBlock&>(setProperty(TypeScaleKey, value));
}

void TextBlock::writeTypeScale(style::TypeScale value) {
    if (typeScale_ == value) {
        return;
    }
    typeScale_ = value;
    invalidateMeasure();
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
    return static_cast<TextBlock&>(setProperty(LineHeightKey, std::optional<float>(multiplier)));
}

void TextBlock::writeLineHeight(std::optional<float> value) {
    lineHeight_ = value;
    invalidateMeasure();
}

TextBlock& TextBlock::letterSpacing(float dip) {
    return static_cast<TextBlock&>(setProperty(LetterSpacingKey, std::optional<float>(dip)));
}

void TextBlock::writeLetterSpacing(std::optional<float> value) {
    letterSpacing_ = value;
    invalidateMeasure();
}

TextBlock& TextBlock::alignment(TextAlignment value) {
    return static_cast<TextBlock&>(setProperty(AlignmentKey, value));
}

void TextBlock::writeAlignment(TextAlignment value) {
    if (alignment_ == value) {
        return;
    }
    alignment_ = value;
    invalidateMeasure();
}

TextBlock& TextBlock::wrapping(TextWrapping value) {
    return static_cast<TextBlock&>(setProperty(WrappingKey, value));
}

void TextBlock::writeWrapping(TextWrapping value) {
    if (wrapping_ == value) {
        return;
    }
    wrapping_ = value;
    invalidateMeasure();
}

TextBlock& TextBlock::trimming(TextTrimming value) {
    return static_cast<TextBlock&>(setProperty(TrimmingKey, value));
}

void TextBlock::writeTrimming(TextTrimming value) {
    if (trimming_ == value) {
        return;
    }
    trimming_ = value;
    invalidateMeasure();
}

TextBlock& TextBlock::maxLines(std::uint32_t value) {
    return static_cast<TextBlock&>(setProperty(MaxLinesKey, value));
}

void TextBlock::writeMaxLines(std::uint32_t value) {
    if (maxLines_ == value) {
        return;
    }
    maxLines_ = value;
    invalidateMeasure();
}

TextBlock& TextBlock::decorations(std::initializer_list<TextDecoration> value) {
    return static_cast<TextBlock&>(setProperty(DecorationsKey, std::vector<TextDecoration>(value)));
}

void TextBlock::writeDecorations(std::vector<TextDecoration> value) {
    if (decorations_ == value) {
        return;
    }
    decorations_ = std::move(value);
    invalidateMeasure();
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
    // An unbounded main axis (a child of a Row/Column) is not a wrap width: the layout
    // takes 0 to mean "no limit", while infinity would poison the desired size.
    updateLayout(std::isfinite(inner.width) ? inner.width : 0.0f);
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
        const Brush paint = rule.decoration < style.decorations.size() &&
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

const PropertyKey<std::vector<TextDecoration>> TextBlock::DecorationsKey{
    "TextBlock.Decorations",
    [](Widget& widget, const std::vector<TextDecoration>& value) {
        auto& self = static_cast<TextBlock&>(widget);
        const bool changed = !(self.decorations_ == value);
        self.writeDecorations(value);
        return changed;
    },
    [](const Widget& widget) { return static_cast<const TextBlock&>(widget).decorations_; },
    &detail::bindPropertyThrough<std::vector<TextDecoration>>,
    Invalidation::Measure};

void TextBlock::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, TypeScaleKey, typeScale_);
    addProperty(properties, LineHeightKey, lineHeight_);
    addProperty(properties, LetterSpacingKey, letterSpacing_);
    addProperty(properties, AlignmentKey, alignment_);
    addProperty(properties, WrappingKey, wrapping_);
    addProperty(properties, TrimmingKey, trimming_);
    addProperty(properties, MaxLinesKey, maxLines_);
    addProperty(properties, DecorationsKey, decorations_);
}

} // namespace jewel
