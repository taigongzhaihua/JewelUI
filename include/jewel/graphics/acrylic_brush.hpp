#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>

namespace jewel {

/// Translucent tint over a blurred, desaturated copy of what lies below: the
/// acrylic material used by title bars and flyouts.
struct AcrylicBrush {
    Color tint{0.12f, 0.12f, 0.12f, 0.72f};
    float blurRadius = 30.0f;   // DIP
    float noiseOpacity = 0.03f; // 0..1
    float noiseScale = 1.0f;    // 1.0 = one noise texel per device pixel
    float luminosity = 0.0f;    // -1..1, background brightness correction
    float saturation = 1.0f;    // background saturation correction
    EdgeMode edge = EdgeMode::Clamp;

    operator Brush() const;

    friend bool operator==(const AcrylicBrush&, const AcrylicBrush&) = default;
};

} // namespace jewel
