#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/text_decoration.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace jewel {

enum class TextAlignment : std::uint8_t { Start, Center, End, Justify };

enum class TextWrapping : std::uint8_t {
    /// Only explicit line breaks are honoured; lines may overflow.
    NoWrap,
    /// Break at word boundaries, and inside a run of CJK characters or an
    /// overlong word.
    Wrap,
    /// Break at word boundaries only; an overlong word overflows the line.
    WrapWholeWords
};

enum class TextTrimming : std::uint8_t { None, CharacterEllipsis, WordEllipsis };

/// Everything that turns a string into a `TextLayout`.
///
/// OpenType features and variable axes live on `Font` (`Font::withFeatures`,
/// `Font::withVariations`), so the style carries no second copy of them.
///
/// Sizes are DIP. Default values describe body text in a UI: wrap, left aligned,
/// 1.2x line height.
struct JEWEL_API TextStyle {
    /// Family chain, size (DIP) and style axes.
    Font font = Font::systemUI(14.0f);
    /// Empty means "inherit the theme foreground"; painting resolves it.
    Brush foreground;
    /// Line height as a multiple of the font size. The layout never goes below the
    /// font's own ascent + descent.
    float lineHeight = 1.2f;
    /// Absolute line height in DIP; overrides `lineHeight` when positive.
    float fixedLineHeight = 0.0f;
    TextAlignment alignment = TextAlignment::Start;
    TextWrapping wrapping = TextWrapping::Wrap;
    TextTrimming trimming = TextTrimming::None;
    /// Maximum number of lines; 0 means unlimited. Extra lines are dropped, and the
    /// last kept line is trimmed when `trimming` asks for it.
    std::uint32_t maxLines = 0;
    /// Extra advance after every cluster, in DIP. Negative values tighten.
    float letterSpacing = 0.0f;
    /// Extra advance for spaces, on top of `letterSpacing`, in DIP.
    float wordSpacing = 0.0f;
    /// Drawn for every line, in order, when the layout is painted.
    std::vector<TextDecoration> decorations;

    /// Cache identity of this style: two equal keys produce equal layouts.
    std::string key() const;
};

} // namespace jewel
