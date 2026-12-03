#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/control.hpp>

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// Static text drawn with a theme type scale (design 05 §2.2, §7.1).
///
/// The font, line height and letter spacing come from `theme().typography()`, so a
/// design language or a theme switch changes the block without touching its code.
/// `font()` writes the whole font (size included) and wins over the token; the
/// remaining setters override one token at a time.
///
/// The block is not hit test visible and cannot take focus: labels never steal the
/// pointer from the control that owns them. Painting is the single place a text
/// layout becomes glyph runs, so decorations are drawn here as well.
class JEWEL_API TextBlock : public Control {
public:
    TextBlock() noexcept;
    explicit TextBlock(std::string text);
    explicit TextBlock(Dispatcher& dispatcher);

    static TypeId typeTag() noexcept { return typeIdOf<TextBlock>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    TextBlock& text(std::string value);
    TextBlock& typeScale(style::TypeScale value);
    /// Replaces the theme font; the whole font, size included, is taken as given.
    TextBlock& font(Font value);
    /// Empty keeps the theme foreground (`OnSurface`).
    TextBlock& foreground(Brush value);
    /// Multiplier of the font size; the token's value when unset.
    TextBlock& lineHeight(float multiplier);
    /// Extra advance per cluster, in DIP; the token's value when unset.
    TextBlock& letterSpacing(float dip);
    TextBlock& alignment(TextAlignment value);
    TextBlock& wrapping(TextWrapping value);
    TextBlock& trimming(TextTrimming value);
    TextBlock& maxLines(std::uint32_t value);
    TextBlock& decorations(std::initializer_list<TextDecoration> value);

    const std::string& text() const noexcept { return text_; }

    style::TypeScale typeScale() const noexcept { return typeScale_; }

    /// Multiplier of the font size; empty when the token decides.
    std::optional<float> lineHeight() const noexcept { return lineHeight_; }

    /// Extra advance per cluster, in DIP; empty when the token decides.
    std::optional<float> letterSpacing() const noexcept { return letterSpacing_; }

    TextAlignment alignment() const noexcept { return alignment_; }

    TextWrapping wrapping() const noexcept { return wrapping_; }

    TextTrimming trimming() const noexcept { return trimming_; }

    std::uint32_t maxLines() const noexcept { return maxLines_; }

    std::vector<TextDecoration> decorations() const { return decorations_; }

    /// Foreground in effect: the override, or `OnSurface` from the theme.
    Brush foreground() const;

    /// Layout the last measure produced; empty until the block has been measured.
    const TextLayout& textLayout() const noexcept { return layout_; }

protected:
    Size measure(Size availableSize) override;
    void paint(PaintContext& context) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    /// Theme token plus the explicit overrides, i.e. everything that turns the text
    /// into a layout.
    TextStyle resolveStyle() const;
    Brush textForeground() const;
    /// Lays the text out for `availableWidth`; the layout cache makes a repeat call
    /// with the same inputs free.
    void updateLayout(float availableWidth);

    // Raw writers behind the keys below.
    std::string textValue() const { return text_; }

    void writeText(std::string value);
    void writeTypeScale(style::TypeScale value);
    void writeLineHeight(std::optional<float> value);
    void writeLetterSpacing(std::optional<float> value);
    void writeAlignment(TextAlignment value);
    void writeWrapping(TextWrapping value);
    void writeTrimming(TextTrimming value);
    void writeMaxLines(std::uint32_t value);
    void writeDecorations(std::vector<TextDecoration> value);

public:
    // Property identities (design 05 §3.4). `Font` and `Foreground` have no keys of
    // their own: they are `StyleOverrides` fields, so they travel in that key.
    static inline const PropertyKey<std::string> TextKey =
        detail::makeProperty<std::string, TextBlock, &TextBlock::writeText, &TextBlock::textValue>(
            "TextBlock.Text", Invalidation::Measure);
    static inline const PropertyKey<style::TypeScale> TypeScaleKey =
        detail::makeProperty<style::TypeScale,
                             TextBlock,
                             &TextBlock::writeTypeScale,
                             &TextBlock::typeScale>("TextBlock.TypeScale", Invalidation::Measure);
    static inline const PropertyKey<std::optional<float>> LineHeightKey =
        detail::makeProperty<std::optional<float>,
                             TextBlock,
                             &TextBlock::writeLineHeight,
                             &TextBlock::lineHeight>("TextBlock.LineHeight", Invalidation::Measure);
    static inline const PropertyKey<std::optional<float>> LetterSpacingKey =
        detail::makeProperty<std::optional<float>,
                             TextBlock,
                             &TextBlock::writeLetterSpacing,
                             &TextBlock::letterSpacing>("TextBlock.LetterSpacing",
                                                        Invalidation::Measure);
    static inline const PropertyKey<TextAlignment> AlignmentKey = detail::
        makeProperty<TextAlignment, TextBlock, &TextBlock::writeAlignment, &TextBlock::alignment>(
            "TextBlock.Alignment", Invalidation::Measure);
    static inline const PropertyKey<TextWrapping> WrappingKey = detail::
        makeProperty<TextWrapping, TextBlock, &TextBlock::writeWrapping, &TextBlock::wrapping>(
            "TextBlock.Wrapping", Invalidation::Measure);
    static inline const PropertyKey<TextTrimming> TrimmingKey = detail::
        makeProperty<TextTrimming, TextBlock, &TextBlock::writeTrimming, &TextBlock::trimming>(
            "TextBlock.Trimming", Invalidation::Measure);
    static inline const PropertyKey<std::uint32_t> MaxLinesKey = detail::
        makeProperty<std::uint32_t, TextBlock, &TextBlock::writeMaxLines, &TextBlock::maxLines>(
            "TextBlock.MaxLines", Invalidation::Measure);
    static const PropertyKey<std::vector<TextDecoration>> DecorationsKey;

private:
    std::string text_;
    style::TypeScale typeScale_ = style::TypeScale::BodyMedium;
    std::optional<float> lineHeight_;
    std::optional<float> letterSpacing_;
    TextAlignment alignment_ = TextAlignment::Start;
    TextWrapping wrapping_ = TextWrapping::Wrap;
    TextTrimming trimming_ = TextTrimming::None;
    std::uint32_t maxLines_ = 0;
    std::vector<TextDecoration> decorations_;
    TextLayout layout_;
    float layoutWidth_ = -1.0f;
};

} // namespace jewel
