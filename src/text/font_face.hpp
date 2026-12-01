#pragma once

// FreeType face wrapper. Everything that touches FT_Face lives behind this
// header, which is why no public header mentions a FreeType type.

#include <ft2build.h>

#include "text/font_types.hpp"
#include FT_FREETYPE_H

#include <jewel/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace jewel::detail {

/// An opened face. The blob is shared between every face of the same file, so
/// loading a family never keeps more than one copy of the bytes.
///
/// FT_Face is not thread safe: callers that rasterize concurrently must not use
/// the same face at the same time. Everything mutated here (metrics, style info)
/// is computed once at open time and read only afterwards.
class FontFace {
public:
    ~FontFace();

    FontFace(const FontFace&) = delete;
    FontFace& operator=(const FontFace&) = delete;

    /// Opens `faceIndex` inside `blob`. `blobName` is only used in messages: a
    /// path or a description of the memory blob.
    static Result<std::shared_ptr<FontFace>>
    open(std::shared_ptr<const std::vector<std::byte>> blob,
         std::uint32_t faceIndex,
         std::string_view blobName);

    FT_Face raw() const noexcept { return face_; }

    const std::string& familyName() const noexcept { return familyName_; }

    const std::string& styleName() const noexcept { return styleName_; }

    const FaceStyleInfo& style() const noexcept { return style_; }

    /// False for the rare font without a Unicode charmap; nothing is covered then.
    bool hasCharmap() const noexcept { return hasCharmap_; }

    bool hasColor() const noexcept { return hasColor_; }

    bool isScalable() const noexcept { return scalable_; }

    std::uint16_t unitsPerEm() const noexcept { return unitsPerEm_; }

    /// Glyph index of `codepoint`, or 0 when the face has no glyph for it.
    std::uint32_t glyphIndex(char32_t codepoint) const noexcept;

    bool covers(char32_t codepoint) const noexcept { return glyphIndex(codepoint) != 0; }

    struct VerticalMetrics {
        /// Pixels above the baseline.
        float ascender = 0.0f;
        /// Pixels below the baseline, positive.
        float descender = 0.0f;
        /// Extra leading FreeType suggests between lines.
        float lineGap = 0.0f;
    };

    /// Metrics of a scalable face scaled to `pixelSize`; empty for bitmap faces.
    VerticalMetrics verticalMetrics(float pixelSize) const noexcept;

    /// Sizes the decorations need, in pixels for `pixelSize`. Zero for bitmap faces
    /// and for fonts without the `post`/OS/2 entries, which makes the text layout
    /// fall back to size relative constants.
    struct DecorationMetrics {
        /// Baseline to the top edge of the underline bar, positive *below* the
        /// baseline.
        float underlinePosition = 0.0f;
        float underlineThickness = 0.0f;
        /// Lowercase x height; the strikethrough defaults to its middle.
        float xHeight = 0.0f;
    };

    DecorationMetrics decorationMetrics(float pixelSize) const noexcept;

private:
    FontFace() = default;

    FT_Face face_ = nullptr;
    std::shared_ptr<const std::vector<std::byte>> blob_;
    std::string familyName_;
    std::string styleName_;
    FaceStyleInfo style_;
    bool hasCharmap_ = false;
    bool hasColor_ = false;
    bool scalable_ = false;
    std::uint16_t unitsPerEm_ = 0;
};

} // namespace jewel::detail
