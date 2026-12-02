#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>

namespace jewel::style {

/// How a surface at one elevation looks (design 08 §4.2/§5.4).
///
/// `surface` already carries the tonal tint: the pack bakes `Primary` over
/// `Surface` at the elevation's percentage, so a control paints the elevation and
/// does not mix colours itself. The shadow is an SDF offset shape (design 03), not
/// a nine-patch bitmap.
struct ElevationStyle {
    /// Filled surface as the pack sees it; `Theme` recomputes it per colour scheme
    /// from `surfaceTint`, so a control never mixes the tint itself.
    Brush surface;
    /// Shadow paint; alpha encodes the elevation's strength.
    Brush shadow;
    /// Gaussian blur radius of the shadow, in DIP.
    float shadowBlur = 0.0f;
    /// Shadow offset from the shape, in DIP.
    Point shadowOffset{0.0f, 1.0f};
    /// Share of `Primary` blended into `Surface` for the tonal surface (0 = none).
    float surfaceTint = 0.0f;

    friend bool operator==(const ElevationStyle&, const ElevationStyle&) = default;
};

} // namespace jewel::style
