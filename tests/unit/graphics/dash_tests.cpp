// 描边与虚线（设计 02 §3.4，S5.2）：虚线模式铺排、`Path::dashed` 的切分与
// `Path::stroked` 的轮廓生成。
//
// 断言尽量用解析量：直线描边的面积就是“长度 × 线宽”，端点额外贡献半圆/方形面积，
// 连接方式用外角附近的点是否落在轮廓内来区分。

#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <catch_amalgamated.hpp>
#include <cmath>

using jewel::Color;
using jewel::DashStyle;
using jewel::FillRule;
using jewel::LineCap;
using jewel::LineJoin;
using jewel::Path;
using jewel::Point;
using jewel::Rect;
using jewel::SolidBrush;
using jewel::StrokeStyle;

namespace {

constexpr float kPi = 3.14159265358979323846f;

// 一条水平的开放线，从 (0,0) 到 (length,0)。
Path horizontalLine(float length) {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f}).lineTo(Point{length, 0.0f});
    return builder.build();
}

// 两段折线，在 (length,0) 处向下折 90 度。
Path cornerPolyline(float length) {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.lineTo(Point{length, 0.0f});
    builder.lineTo(Point{length, length});
    return builder.build();
}

// 以 0.25 DIP 步长统计轮廓覆盖面积：比逐点 contains 稳定，也不依赖渲染。
double coveredArea(const Path& path, Rect region, float step = 0.25f) {
    double area = 0.0;
    const double cell = static_cast<double>(step) * step;
    for (float y = region.y + step * 0.5f; y < region.bottom(); y += step) {
        for (float x = region.x + step * 0.5f; x < region.right(); x += step) {
            if (path.contains(Point{x, y})) {
                area += cell;
            }
        }
    }
    return area;
}

StrokeStyle strokeWith(float width, LineCap cap = LineCap::Butt,
                       LineJoin join = LineJoin::Miter, float miterLimit = 4.0f) {
    StrokeStyle style;
    style.width = width;
    style.cap = cap;
    style.join = join;
    style.miterLimit = miterLimit;
    style.brush = SolidBrush{Color::fromArgb(0xFFFFFFFF)};
    return style;
}

} // namespace

TEST_CASE("Dash patterns normalize like SVG stroke-dasharray", "[dash]") {
    DashStyle dash;
    dash.pattern = {10.0f, -4.0f, 2.0f};
    // 负值按 0 处理；奇数个段长重复一次，使实线与空隙成对出现。
    const std::vector<float> normalized = dash.normalizedPattern();
    REQUIRE(normalized.size() == 6);
    CHECK(normalized[0] == 10.0f);
    CHECK(normalized[1] == 0.0f);
    CHECK(normalized[2] == 2.0f);
    CHECK(normalized[3] == 10.0f);
    CHECK(normalized[4] == 0.0f);
    CHECK(normalized[5] == 2.0f);
    CHECK(dash.period() == Catch::Approx(24.0f));

    // 空模式或全零模式表示实线。
    CHECK(DashStyle{}.isEmpty());
    DashStyle zeros;
    zeros.pattern = {0.0f, 0.0f};
    CHECK(zeros.isEmpty());
    CHECK(DashStyle{}.isOn(12.0f));
}

TEST_CASE("Dash phase follows the offset", "[dash]") {
    DashStyle dash;
    dash.pattern = {10.0f, 10.0f};
    CHECK(dash.period() == Catch::Approx(20.0f));

    // 弧长 0 处实线段开始；5 在实线段内、10 在空隙、15 在空隙、20 回到实线段。
    CHECK(dash.isOn(0.0f));
    CHECK(dash.isOn(5.0f));
    CHECK_FALSE(dash.isOn(10.0f));
    CHECK_FALSE(dash.isOn(15.0f));
    CHECK(dash.isOn(20.0f));

    // 相位偏移半个周期后虚实互换；负偏移同样按周期取模。
    DashStyle shifted = dash;
    shifted.offset = 10.0f;
    CHECK_FALSE(shifted.isOn(0.0f));
    CHECK(shifted.isOn(10.0f));
    DashStyle backwards = dash;
    backwards.offset = -10.0f;
    CHECK_FALSE(backwards.isOn(0.0f));
    CHECK(backwards.isOn(10.0f));
}

