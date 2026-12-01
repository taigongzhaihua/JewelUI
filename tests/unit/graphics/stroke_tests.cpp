#include <catch_amalgamated.hpp>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include "graphics/stroke_metrics.hpp"

#include <numbers>
#include <vector>

namespace {

using jewel::BorderEdge;
using jewel::BorderStyle;
using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::DashStyle;
using jewel::EdgeStroke;
using jewel::LineCap;
using jewel::LineJoin;
using jewel::Rect;
using jewel::Size;
using jewel::SolidBrush;
using jewel::StrokeScaling;
using jewel::StrokeStyle;

const Color kInk = Color::fromHex(0x112233);

DashStyle dashes(std::vector<float> pattern, float offset = 0.0f) {
    DashStyle dash;
    dash.pattern = std::move(pattern);
    dash.offset = offset;
    return dash;
}

} // namespace

TEST_CASE("Dash patterns normalize like stroke-dasharray", "[stroke][dash]") {
    CHECK(dashes({}).isEmpty());
    CHECK(dashes({6.0f, 4.0f}).isEmpty() == false);

    // Negative runs clamp to zero instead of running the pattern backwards.
    CHECK(dashes({6.0f, -4.0f}).normalizedPattern() == std::vector<float>{6.0f, 0.0f});
    // An odd count is duplicated, so on/off always alternates.
    CHECK(dashes({6.0f, 4.0f, 2.0f}).normalizedPattern() ==
          std::vector<float>{6.0f, 4.0f, 2.0f, 6.0f, 4.0f, 2.0f});
    CHECK(dashes({6.0f, 4.0f}).period() == Catch::Approx(10.0f));

    // A pattern without any positive run paints nothing and falls back to solid.
    CHECK(dashes({0.0f, 0.0f}).isEmpty());
    CHECK(dashes({-1.0f}).isEmpty());
    CHECK(dashes({0.0f, 0.0f}).isOn(3.0f));
}

TEST_CASE("Dash masks start with an on run and honour the offset", "[stroke][dash]") {
    const DashStyle dash = dashes({6.0f, 4.0f});

    // on [0,6), off [6,10), on [10,16) ...
    CHECK(dash.isOn(0.0f));
    CHECK(dash.isOn(5.9f));
    CHECK_FALSE(dash.isOn(6.0f));
    CHECK_FALSE(dash.isOn(9.9f));
    CHECK(dash.isOn(10.0f));
    CHECK(dash.isOn(15.9f));
    CHECK_FALSE(dash.isOn(16.0f));
    // Past one period the mask repeats.
    CHECK(dash.isOn(20.5f));

    // A positive offset advances the pattern along the outline: the on runs move
    // to [6, 12), [16, 22) and so on.
    const DashStyle shifted = dashes({6.0f, 4.0f}, 6.0f);
    CHECK_FALSE(shifted.isOn(4.5f));
    CHECK(shifted.isOn(7.0f));
    // Negative offsets wrap instead of going out of range: on runs are [4, 10).
    const DashStyle back = dashes({6.0f, 4.0f}, -6.0f);
    CHECK_FALSE(back.isOn(0.0f));
    CHECK(back.isOn(5.0f));
}

TEST_CASE("adjustToPerimeter closes the seam", "[stroke][dash]") {
    DashStyle dash = dashes({6.0f, 4.0f});
    dash.adjustToPerimeter = true;

    // 95 DIP of outline with a 10 DIP period rounds to 10 periods of 9.5 DIP, so
    // the last dash meets the first exactly.
    const DashStyle adjusted = dash.adjustedForPerimeter(95.0f);
    CHECK(adjusted.period() == Catch::Approx(9.5f));
    CHECK(adjusted.normalizedPattern()[0] / adjusted.period() == Catch::Approx(0.6f));

    // A pattern longer than the outline collapses into exactly one period.
    const DashStyle compressed = dashes({200.0f, 100.0f, 0.0f, 0.0f});
    DashStyle shrink = compressed;
    shrink.adjustToPerimeter = true;
    CHECK(shrink.adjustedForPerimeter(90.0f).period() == Catch::Approx(90.0f));

    // Without the flag nothing changes, and degenerate input is passed through.
    DashStyle plain = dashes({6.0f, 4.0f});
    CHECK(plain.adjustedForPerimeter(95.0f).period() == Catch::Approx(10.0f));
    CHECK(dash.adjustedForPerimeter(0.0f).period() == Catch::Approx(10.0f));
}

TEST_CASE("StrokeStyle validates width, miter limit and paint", "[stroke]") {
    StrokeStyle stroke;
    CHECK(stroke.width == 1.0f);
    CHECK(stroke.cap == LineCap::Butt);
    CHECK(stroke.join == LineJoin::Miter);
    CHECK(stroke.scaling == StrokeScaling::ScaleWithShape);
    CHECK_FALSE(stroke.isEmpty());

    stroke.width = -2.0f;
    CHECK(stroke.effectiveWidth() == 0.0f);
    CHECK(stroke.isEmpty());

    StrokeStyle thin;
    thin.width = 0.5f;
    CHECK(thin.effectiveWidth() == 0.5f);
    CHECK_FALSE(thin.isEmpty());

    StrokeStyle noPaint;
    noPaint.brush = Brush::none();
    CHECK(noPaint.isEmpty());

    // A miter limit below 1 would invert the join.
    StrokeStyle degenerate;
    degenerate.miterLimit = 0.25f;
    CHECK(degenerate.effectiveMiterLimit() == 1.0f);
    degenerate.miterLimit = 4.0f;
    CHECK(degenerate.effectiveMiterLimit() == 4.0f);

    // Default paint is opaque black, so a default stroke draws.
    CHECK_FALSE(StrokeStyle{}.isEmpty());
}

