#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <vector>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// Closed polygon. Convex or concave; the fill rule decides what the interior is
/// when edges cross themselves. Fewer than three points is an empty shape.
struct PolygonShape {
    std::vector<Point> points;
    FillRule fillRule = FillRule::NonZero;

    operator Shape() const;
};

} // namespace jewel
