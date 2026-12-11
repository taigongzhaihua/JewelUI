#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

namespace {

using jewel::ArcSegment;
using jewel::BoxShape;
using jewel::BooleanOp;
using jewel::CornerRadii;
using jewel::CornerSmoothing;
using jewel::EllipseShape;
using jewel::FillRule;
using jewel::GroupShape;
using jewel::PathFigure;
using jewel::PathShape;
using jewel::Point;
using jewel::PolygonShape;
using jewel::Rect;
using jewel::Shape;
using jewel::Size;
using jewel::SweepDirection;
using jewel::Thickness;
using jewel::Transform2D;

// 参照实现：用两个形状各自的 `contains()` 采样它们的布尔结果，全程在 CPU 上
// 计算，不依赖任何 SDF 假设。下面会扫网格独立检查每个点；这里是判据。
bool referenceContains(BooleanOp op, bool inA, bool inB) {
    switch (op) {
    case BooleanOp::Union:
        return inA || inB;
    case BooleanOp::Intersect:
        return inA && inB;
    case BooleanOp::Subtract:
        return inA && !inB;
    case BooleanOp::Exclude:
        return inA != inB;
    }
    return false;
}

Shape makeBox(Size size) {
    return BoxShape{.size = size};
}

Shape makeCircle(Rect bounds) {
    return EllipseShape{.bounds = bounds};
}

} // namespace

TEST_CASE("An empty shape contains nothing", "[shape]") {
    const Shape shape;
    CHECK(shape.isEmpty());
    CHECK(shape.bounds() == Rect{});
    CHECK_FALSE(shape.contains(Point{0.0f, 0.0f}));
    CHECK(std::isinf(shape.distance(Point{0.0f, 0.0f})));
    CHECK(shape.transformed(Transform2D::translation(Point{5.0f, 5.0f})).isEmpty());
}

TEST_CASE("A box reports its bounds and distances", "[shape]") {
    const Shape box = makeBox(Size{100.0f, 40.0f});
    REQUIRE_FALSE(box.isEmpty());
    CHECK(box.bounds() == Rect{0.0f, 0.0f, 100.0f, 40.0f});

    CHECK(box.contains(Point{50.0f, 20.0f}));
    CHECK(box.contains(Point{1.0f, 1.0f}));
    CHECK_FALSE(box.contains(Point{-1.0f, 20.0f}));
    CHECK_FALSE(box.contains(Point{101.0f, 20.0f}));

    CHECK(box.distance(Point{50.0f, 20.0f}) == Catch::Approx(-20.0f).margin(0.001f));
    CHECK(box.distance(Point{-5.0f, 20.0f}) == Catch::Approx(5.0f).margin(0.001f));
    CHECK(box.distance(Point{100.0f, 20.0f}) == Catch::Approx(0.0f).margin(0.001f));
}

TEST_CASE("A rectangle keeps its bounds when it starts at a negative offset", "[shape]") {
    // 圆角矩形的位置是"左/上内缩"表达的，而负内缩按 0 处理——负原点因此必须在
    // `rectShape()` 里换成平移，否则左/上那段会被悄悄截掉（控件把状态层画到边界外时会
    // 变成半个圆）。
    const Shape offset =
        rectShape(Rect{-10.0f, 2.0f, 40.0f, 40.0f}, CornerRadii::uniform(20.0f));
    REQUIRE_FALSE(offset.isEmpty());
    CHECK(offset.bounds() == Rect{-10.0f, 2.0f, 40.0f, 40.0f});
    CHECK(offset.contains(Point{-9.0f, 22.0f}));
    CHECK_FALSE(offset.contains(Point{-11.0f, 22.0f}));
    CHECK(offset.contains(Point{10.0f, 22.0f}));
    // 半径等于半个边长时是一个整圆：圆心处距离就是负半径。
    CHECK(offset.distance(Point{10.0f, 22.0f}) == Catch::Approx(-20.0f).margin(0.01f));
}

