#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <vector>

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

struct GradientStop {
    float offset = 0.0f;  // 0..1, normalised to be monotonic when building a Brush
    Color color;

    friend bool operator==(const GradientStop&, const GradientStop&) = default;
};

enum class GradientSpread { Clamp, Repeat, Mirror };
enum class GradientInterpolation { Linear, Oklab };

/// Sorts the stops, clamps offsets into 0..1 and forces them to be monotonic.
std::vector<GradientStop> normalizeGradientStops(std::vector<GradientStop> stops);

/// Coordinates are relative to the painted shape's bounds (0..1) unless the
/// brush transform maps them elsewhere.
struct LinearGradientBrush {
    Point start{0.0f, 0.0f};
    Point end{1.0f, 0.0f};
    std::vector<GradientStop> stops;
    GradientSpread spread = GradientSpread::Clamp;
    GradientInterpolation interpolation = GradientInterpolation::Linear;
    Transform2D transform;

    operator Brush() const;

    friend bool operator==(const LinearGradientBrush&, const LinearGradientBrush&) = default;
};

struct RadialGradientBrush {
    Point center{0.5f, 0.5f};
    Size radius{0.5f, 0.5f};  // elliptical radii
    Point origin{0.5f, 0.5f}; // focal point of the two-centre gradient
    std::vector<GradientStop> stops;
    GradientSpread spread = GradientSpread::Clamp;
    GradientInterpolation interpolation = GradientInterpolation::Linear;
    Transform2D transform;

    operator Brush() const;

    friend bool operator==(const RadialGradientBrush&, const RadialGradientBrush&) = default;
};

struct SweepGradientBrush {
    Point center{0.5f, 0.5f};
    float startAngle = 0.0f;  // radians
    float endAngle = 6.2831853f;
    std::vector<GradientStop> stops;
    Transform2D transform;

    operator Brush() const;

    friend bool operator==(const SweepGradientBrush&, const SweepGradientBrush&) = default;
};

} // namespace jewel
