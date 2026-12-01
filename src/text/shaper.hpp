#pragma once

// HarfBuzz shaping on top of the FreeType faces the font layer opened.

#include <jewel/core/result.hpp>
#include <jewel/text/font.hpp>

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "text/font_types.hpp"

namespace jewel::detail {

class FontFace;

/// One shaped glyph. Positions are DIP; `cluster` is a byte offset into the text
/// that was shaped, so cursor and selection can map back to UTF-8 offsets even
/// after ligatures.
struct ShapedGlyph {
    std::uint32_t glyphId = 0;
    std::uint32_t cluster = 0;
    float xAdvance = 0.0f;
    float yAdvance = 0.0f;
    float xOffset = 0.0f;
    float yOffset = 0.0f;
};

struct ShapedRun {
    std::vector<ShapedGlyph> glyphs;
    /// Total advance of the run in DIP.
    float advanceX = 0.0f;
    float advanceY = 0.0f;
    /// True when the face had no glyph for at least one cluster (.notdef was used).
    bool hasMissingGlyphs = false;
};

/// Shapes text with HarfBuzz through the FreeType bridge, so metrics and kerning
/// come from the same face that later rasterizes the glyphs.
///
/// HarfBuzz and FreeType both touch the FT_Face, which is not thread safe; the
/// shaper and the rasterizer therefore share one mutex (see face_lock.hpp).
class Shaper {
public:
    Shaper();
    ~Shaper();

    Shaper(const Shaper&) = delete;
    Shaper& operator=(const Shaper&) = delete;

    /// Shapes `utf8` at `font.size()` DIP. `script` is a four byte tag such as
    /// "Latn" (empty lets HarfBuzz guess from the text). OpenType features come
    /// from `font.features()`.
    Result<ShapedRun> shape(const std::shared_ptr<FontFace>& face,
                            const Font& font,
                            std::string_view utf8,
                            std::string_view script = {});

    /// Drops the cached HarfBuzz fonts. Call after clearCache() on the engine.
    void clearCache();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel::detail