TEST_CASE("A half-turn arc stays a semicircle", "[shape]") {
    // 端点正好相隔一个直径时，椭圆参数的解落在边界上（分母趋 0）。圆环进度正是靠
    // "半圈一段"拼出整圈与长弧，所以这条边界必须仍然画出右半圆，而不是退化成那条弦
    // 或整圈。
    const PathShape half{.figures = {PathFigure{
        .startPoint = Point{50.0f, 0.0f},
        .segments = {ArcSegment{.point = Point{50.0f, 100.0f},
                                .size = Size{50.0f, 50.0f},
                                .sweepDirection = SweepDirection::Clockwise}},
    }}};
    const Shape shape = half;
    REQUIRE_FALSE(shape.isEmpty());
    const Rect bounds = shape.bounds();
    CHECK(bounds.x == Catch::Approx(50.0f).margin(0.01f));
    CHECK(bounds.y == Catch::Approx(0.0f).margin(0.01f));
    CHECK(bounds.width == Catch::Approx(50.0f).margin(0.01f));
    CHECK(bounds.height == Catch::Approx(100.0f).margin(0.01f));
    // 顺时针从 12 点走到 6 点，弧在右半边：右半圆心在内部，左半不在。
    CHECK(shape.contains(Point{75.0f, 50.0f}));
    CHECK_FALSE(shape.contains(Point{25.0f, 50.0f}));
}

TEST_CASE("Stroking a closed circle stays on the ring", "[shape]") {
    // 椭圆路径的终点与起点只差几个浮点尾数。那个多余的点曾让接缝处的内侧偏移线
    // 按斜接求交，甩出一根几十倍长的尖刺——圆环控件的轨道描边因此在右边缘画出一根
    // 竖直细线。描边带必须是正好的 48 见方，并且中间是空的。
    jewel::StrokeStyle style;
    style.width = 4.0f;
    style.cap = jewel::LineCap::Round;
    style.join = jewel::LineJoin::Round;
    const Shape ellipse = EllipseShape{Rect{2.0f, 2.0f, 44.0f, 44.0f}};
    const jewel::Path outline = ellipse.toPath().stroked(style);
    REQUIRE_FALSE(outline.isEmpty());
    const Rect bounds = outline.bounds();
    CHECK(bounds.x == Catch::Approx(0.0f).margin(0.01f));
    CHECK(bounds.y == Catch::Approx(0.0f).margin(0.01f));
    CHECK(bounds.width == Catch::Approx(48.0f).margin(0.01f));
    CHECK(bounds.height == Catch::Approx(48.0f).margin(0.01f));
    CHECK_FALSE(outline.contains(Point{24.0f, 24.0f}));
    CHECK(outline.contains(Point{46.0f, 24.0f}));
}

TEST_CASE("A rounded box agrees with its circle geometry", "[shape]") {
    const Shape rounded =
        BoxShape{.size = Size{40.0f, 40.0f}, .corners = CornerRadii::uniform(10.0f)};
    CHECK(rounded.bounds() == Rect{0.0f, 0.0f, 40.0f, 40.0f});

    // 角点本身被切掉，圆弧圆心在内部。
    CHECK_FALSE(rounded.contains(Point{0.0f, 0.0f}));
    CHECK(rounded.contains(Point{10.0f, 10.0f}));
    CHECK(rounded.distance(Point{10.0f, 10.0f}) == Catch::Approx(-10.0f).margin(0.001f));
    // 边中点恰好落在边界上。
    CHECK(rounded.distance(Point{20.0f, 0.0f}) == Catch::Approx(0.0f).margin(0.001f));
}

TEST_CASE("Edge insets shrink the box asymmetrically", "[shape]") {
    BoxShape card;
    card.size = Size{100.0f, 50.0f};
    card.edgeInsets = Thickness{10.0f, 5.0f, 20.0f, 5.0f};  // 左、上、右、下

    const Shape shape = card;
    REQUIRE_FALSE(shape.isEmpty());
    CHECK(shape.bounds() == Rect{10.0f, 5.0f, 70.0f, 40.0f});

    CHECK(shape.contains(Point{40.0f, 25.0f}));
    CHECK_FALSE(shape.contains(Point{5.0f, 25.0f}));   // 位于内缩范围之内
    CHECK_FALSE(shape.contains(Point{85.0f, 25.0f}));  // 右侧内缩 20
    CHECK(shape.distance(Point{50.0f, 25.0f}) == Catch::Approx(-20.0f).margin(0.001f));
}

