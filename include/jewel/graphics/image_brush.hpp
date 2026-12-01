#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

enum class Stretch { None, Fill, Uniform, UniformToFill };
enum class TileMode { None, Tile, Mirror };
enum class Interpolation { Nearest, Linear, Cubic };

/// The four edges that must not be stretched when the image is scaled.
struct NineSlice {
    Thickness insets;

    friend bool operator==(const NineSlice&, const NineSlice&) = default;
};

/// The only way to paint an image: it owns the bitmap together with the source
/// rectangle, stretch/tile behaviour, tint and sampling mode.
struct ImageBrush {
    Bitmap image;
    /// Relative to the image: 0..1 on both axes, clamped when a Brush is built.
    Rect sourceRect{0.0f, 0.0f, 1.0f, 1.0f};
    Stretch stretch = Stretch::Fill;
    TileMode tile = TileMode::None;
    NineSlice nineSlice{};
    Interpolation interpolation = Interpolation::Linear;
    /// UV/texture transform: mirror, rotate or shift the sampled image.
    Transform2D transform;
    /// Multiplied over the sampled texel.
    Brush tint = SolidBrush{Color::fromArgb(0xFFFFFFFF)};

    operator Brush() const;

    friend bool operator==(const ImageBrush&, const ImageBrush&) = default;
};

} // namespace jewel