TEST_CASE("Adjusting to the perimeter fits whole periods", "[dash]") {
    DashStyle dash;
    dash.pattern = {10.0f, 10.0f};
    dash.adjustToPerimeter = true;
    // 周长 95、周期 20：4.75 个周期，取最接近的 5 个，每段缩到 19 铺满。
    const DashStyle adjusted = dash.adjustedForPerimeter(95.0f);
    CHECK(adjusted.period() == Catch::Approx(19.0f));
    CHECK(adjusted.isOn(0.0f));
    CHECK(adjusted.isOn(9.0f));
    CHECK_FALSE(adjusted.isOn(10.0f));
    // 缩放后正好在周期边界收尾，接缝处虚实与起点一致。
    CHECK(adjusted.isOn(95.0f));
    // 未开启时原样返回。
    DashStyle plain = dash;
    plain.adjustToPerimeter = false;
    CHECK(plain.adjustedForPerimeter(95.0f).period() == Catch::Approx(20.0f));
}

TEST_CASE("Dashing a line cuts it into spans", "[dash]") {
    const Path line = horizontalLine(100.0f);
    DashStyle dash;
    dash.pattern = {10.0f, 10.0f};

    const Path dashed = line.dashed(dash);
    REQUIRE(dashed.subpathCount() == 5);
    double length = 0.0;
    for (std::size_t index = 0; index < dashed.subpathCount(); ++index) {
        const std::span<const Point> piece = dashed.subpath(index);
        REQUIRE(piece.size() == 2);
        CHECK_FALSE(dashed.isSubpathClosed(index));
        length += std::abs(piece.back().x - piece.front().x);
        // 每段都从实线段开始的位置起算：0、20、40、60、80。
        CHECK(piece.front().x == Catch::Approx(static_cast<float>(index) * 20.0f).margin(0.01f));
        CHECK(piece.back().x == Catch::Approx(static_cast<float>(index) * 20.0f + 10.0f)
                                    .margin(0.01f));
    }
    CHECK(length == Catch::Approx(50.0f).margin(0.1f));

    // 相位偏移把空隙挪到起点：第一段实线因此从 10 开始，最后一段收在终点。
    DashStyle shifted = dash;
    shifted.offset = 10.0f;
    const Path offset = line.dashed(shifted);
    REQUIRE(offset.subpathCount() == 5);
    CHECK(offset.subpath(0).front().x == Catch::Approx(10.0f).margin(0.01f));
    CHECK(offset.subpath(0).back().x == Catch::Approx(20.0f).margin(0.01f));
    CHECK(offset.subpath(4).front().x == Catch::Approx(90.0f).margin(0.01f));
    CHECK(offset.subpath(4).back().x == Catch::Approx(100.0f).margin(0.01f));
    CHECK(line.dashed(DashStyle{}) == line);
    CHECK(line.dashed(DashStyle{}) == line);
}