TEST_CASE("Insets that swallow the box leave an empty shape", "[shape]") {
    BoxShape box;
    box.size = Size{20.0f, 20.0f};
    box.edgeInsets = Thickness{15.0f, 0.0f, 15.0f, 0.0f};
    CHECK(static_cast<Shape>(box).isEmpty());
}

TEST_CASE("A circle is exact and an ellipse keeps the sign", "[shape]") {
    const Shape circle = makeCircle(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    CHECK(circle.bounds() == Rect{0.0f, 0.0f, 100.0f, 100.0f});
    CHECK(circle.contains(Point{50.0f, 50.0f}));
    CHECK_FALSE(circle.contains(Point{5.0f, 5.0f}));
    CHECK(circle.distance(Point{50.0f, 20.0f}) == Catch::Approx(-20.0f).margin(0.001f));

    const Shape ellipse = makeCircle(Rect{0.0f, 0.0f, 100.0f, 50.0f});
    CHECK(ellipse.contains(Point{50.0f, 25.0f}));
    CHECK(ellipse.contains(Point{90.0f, 25.0f}));
    CHECK_FALSE(ellipse.contains(Point{90.0f, 5.0f}));
    CHECK(ellipse.distance(Point{50.0f, 25.0f}) == Catch::Approx(-25.0f).margin(0.001f));
}

TEST_CASE("Polygons report bounds, inside and nearest edge", "[shape]") {
    const PolygonShape triangle{.points = {Point{0.0f, 0.0f}, Point{40.0f, 0.0f},
                                           Point{0.0f, 40.0f}}};
    const Shape shape = triangle;
    CHECK(shape.bounds() == Rect{0.0f, 0.0f, 40.0f, 40.0f});

    CHECK(shape.contains(Point{5.0f, 5.0f}));
    CHECK_FALSE(shape.contains(Point{30.0f, 30.0f}));
    CHECK(shape.distance(Point{5.0f, 5.0f}) < 0.0f);
    CHECK(shape.distance(Point{30.0f, 30.0f}) > 0.0f);

    const Shape degenerate = PolygonShape{.points = {Point{0.0f, 0.0f}, Point{1.0f, 1.0f}}};
    CHECK(degenerate.isEmpty());
}

TEST_CASE("Boolean contains matches the reference rasterisation", "[shape]") {
    const Shape box = makeBox(Size{60.0f, 60.0f});          // (0,0)-(60,60)
    const Shape circle = makeCircle(Rect{30.0f, 30.0f, 60.0f, 60.0f});  // 圆心 (60,60)

    struct Case {
        BooleanOp op;
        Shape result;
    };
    const Case cases[] = {{BooleanOp::Union, box | circle},
                          {BooleanOp::Intersect, box & circle},
                          {BooleanOp::Subtract, box - circle},
                          {BooleanOp::Exclude, box ^ circle}};

    for (const Case& testCase : cases) {
        int mismatches = 0;
        for (int y = -10; y <= 100; y += 2) {
            for (int x = -10; x <= 100; x += 2) {
                const Point point{static_cast<float>(x), static_cast<float>(y)};
                // 跳过落在边界上的点：在边界处，单侧测试的结果可能在两种实现之间翻转。
                if (std::abs(box.distance(point)) < 0.5f ||
                    std::abs(circle.distance(point)) < 0.5f) {
                    continue;
                }
                const bool expected =
                    referenceContains(testCase.op, box.contains(point), circle.contains(point));
                if (testCase.result.contains(point) != expected) {
                    ++mismatches;
                }
            }
        }
        CHECK(mismatches == 0);
    }
}

TEST_CASE("GroupShape builds the same combination", "[shape]") {
    const Shape box = makeBox(Size{10.0f, 10.0f});
    const Shape circle = makeCircle(Rect{5.0f, 5.0f, 10.0f, 10.0f});

    const Shape group = GroupShape{.a = box, .b = circle, .op = BooleanOp::Subtract};
    const Shape direct = box - circle;
    for (int y = -2; y <= 16; ++y) {
        for (int x = -2; x <= 16; ++x) {
            const Point point{static_cast<float>(x), static_cast<float>(y)};
            CHECK(group.contains(point) == direct.contains(point));
        }
    }
}

TEST_CASE("Boolean bounds cover the result", "[shape]") {
    const Shape box = makeBox(Size{10.0f, 10.0f});                      // (0,0)-(10,10)
    const Shape circle = makeCircle(Rect{20.0f, 0.0f, 10.0f, 10.0f});   // (20,0)-(30,10)

    CHECK((box | circle).bounds() == Rect{0.0f, 0.0f, 30.0f, 10.0f});
    CHECK((box | circle).isEmpty() == false);

    const Shape intersection = box & circle;
    CHECK(intersection.isEmpty() == false);
    CHECK(intersection.bounds() == Rect{});
    CHECK_FALSE(intersection.contains(Point{25.0f, 5.0f}));

    CHECK((box - circle).bounds() == box.bounds());
}

TEST_CASE("Transforms keep the inside test exact", "[shape]") {
    const Shape box = makeBox(Size{100.0f, 40.0f});

    const Shape moved = box.transformed(Transform2D::translation(Point{300.0f, -50.0f}));
    CHECK(moved.bounds() == Rect{300.0f, -50.0f, 100.0f, 40.0f});
    CHECK(moved.contains(Point{350.0f, -30.0f}));
    CHECK_FALSE(moved.contains(Point{50.0f, -30.0f}));

    // 四分之一圈把 100x40 的盒子绕原点映射成 40x100 的盒子。
    const Shape turned = box.transformed(Transform2D::rotation(std::numbers::pi_v<float> / 2.0f));
    CHECK(turned.bounds().width == Catch::Approx(40.0f).margin(0.001f));
    CHECK(turned.bounds().height == Catch::Approx(100.0f).margin(0.001f));
    CHECK(turned.contains(Point{-20.0f, 50.0f}));   // 原先是 (50,20)
    CHECK_FALSE(turned.contains(Point{50.0f, 20.0f}));

    // 镜像保持形状不变，但翻转它的位置。
    const Shape mirrored = box.transformed(Transform2D::reflection(true, false));
    CHECK(mirrored.contains(Point{-50.0f, 20.0f}));
    CHECK_FALSE(mirrored.contains(Point{50.0f, 20.0f}));

    // 非等比缩放独立拉伸两个轴。
    const Shape stretched = box.transformed(Transform2D::scale(2.0f, 0.5f));
    CHECK(stretched.bounds() == Rect{0.0f, 0.0f, 200.0f, 20.0f});
    CHECK(stretched.contains(Point{190.0f, 10.0f}));
    CHECK_FALSE(stretched.contains(Point{190.0f, 30.0f}));
}

TEST_CASE("Transformed distances never overestimate", "[shape]") {
    const Shape box = makeBox(Size{100.0f, 40.0f});
    // 水平拉伸 4 倍：距离按较小的缩放因子计算，因此始终是真实距离的下界。
    const Shape stretched = box.transformed(Transform2D::scale(4.0f, 1.0f));
    const float distance = stretched.distance(Point{200.0f, -10.0f});
    CHECK(distance == Catch::Approx(10.0f).margin(0.001f));
}

TEST_CASE("A degenerate transform makes the shape empty", "[shape]") {
    const Shape box = makeBox(Size{100.0f, 40.0f});
    const Shape collapsed = box.transformed(Transform2D::scale(0.0f, 1.0f));
    CHECK(collapsed.isEmpty());
    CHECK_FALSE(collapsed.contains(Point{0.0f, 0.0f}));
}

TEST_CASE("Identity and smooth corners round trip through Shape", "[shape]") {
    const Shape box = BoxShape{.size = Size{20.0f, 20.0f},
                               .corners = CornerRadii{4.0f, 4.0f, 4.0f, 4.0f},
                               .smoothing = CornerSmoothing{1.0f, 1.0f, 1.0f, 1.0f}};
    CHECK_FALSE(box.isEmpty());
    // 平滑圆角比圆弧更深地探入角部。
    CHECK(box.contains(Point{1.0f, 1.0f}));

    const Shape unchanged = box.transformed(Transform2D::identity());
    CHECK(unchanged.contains(Point{10.0f, 10.0f}));
}
