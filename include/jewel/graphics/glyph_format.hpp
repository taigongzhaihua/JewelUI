#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// How a rasterized glyph bitmap is stored, and how the glyph pipeline samples it.
///
/// The text rasterizer produces it and the renderer specializes on it, so it has
/// exactly one definition. The numeric values are part of the shader contract:
/// `shaders/text.hlsl` receives the value as the `GLYPH_FORMAT` specialization
/// constant, and each glyph instance stores it in its `flags` field.
enum class GlyphFormat : std::uint8_t {
    /// R8 coverage: the red channel is the glyph's alpha.
    Alpha8 = 0,
    /// R8 signed distance as the SDF rasterizer writes it: 128 is the outline,
    /// larger is inside the glyph, smaller outside. The shader converts the value
    /// back into a pixel distance before taking coverage.
    Distance = 1,
    /// RGBA8 straight alpha, used for color bitmaps.
    Color = 2,
};

} // namespace jewel