TEST_CASE("Border edges are addressable and validated independently", "[stroke][border]") {
    BorderStyle border;
    CHECK(border.isEmpty());
    CHECK(border.top.effectiveWidth() == 0.0f);

    border.top.width = 2.0f;
    border.top.brush = SolidBrush{kInk};
    CHECK_FALSE(border.isEmpty());
    CHECK_FALSE(border.top.isEmpty());
    CHECK(border.right.isEmpty());

    // Negative widths collapse to zero.
    BorderStyle negative;
    negative.left.width = -3.0f;
    negative.left.brush = SolidBrush{kInk};
    CHECK(negative.left.effectiveWidth() == 0.0f);
    CHECK(negative.isEmpty());

    BorderStyle transparent;
    transparent.top.width = 1.0f;
    transparent.top.brush = SolidBrush{kInk};
    transparent.opacity = 0.0f;
    CHECK(transparent.isEmpty());

    // Mutable and const accessors agree.
    border.edge(BorderEdge::Bottom).width = 5.0f;
    CHECK(border.bottom.width == 5.0f);
    const BorderStyle& view = border;
    CHECK(view.edge(BorderEdge::Bottom).width == 5.0f);
    CHECK(&view.edge(BorderEdge::Right) == &view.right);
}

TEST_CASE("Border insets the inner outline by each edge width", "[stroke][border]") {
    BorderStyle border;
    border.top.width = 4.0f;
    border.right.width = 8.0f;
    border.bottom.width = 2.0f;
    border.left.width = 6.0f;

    const Rect inner = border.innerBounds(Rect{10.0f, 20.0f, 100.0f, 60.0f});
    CHECK(inner.x == 16.0f);
    CHECK(inner.y == 24.0f);
    CHECK(inner.width == Catch::Approx(86.0f));   // 100 - 6 - 8
    CHECK(inner.height == Catch::Approx(54.0f));  // 60 - 4 - 2

    // Widths that eat the box leave nothing to fill.
    BorderStyle fat;
    fat.left.width = 50.0f;
    fat.right.width = 50.0f;
    const Rect collapsed = fat.innerBounds(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    CHECK(collapsed.width == 0.0f);
    CHECK(collapsed.height == 0.0f);

    // Each corner shrinks by its two adjacent widths, and never goes negative.
    const CornerRadii radii = border.innerRadii(CornerRadii{20.0f, 3.0f, 20.0f, 20.0f});
    CHECK(radii.topLeft == Catch::Approx(14.0f));     // max(left 6, top 4)
    CHECK(radii.topRight == 0.0f);                    // 3 - max(right 8, top 4)
    CHECK(radii.bottomRight == Catch::Approx(12.0f)); // 20 - max(8, 2)
    CHECK(radii.bottomLeft == Catch::Approx(14.0f));  // 20 - max(6, 2)
}

TEST_CASE("Outline lengths match the analytic shapes", "[stroke][metrics]") {
    // A square polygon: four sides of 10 plus the closing side.
    const std::vector<jewel::Point> square{{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 10.0f}, {0.0f, 10.0f}};
    CHECK(jewel::detail::polygonPerimeter(square) == Catch::Approx(40.0f));

    // A circle: 2 pi r. The Ramanujan form is exact for a circle.
    CHECK(jewel::detail::ellipsePerimeter(Size{10.0f, 10.0f}) ==
          Catch::Approx(2.0f * std::numbers::pi_v<float> * 10.0f).epsilon(1e-5));

    // A flat box has the rectangle perimeter; rounding trades corners for arcs
    // while keeping the length, so a 100x100 box with radius 10 is 8 arcs shorter
    // than its straight run and 4 arcs longer.
    CHECK(jewel::detail::roundedBoxPerimeter(Size{100.0f, 100.0f}, 0.0f) ==
          Catch::Approx(400.0f));
    const float rounded = jewel::detail::roundedBoxPerimeter(Size{100.0f, 100.0f}, 10.0f);
    const float expected = 2.0f * (80.0f + 80.0f) + 2.0f * std::numbers::pi_v<float> * 10.0f;
    CHECK(rounded == Catch::Approx(expected));

    // Degenerate inputs are zero, not NaN.
    CHECK(jewel::detail::roundedBoxPerimeter(Size{0.0f, 10.0f}, 4.0f) == 0.0f);
    CHECK(jewel::detail::ellipsePerimeter(Size{0.0f, 0.0f}) == 0.0f);
    CHECK(jewel::detail::polygonPerimeter({}) == 0.0f);
}
