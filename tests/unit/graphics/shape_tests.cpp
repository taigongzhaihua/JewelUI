#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/shape.hpp>

#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

namespace {

using jewel::BoxShape;
using jewel::BooleanOp;
using jewel::CornerRadii;
using jewel::CornerSmoothing;
using jewel::EdgeInsets;
using jewel::EllipseShape;
using jewel::FillRule;
using jewel::GroupShape;
using jewel::Point;
using jewel::PolygonShape;
using jewel::Rect;
using jewel::Shape;
using jewel::Size;
using jewel::Transform2D;

/// Reference rasterisation: the boolean of two shapes sampled through their own
/// contains(), computed on the CPU without any SDF assumptions. An independent
/// check of every point is done below by sweeping a grid; this is the oracle.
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

TEST_CASE("A rounded box agrees with its circle geometry", "[shape]") {
    const Shape rounded =
        BoxShape{.size = Size{40.0f, 40.0f}, .corners = CornerRadii::uniform(10.0f)};
    CHECK(rounded.bounds() == Rect{0.0f, 0.0f, 40.0f, 40.0f});

    // The corner point itself is cut away, the arc centre is inside.
    CHECK_FALSE(rounded.contains(Point{0.0f, 0.0f}));
    CHECK(rounded.contains(Point{10.0f, 10.0f}));
    CHECK(rounded.distance(Point{10.0f, 10.0f}) == Catch::Approx(-10.0f).margin(0.001f));
    // Midpoint of an edge is exactly on the boundary.
    CHECK(rounded.distance(Point{20.0f, 0.0f}) == Catch::Approx(0.0f).margin(0.001f));
}

TEST_CASE("Edge insets shrink the box asymmetrically", "[shape]") {
    BoxShape card;
    card.size = Size{100.0f, 50.0f};
    card.edgeInsets = EdgeInsets{10.0f, 5.0f, 20.0f, 5.0f};  // left, top, right, bottom

    const Shape shape = card;
    REQUIRE_FALSE(shape.isEmpty());
    CHECK(shape.bounds() == Rect{10.0f, 5.0f, 70.0f, 40.0f});

    CHECK(shape.contains(Point{40.0f, 25.0f}));
    CHECK_FALSE(shape.contains(Point{5.0f, 25.0f}));   // inside the inset
    CHECK_FALSE(shape.contains(Point{85.0f, 25.0f}));  // right side inset by 20
    CHECK(shape.distance(Point{50.0f, 25.0f}) == Catch::Approx(-20.0f).margin(0.001f));
}

TEST_CASE("Insets that swallow the box leave an empty shape", "[shape]") {
    BoxShape box;
    box.size = Size{20.0f, 20.0f};
    box.edgeInsets = EdgeInsets{15.0f, 0.0f, 15.0f, 0.0f};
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
    const Shape circle = makeCircle(Rect{30.0f, 30.0f, 60.0f, 60.0f});  // centre (60,60)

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
                // Skip points that sit on a boundary, where a one sided test can
                // flip between implementations.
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

    // A quarter turn maps the 100x40 box onto a 40x100 box around the origin.
    const Shape turned = box.transformed(Transform2D::rotation(std::numbers::pi_v<float> / 2.0f));
    CHECK(turned.bounds().width == Catch::Approx(40.0f).margin(0.001f));
    CHECK(turned.bounds().height == Catch::Approx(100.0f).margin(0.001f));
    CHECK(turned.contains(Point{-20.0f, 50.0f}));   // was (50,20)
    CHECK_FALSE(turned.contains(Point{50.0f, 20.0f}));

    // Mirroring keeps the shape but flips where it is.
    const Shape mirrored = box.transformed(Transform2D::reflection(true, false));
    CHECK(mirrored.contains(Point{-50.0f, 20.0f}));
    CHECK_FALSE(mirrored.contains(Point{50.0f, 20.0f}));

    // Non-uniform scale stretches both axes independently.
    const Shape stretched = box.transformed(Transform2D::scale(2.0f, 0.5f));
    CHECK(stretched.bounds() == Rect{0.0f, 0.0f, 200.0f, 20.0f});
    CHECK(stretched.contains(Point{190.0f, 10.0f}));
    CHECK_FALSE(stretched.contains(Point{190.0f, 30.0f}));
}

TEST_CASE("Transformed distances never overestimate", "[shape]") {
    const Shape box = makeBox(Size{100.0f, 40.0f});
    // Stretched 4x horizontally: the distance scales by the smaller factor, so it
    // stays a lower bound of the true distance.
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
    // Smooth corners reach further into the corner than a circle would.
    CHECK(box.contains(Point{1.0f, 1.0f}));

    const Shape unchanged = box.transformed(Transform2D::identity());
    CHECK(unchanged.contains(Point{10.0f, 10.0f}));
}
