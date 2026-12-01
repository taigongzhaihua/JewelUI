#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// Dash pattern in DIP along an outline.
///
/// `pattern` is read as `on, off, on, off...` and starts with an "on" run, the
/// same way SVG's `stroke-dasharray` does. An odd count is duplicated, so
/// `{6, 4, 2}` behaves like `{6, 4, 2, 6, 4, 2}`. Negative entries clamp to zero
/// and an empty or zero length pattern means "solid".
struct DashStyle {
    std::vector<float> pattern;
    /// Phase advance along the outline in DIP; taken modulo the period, so
    /// animating it never changes the geometry.
    float offset = 0.0f;
    /// Scales the pattern so a closed outline ends exactly on a period boundary
    /// instead of showing a seam where the last dash meets the first.
    bool adjustToPerimeter = false;

    /// True when the pattern paints nothing that could be dashed, which renders
    /// as a solid line.
    bool isEmpty() const noexcept;

    /// Negatives clamped to zero and an odd count duplicated. Empty when the
    /// result has no positive length.
    std::vector<float> normalizedPattern() const;

    /// Sum of normalizedPattern(); 0 for an empty dash.
    float period() const noexcept;

    /// Pattern scaled so `perimeter` DIP of outline covers a whole number of
    /// periods. Returns `*this` unchanged unless adjustToPerimeter is set.
    DashStyle adjustedForPerimeter(float perimeter) const;

    /// True when the outline is painted at `arcLength` DIP from the start point.
    /// Hit testing and the CPU reference in the tests use this.
    bool isOn(float arcLength) const;

    friend bool operator==(const DashStyle&, const DashStyle&) = default;
};

} // namespace jewel
