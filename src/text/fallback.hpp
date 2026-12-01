#pragma once

// Per run font selection: script segmentation plus coverage driven fallback.
// The decisions are kept separate from FreeType so they can be tested against
// synthetic coverage tables (see tests/unit/text/fallback_tests.cpp).

#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "text/font_types.hpp"

namespace jewel::detail {

/// One codepoint decoded from UTF-8 together with the byte range it occupies.
struct DecodedCodepoint {
    char32_t value = 0;
    std::size_t begin = 0;
    std::size_t end = 0;
    /// False when the bytes were not valid UTF-8; `value` is U+FFFD then.
    bool valid = true;
};

/// Lenient UTF-8 decoder: invalid bytes become one U+FFFD each so offsets always
/// cover the whole input.
std::vector<DecodedCodepoint> decodeUtf8(std::string_view utf8);

/// Four byte script tag of a codepoint: "Latn", "Hani", "Arab", "Zsye" (emoji
/// presentation), "Zyyy" (common: digits, punctuation, spaces) or "Zinh"
/// (inherited: combining marks).
std::string_view scriptOf(char32_t codepoint) noexcept;

/// How a run has to be synthesized because the family lacks the requested style.
struct Synthesis {
    bool bold = false;
    bool oblique = false;
};

/// Decides synthesis for a matched face. A bold request is synthesized only when
/// the family tops out below semibold, and a slant only when the face is upright.
Synthesis decideSynthesis(const FaceStyleInfo& style,
                          const Font& font,
                          const FontFallbackPolicy& policy) noexcept;

/// The questions the itemizer asks about fonts. Implemented by TextEngine for
/// real fonts and by tests with synthetic coverage tables.
class FontResolver {
public:
    virtual ~FontResolver() = default;

    /// True when the family has a face that maps `codepoint` to a real glyph.
    virtual bool covers(const FontFamily& family, char32_t codepoint) = 0;
    /// True when the family's best face for `font` carries color glyphs.
    virtual bool providesColorEmoji(const FontFamily& family, const Font& font) = 0;
    /// Style the family would use for `font`. The face pointer may stay null when
    /// the caller only needs the style axes.
    virtual ResolvedFace matchFace(const FontFamily& family, const Font& font) = 0;
};

/// A stretch of text rendered by one family.
struct TextRun {
    /// Byte range inside the itemized string.
    std::size_t begin = 0;
    std::size_t end = 0;
    FontFamily family;
    /// Script tag of the run; common and inherited codepoints adopt their
    /// neighbour's script so a space does not split a word.
    std::string script;
    /// True when no candidate covered the codepoints, so the preferred family
    /// draws .notdef.
    bool tofu = false;
    bool syntheticBold = false;
    bool syntheticOblique = false;
};

struct MissingCodepoint {
    /// Byte offset of the first occurrence.
    std::size_t offset = 0;
    char32_t codepoint = 0;
    std::string script;
};

struct ItemizeOptions {
    FontFallbackPolicy policy;
    /// Tried after the families of the font itself.
    FontFamilyList globalFallback;
    /// Tried after the global fallback, keyed by the run's script.
    std::function<FontFamilyList(std::string_view)> scriptFallback;
};

struct ItemizeResult {
    std::vector<TextRun> runs;
    std::vector<MissingCodepoint> missing;

    bool hasTofu() const noexcept;
};

/// Splits `utf8` into runs served by one family each. Candidates are tried in
/// this order: the font's own families, the global fallback, the script fallback
/// and the policy's last resort. Emoji runs prefer color faces when the policy
/// asks for it.
ItemizeResult itemizeText(std::string_view utf8,
                          const Font& font,
                          FontResolver& resolver,
                          const ItemizeOptions& options);

} // namespace jewel::detail
