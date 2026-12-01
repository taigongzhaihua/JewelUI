#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

enum class LineCap {
    /// The stroke stops dead at the endpoint.
    Butt,
    /// A half disc of the stroke width centred on the endpoint.
    Round,
    /// A half square: the stroke extends by half its width past the endpoint.
    Square,
};

enum class LineJoin {
    /// Outer edges meet in a point, limited by `miterLimit`.
    Miter,
    /// Outer edges are connected by an arc.
    Round,
    /// Outer edges are connected by a straight cut.
    Bevel,
};

/// How an outline is painted: the shape supplies the geometry, this supplies the
/// width, joins, dashes and paint.
///
/// The stroke is centred on the outline. Caps and joins only matter for open
/// contours; the analytic shapes are closed, so a uniformly wide band is all they
/// need until `Path` arrives with S5.1.
struct StrokeStyle {
    float width = 1.0f;
    LineCap cap = LineCap::Butt;
    LineJoin join = LineJoin::Miter;
    float miterLimit = 4.0f;
    /// Empty means a solid line.
    DashStyle dash;
    StrokeScaling scaling = StrokeScaling::ScaleWithShape;
    Brush brush = SolidBrush{Color::fromArgb(0xFF000000)};

    /// Negative widths collapse to zero, which draws nothing.
    float effectiveWidth() const noexcept;
    /// Never below 1: a miter limit under 1 would turn the join inside out.
    float effectiveMiterLimit() const noexcept;
    /// True when the stroke paints nothing.
    bool isEmpty() const noexcept;

    friend bool operator==(const StrokeStyle&, const StrokeStyle&) = default;
};

} // namespace jewel