TEST_CASE("A dash crossing the seam stays one piece", "[dash]") {
    // 周长 400，模式 30/20：第 8 段正好跨过起点。
    jewel::detail::PathBuilder builder;
    builder.addRect(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    const Path square = builder.build();

    DashStyle dash;
    dash.pattern = {30.0f, 20.0f};
    const Path dashed = square.dashed(dash);
    // 400 / 50 = 8 段实线，跨接缝的那段仍然是一条子路径。
    REQUIRE(dashed.subpathCount() == 8);

    float total = 0.0f;
    for (std::size_t index = 0; index < dashed.subpathCount(); ++index) {
        const std::span<const Point> piece = dashed.subpath(index);
        for (std::size_t segment = 1; segment < piece.size(); ++segment) {
            const Point delta{piece[segment].x - piece[segment - 1].x,
                              piece[segment].y - piece[segment - 1].y};
            total += std::sqrt(delta.x * delta.x + delta.y * delta.y);
        }
    }
    CHECK(total == Catch::Approx(240.0f).margin(0.5f));
}

TEST_CASE("Stroking a line covers length times width", "[dash]") {
    const Path line = horizontalLine(100.0f);

    const Path butt = line.stroked(strokeWith(10.0f));
    REQUIRE_FALSE(butt.isEmpty());
    CHECK(butt.fillRule() == FillRule::NonZero);
    CHECK(butt.bounds() == (Rect{0.0f, -5.0f, 100.0f, 10.0f}));
    CHECK(butt.contains(Point{50.0f, 0.0f}));
    CHECK_FALSE(butt.contains(Point{50.0f, 5.5f}));
    CHECK(coveredArea(butt, Rect{-10.0f, -10.0f, 120.0f, 20.0f}) ==
          Catch::Approx(1000.0).epsilon(0.01));

    // 圆端点向两端各延伸半个线宽，额外面积是两个半圆。
    const Path round = line.stroked(strokeWith(10.0f, LineCap::Round));
    CHECK(round.bounds().x == Catch::Approx(-5.0f).margin(0.01f));
    CHECK(round.bounds().width == Catch::Approx(110.0f).margin(0.01f));
    CHECK(coveredArea(round, Rect{-10.0f, -10.0f, 120.0f, 20.0f}) ==
          Catch::Approx(1000.0 + kPi * 25.0).epsilon(0.02));

    // 方形端点延伸半宽但不加圆角。
    const Path square = line.stroked(strokeWith(10.0f, LineCap::Square));
    CHECK(square.bounds() == (Rect{-5.0f, -5.0f, 110.0f, 10.0f}));
    CHECK(coveredArea(square, Rect{-10.0f, -10.0f, 120.0f, 20.0f}) ==
          Catch::Approx(1100.0).epsilon(0.01));
}

TEST_CASE("Joins decide how far the corner reaches", "[dash]") {
    const Path corner = cornerPolyline(100.0f);
    // 外角位于 (105, -5)：斜接把它填满。
    const Path miter = corner.stroked(strokeWith(10.0f, LineCap::Butt, LineJoin::Miter));
    CHECK(miter.contains(Point{104.0f, -4.0f}));
    CHECK(miter.distance(Point{104.0f, -4.0f}) < 0.0f);

    // 斜切把外角削掉：角落点落到轮廓外。
    const Path bevel = corner.stroked(strokeWith(10.0f, LineCap::Butt, LineJoin::Bevel));
    CHECK_FALSE(bevel.contains(Point{104.0f, -4.0f}));
    CHECK(bevel.contains(Point{100.0f, 0.0f}));
    // 斜切面积比斜接小，差值是那个三角形。
    const Rect region{-10.0f, -10.0f, 130.0f, 130.0f};
    const double miterArea = coveredArea(miter, region);
    const double bevelArea = coveredArea(bevel, region);
    // 两条边长各 100、宽 10，加上一份重叠。
    CHECK(miterArea == Catch::Approx(2000.0 - 100.0 + 100.0).epsilon(0.02));
    CHECK(bevelArea < miterArea);

    // 圆角介于两者之间：角落点被圆弧覆盖，但不到斜接的尖角处。
    const Path round = corner.stroked(strokeWith(10.0f, LineCap::Butt, LineJoin::Round));
    CHECK(round.contains(Point{102.0f, -2.0f}));
    CHECK(round.distance(Point{104.5f, -4.5f}) > 0.0f);
    const double roundArea = coveredArea(round, region);
    CHECK(roundArea > bevelArea);
    CHECK(roundArea < miterArea + 0.5);
}

TEST_CASE("A rounded join at a 180-degree reversal forms a cap", "[dash]") {
    // 原路折返：弧线或折线在顶点处方向正好相反。斜接交点在无穷远，圆角连接必须
    // 退化成半圆端帽，不能甩出几十倍长的尖刺。
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.lineTo(Point{0.0f, 100.0f});
    builder.lineTo(Point{0.0f, 20.0f});
    const Path cusp = builder.build();

    const Path round = cusp.stroked(strokeWith(10.0f, LineCap::Butt, LineJoin::Round));
    REQUIRE_FALSE(round.isEmpty());
    CHECK(round.bounds().x == Catch::Approx(-5.0f).margin(0.05f));
    CHECK(round.bounds().width == Catch::Approx(10.0f).margin(0.05f));
    CHECK(round.bounds().y == Catch::Approx(0.0f).margin(0.05f));
    CHECK(round.bounds().height == Catch::Approx(105.0f).margin(0.05f));
    CHECK(round.contains(Point{0.0f, 104.0f}));
    CHECK_FALSE(round.contains(Point{0.0f, 106.0f}));
    CHECK(coveredArea(round, Rect{-10.0f, -10.0f, 20.0f, 125.0f}) ==
          Catch::Approx(1000.0 + kPi * 25.0f * 0.5f).epsilon(0.03));

    // 斜接与斜切在折返处也保持有限范围。
    for (const LineJoin join : {LineJoin::Miter, LineJoin::Bevel}) {
        const Path outline = cusp.stroked(strokeWith(10.0f, LineCap::Butt, join, 100.0f));
        REQUIRE_FALSE(outline.isEmpty());
        CHECK(outline.bounds().x == Catch::Approx(-5.0f).margin(0.05f));
        CHECK(outline.bounds().right() == Catch::Approx(5.0f).margin(0.05f));
        CHECK(outline.bounds().y == Catch::Approx(0.0f).margin(0.05f));
        CHECK(outline.bounds().bottom() == Catch::Approx(100.0f).margin(0.05f));
    }
}

TEST_CASE("The miter limit falls back to a bevel", "[dash]") {
    // 很尖的角：折回 20 度的折线，斜接因子约 10，远超默认的 4。
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.lineTo(Point{100.0f, 0.0f});
    builder.lineTo(Point{0.0f, 20.0f});
    const Path sharp = builder.build();

    const Path limited = sharp.stroked(strokeWith(10.0f, LineCap::Butt, LineJoin::Miter, 4.0f));
    const Path unlimited = sharp.stroked(strokeWith(10.0f, LineCap::Butt, LineJoin::Miter, 100.0f));
    // 斜接尖角沿角平分线伸出约 50 DIP；超出限制时改用斜切，止于顶点法向处。
    CHECK(unlimited.bounds().right() == Catch::Approx(150.5f).margin(0.5f));
    CHECK(limited.bounds().right() == Catch::Approx(101.0f).margin(0.5f));
    // 尖角内部的点只在放宽限制后才被覆盖。
    CHECK(unlimited.contains(Point{130.0f, -3.0f}));
    CHECK_FALSE(limited.contains(Point{130.0f, -3.0f}));
    // 两者只差顶点外那块三角形：底约 50.5、高约 9.9。
    const Rect region{-10.0f, -10.0f, 170.0f, 50.0f};
    CHECK(coveredArea(unlimited, region) - coveredArea(limited, region) ==
          Catch::Approx(250.0).margin(6.0));
}

TEST_CASE("Stroking a closed contour makes a ring", "[dash]") {
    jewel::detail::PathBuilder builder;
    builder.addRect(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    const Path square = builder.build();

    const Path ring = square.stroked(strokeWith(10.0f));
    REQUIRE_FALSE(ring.isEmpty());
    // 四条边各 100 DIP 长、10 DIP 宽。
    CHECK(coveredArea(ring, Rect{-10.0f, -10.0f, 120.0f, 120.0f}) ==
          Catch::Approx(4000.0).epsilon(0.02));
    // 中点在外，轮廓在里。
    CHECK_FALSE(ring.contains(Point{50.0f, 50.0f}));
    CHECK(ring.contains(Point{50.0f, 2.0f}));
    CHECK(ring.contains(Point{0.0f, 50.0f}));
    CHECK_FALSE(ring.contains(Point{7.0f, 50.0f}));
    // 环的外边界在 -5，内边界在 5。
    CHECK(ring.bounds() == (Rect{-5.0f, -5.0f, 110.0f, 110.0f}));
    CHECK(ring.distance(Point{50.0f, -5.0f}) == Catch::Approx(0.0f).margin(0.05f));
    CHECK(ring.distance(Point{50.0f, 0.0f}) == Catch::Approx(-5.0f).margin(0.05f));
}

TEST_CASE("Overlapping stroked subpaths are united without internal edges", "[dash]") {
    jewel::detail::PathBuilder cross;
    cross.moveTo(Point{0.0f, 0.0f});
    cross.lineTo(Point{100.0f, 0.0f});
    cross.moveTo(Point{50.0f, -50.0f});
    cross.lineTo(Point{50.0f, 50.0f});
    const Path crossPath = cross.build();

    const Path crossOutline = crossPath.stroked(strokeWith(10.0f, LineCap::Butt));
    REQUIRE_FALSE(crossOutline.isEmpty());
    // 十字并集是一条外轮廓，而不是两条互相穿插的带子。
    CHECK(crossOutline.subpathCount() == 1);
    CHECK(coveredArea(crossOutline, Rect{-10.0f, -60.0f, 120.0f, 120.0f}) ==
          Catch::Approx(1900.0).epsilon(0.01));

    // 闭合轮廓的描边环与一条穿过它的线相并：孔仍然保留，线也把环连成一体。
    jewel::detail::PathBuilder ringAndLine;
    ringAndLine.addRect(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    ringAndLine.moveTo(Point{50.0f, -20.0f});
    ringAndLine.lineTo(Point{50.0f, 120.0f});
    const Path united = ringAndLine.build().stroked(strokeWith(10.0f, LineCap::Butt));
    REQUIRE_FALSE(united.isEmpty());
    CHECK(united.contains(Point{50.0f, 50.0f}));
    CHECK(united.contains(Point{50.0f, 2.0f}));
    CHECK_FALSE(united.contains(Point{20.0f, 50.0f}));
    CHECK(coveredArea(united, Rect{-10.0f, -30.0f, 120.0f, 160.0f}) ==
          Catch::Approx(5200.0).epsilon(0.01));
}

TEST_CASE("A dashed stroke is stroked span by span", "[dash]") {
    const Path line = horizontalLine(100.0f);
    StrokeStyle style = strokeWith(4.0f, LineCap::Butt);
    style.dash.pattern = {10.0f, 10.0f};

    const Path outline = line.stroked(style);
    REQUIRE_FALSE(outline.isEmpty());
    // 五段 10 DIP 长、4 DIP 宽的矩形。
    CHECK(coveredArea(outline, Rect{-5.0f, -5.0f, 110.0f, 10.0f}) ==
          Catch::Approx(5.0 * 10.0 * 4.0).epsilon(0.03));
    CHECK(outline.contains(Point{5.0f, 0.0f}));
    CHECK_FALSE(outline.contains(Point{15.0f, 0.0f}));
    CHECK(outline.contains(Point{25.0f, 0.0f}));

    // 圆端点在每一段两端各加一个半圆，端点因此仍由虚线切分决定。
    style.cap = LineCap::Round;
    const Path rounded = line.stroked(style);
    CHECK(coveredArea(rounded, Rect{-5.0f, -5.0f, 110.0f, 10.0f}) ==
          Catch::Approx(5.0 * (10.0 * 4.0 + kPi * 4.0)).epsilon(0.03));
}

TEST_CASE("Stroking an empty path or zero width paints nothing", "[dash]") {
    CHECK(Path{}.stroked(strokeWith(10.0f)).isEmpty());
    CHECK(horizontalLine(50.0f).stroked(strokeWith(0.0f)).isEmpty());
    // 空虚线模式返回原路径，便于与 `stroked` 组合时保持无操作。
    CHECK(horizontalLine(50.0f).dashed(DashStyle{}).subpathCount() == 1);
}
