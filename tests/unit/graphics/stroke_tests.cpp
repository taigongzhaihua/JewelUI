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

    // 负的段长钳制为零，而不是让图案反向运行。
    CHECK(dashes({6.0f, -4.0f}).normalizedPattern() == std::vector<float>{6.0f, 0.0f});
    // 奇数个段长会被复制一份，因此亮/暗始终交替。
    CHECK(dashes({6.0f, 4.0f, 2.0f}).normalizedPattern() ==
          std::vector<float>{6.0f, 4.0f, 2.0f, 6.0f, 4.0f, 2.0f});
    CHECK(dashes({6.0f, 4.0f}).period() == Catch::Approx(10.0f));

    // 没有任何正段长的图案不画虚线，回退为实线。
    CHECK(dashes({0.0f, 0.0f}).isEmpty());
    CHECK(dashes({-1.0f}).isEmpty());
    CHECK(dashes({0.0f, 0.0f}).isOn(3.0f));
}

TEST_CASE("Dash masks start with an on run and honour the offset", "[stroke][dash]") {
    const DashStyle dash = dashes({6.0f, 4.0f});

    // 亮 [0,6)，暗 [6,10)，亮 [10,16)……
    CHECK(dash.isOn(0.0f));
    CHECK(dash.isOn(5.9f));
    CHECK_FALSE(dash.isOn(6.0f));
    CHECK_FALSE(dash.isOn(9.9f));
    CHECK(dash.isOn(10.0f));
    CHECK(dash.isOn(15.9f));
    CHECK_FALSE(dash.isOn(16.0f));
    // 超过一个周期后掩码重复。
    CHECK(dash.isOn(20.5f));

    // 正偏移让图案沿轮廓前移：亮相区间变成 [6, 12)、[16, 22)，
    // 依此类推。
    const DashStyle shifted = dashes({6.0f, 4.0f}, 6.0f);
    CHECK_FALSE(shifted.isOn(4.5f));
    CHECK(shifted.isOn(7.0f));
    // 负偏移会回绕而不是越界：亮相区间为 [4, 10)。
    const DashStyle back = dashes({6.0f, 4.0f}, -6.0f);
    CHECK_FALSE(back.isOn(0.0f));
    CHECK(back.isOn(5.0f));
}

TEST_CASE("adjustToPerimeter closes the seam", "[stroke][dash]") {
    DashStyle dash = dashes({6.0f, 4.0f});
    dash.adjustToPerimeter = true;

    // 95 DIP 的轮廓配上 10 DIP 的周期，取整为 10 个 9.5 DIP 的周期，
    // 最后一格虚线因此与第一格严丝合缝。
    const DashStyle adjusted = dash.adjustedForPerimeter(95.0f);
    CHECK(adjusted.period() == Catch::Approx(9.5f));
    CHECK(adjusted.normalizedPattern()[0] / adjusted.period() == Catch::Approx(0.6f));

    // 比轮廓更长的图案会压缩成恰好一个周期。
    const DashStyle compressed = dashes({200.0f, 100.0f, 0.0f, 0.0f});
    DashStyle shrink = compressed;
    shrink.adjustToPerimeter = true;
    CHECK(shrink.adjustedForPerimeter(90.0f).period() == Catch::Approx(90.0f));

    // 未开启该标志时不做任何改动，退化输入原样返回。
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

    // 小于 1 的斜接上限会让接头反转。
    StrokeStyle degenerate;
    degenerate.miterLimit = 0.25f;
    CHECK(degenerate.effectiveMiterLimit() == 1.0f);
    degenerate.miterLimit = 4.0f;
    CHECK(degenerate.effectiveMiterLimit() == 4.0f);

    // 默认画笔是不透明黑色，因此默认的描边会绘制。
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

    // 负宽度折叠为零。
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

    // 可变与 const 访问器结果一致。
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

    // 吃光盒子的宽度不会留下可填充的区域。
    BorderStyle fat;
    fat.left.width = 50.0f;
    fat.right.width = 50.0f;
    const Rect collapsed = fat.innerBounds(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    CHECK(collapsed.width == 0.0f);
    CHECK(collapsed.height == 0.0f);

    // 每个角按其相邻的两条宽度收缩，且不会变成负值。
    const CornerRadii radii = border.innerRadii(CornerRadii{20.0f, 3.0f, 20.0f, 20.0f});
    CHECK(radii.topLeft == Catch::Approx(14.0f));     // 取左 6 与上 4 的较大者
    CHECK(radii.topRight == 0.0f);                    // 3 减右 8 与上 4 的较大者
    CHECK(radii.bottomRight == Catch::Approx(12.0f)); // 20 减 8 与 2 的较大者
    CHECK(radii.bottomLeft == Catch::Approx(14.0f));  // 20 减 6 与 2 的较大者
}

TEST_CASE("Outline lengths match the analytic shapes", "[stroke][metrics]") {
    // 正方形多边形：四条边长 10，再加收尾的那条边。
    const std::vector<jewel::Point> square{{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 10.0f}, {0.0f, 10.0f}};
    CHECK(jewel::detail::polygonPerimeter(square) == Catch::Approx(40.0f));

    // 圆：2 pi r。Ramanujan 公式对圆是精确的。
    CHECK(jewel::detail::ellipsePerimeter(Size{10.0f, 10.0f}) ==
          Catch::Approx(2.0f * std::numbers::pi_v<float> * 10.0f).epsilon(1e-5));

    // 无圆角的盒子就是矩形周长；倒圆角把四个角换成圆弧，总长保持不变，
    // 因此 100x100、半径 10 的盒子比直线部分短 8 段弧、长 4 段弧。
    CHECK(jewel::detail::roundedBoxPerimeter(Size{100.0f, 100.0f}, 0.0f) ==
          Catch::Approx(400.0f));
    const float rounded = jewel::detail::roundedBoxPerimeter(Size{100.0f, 100.0f}, 10.0f);
    const float expected = 2.0f * (80.0f + 80.0f) + 2.0f * std::numbers::pi_v<float> * 10.0f;
    CHECK(rounded == Catch::Approx(expected));

    // 退化输入返回 0，而不是 NaN。
    CHECK(jewel::detail::roundedBoxPerimeter(Size{0.0f, 10.0f}, 4.0f) == 0.0f);
    CHECK(jewel::detail::ellipsePerimeter(Size{0.0f, 0.0f}) == 0.0f);
    CHECK(jewel::detail::polygonPerimeter({}) == 0.0f);
}
