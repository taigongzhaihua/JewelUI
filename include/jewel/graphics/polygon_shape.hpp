#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <vector>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// Edges a convex polygon may have and still take the analytic GPU path. The
/// renderer's instance layout carries exactly this many half planes, so the
/// tessellator and the GPU contract share one constant.
inline constexpr std::size_t kMaxPolygonEdges = 8;

/// Closed polygon. Convex or concave; the fill rule decides what the interior is
/// when edges cross themselves. Fewer than three points is an empty shape.
struct PolygonShape {
    std::vector<Point> points;
    FillRule fillRule = FillRule::NonZero;

    operator Shape() const;
};

} // namespace jewel
