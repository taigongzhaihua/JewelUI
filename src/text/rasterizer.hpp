#pragma once

// FreeType rasterization: grayscale coverage, signed distance fields and color
// bitmaps, all normalized to a single 8-bit format each.

#include <jewel/core/result.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "text/font_types.hpp"

namespace jewel::detail {

class FontFace;

enum class GlyphFormat : std::uint8_t {
    /// 8-bit coverage in [0, 255].
    Alpha8,
    /// 8-bit signed distance as FreeType's SDF renderer writes it: 128 is the
    /// outline, larger is inside the glyph and smaller is outside.
    Distance,
    /// Straight alpha RGBA8.
    Color,
};

/// Encoded value of a FreeType SDF bitmap pixel for the outline itself.
inline constexpr std::uint8_t kSdfZero = 128;
/// FreeType's SDF renderer spreads its distances over this many pixels by default;
/// `Rasterizer::setSdfSpread` changes it for the next rasterizations.
inline constexpr std::uint8_t kDefaultSdfSpread = 8;

/// Converts an SDF byte into a distance in pixels, positive *inside* the glyph as
/// FreeType documents it.
inline float sdfValueToPixels(std::uint8_t value, std::uint8_t spread = kDefaultSdfSpread) {
    const float normalized = (static_cast<float>(value) - static_cast<float>(kSdfZero)) / 127.0f;
    return normalized * static_cast<float>(spread);
}

/// One rasterized glyph bitmap. `left`/`top` place the bitmap relative to the pen,
/// in whole pixels, with y pointing down: `top` is negative for accents above the
/// baseline and positive for descenders below it.
struct RasterizedGlyph {
    /// Format actually produced. A request for Color falls back to Alpha8 for
    /// fonts that only carry vector color layers (COLRv0), which FreeType does
    /// not composite.
    GlyphFormat format = GlyphFormat::Alpha8;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::int32_t left = 0;
    std::int32_t top = 0;
    /// Tightly packed rows: 1 byte per pixel for Alpha8/Distance, 4 for Color.
    std::vector<std::uint8_t> pixels;

    /// True when the glyph produced no bitmap (space, control character).
    bool isEmpty() const noexcept { return width == 0 || height == 0 || pixels.empty(); }
};

/// Rasterizes glyphs of an already opened face.
///
/// FreeType keeps all mutable glyph state on the face, so every call takes the
/// shared face mutex (see face_lock.hpp) and `FT_Set_Char_Size` state is part of
/// the request rather than a persistent setting.
class Rasterizer {
public:
    Rasterizer() = default;

    /// Pixel size in device pixels (DIP size times the DPI scale). `subpixelX`
    /// and `subpixelY` are fractions of a pixel in [0, 1) used for positioning;
    /// they are quantized to 1/4 pixel, which is what the glyph cache keys on.
    Result<RasterizedGlyph> rasterize(const std::shared_ptr<FontFace>& face,
                                      std::uint32_t glyphId,
                                      float pixelSize,
                                      GlyphFormat format,
                                      float subpixelX = 0.0f,
                                      float subpixelY = 0.0f);

    /// SDF spread in pixels; FreeType clamps it to its supported range.
    void setSdfSpread(std::uint8_t spread) noexcept { sdfSpread_ = spread; }

    std::uint8_t sdfSpread() const noexcept { return sdfSpread_; }

    /// Subpixel quantum: rasterizer results are bucketed to 1/4 pixel.
    static constexpr int kSubpixelSteps = 4;

private:
    std::uint8_t sdfSpread_ = kDefaultSdfSpread;
};

} // namespace jewel::detail
