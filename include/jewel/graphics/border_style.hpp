#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/stroke_style.hpp>

namespace jewel {

enum class BorderEdge { Top, Right, Bottom, Left };

/// One independently configured edge of a border: its own width, paint, caps,
/// joins, dash and scaling mode.
struct EdgeStroke {
    float width = 0.0f;
    Brush brush;
    LineCap cap = LineCap::Butt;
    LineJoin join = LineJoin::Miter;
    float miterLimit = 4.0f;
    DashStyle dash;
    StrokeScaling scaling = StrokeScaling::ScaleWithShape;

    /// Negative widths collapse to zero, which draws nothing.
    float effectiveWidth() const noexcept;
    bool isEmpty() const noexcept;

    friend bool operator==(const EdgeStroke&, const EdgeStroke&) = default;
};

/// Four independently configured edges drawn as one continuous band.
///
/// The band is the area between the outer outline and an inner outline inset by
/// each edge's own width, so corners are filled by whichever edge reaches them and
/// never show a seam, a gap or a double blend. Edge widths therefore sum at the
/// corners, exactly like CSS borders do.
struct BorderStyle {
    EdgeStroke top;
    EdgeStroke right;
    EdgeStroke bottom;
    EdgeStroke left;
    /// Radii of the outer outline; zeroes inherit the shape's corners.
    CornerRadii radii{};
    /// Multiplied into every edge's paint.
    float opacity = 1.0f;

    const EdgeStroke& edge(BorderEdge which) const noexcept;
    EdgeStroke& edge(BorderEdge which) noexcept;

    /// True when no edge paints anything.
    bool isEmpty() const noexcept;

    /// `bounds` shrunk by the four widths; empty (zero sized) when the widths eat
    /// the whole box.
    Rect innerBounds(const Rect& bounds) const noexcept;

    /// Inner corner radii: each corner reduced by its two adjacent widths.
    CornerRadii innerRadii(const CornerRadii& outer) const noexcept;

    friend bool operator==(const BorderStyle&, const BorderStyle&) = default;
};

} // namespace jewel
