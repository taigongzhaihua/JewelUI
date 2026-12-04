// 形状命中分类（设计 02 §5.1，S5.5）：填充区、边界带与留白的区分。
//
// 断言用解析几何：方框与圆环的边界位置已知，因此"内部/边界带/外面"可以手算。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/shape_hit.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/shape.hpp>

namespace {

using jewel::FillRule;
using jewel::HitPart;
using jewel::PathFigure;
using jewel::PathShape;
using jewel::Point;
using jewel::Shape;

Shape square(float size) {
    jewel::BoxShape box;
    box.size = {size, size};
    return static_cast<Shape>(box);
}

// 边长 100 的方框与边长 84 的同心方框相减，得到 8 DIP 宽的环。
Shape ring() {
    PathShape outer;
    outer.figures.push_back(PathFigure{.startPoint = {0.0f, 0.0f},
                                       .segments = {jewel::LineSegment{{100.0f, 0.0f}},
                                                    jewel::LineSegment{{100.0f, 100.0f}},
                                                    jewel::LineSegment{{0.0f, 100.0f}}},
                                       .isClosed = true});
    PathShape inner;
    inner.figures.push_back(PathFigure{.startPoint = {8.0f, 8.0f},
                                       .segments = {jewel::LineSegment{{92.0f, 8.0f}},
                                                    jewel::LineSegment{{92.0f, 92.0f}},
                                                    jewel::LineSegment{{8.0f, 92.0f}}},
                                       .isClosed = true});
    outer.fillRule = FillRule::EvenOdd;
    outer.figures.insert(outer.figures.end(), inner.figures.begin(), inner.figures.end());
    const Shape shape = outer;
    return shape;
}

} // namespace

TEST_CASE("A point inside a shape is a fill hit", "[hit]") {
    const Shape shape = square(100.0f);
    CHECK(jewel::hitTestShape(shape, Point{50.0f, 50.0f}) == HitPart::Fill);
    // 边界带为 0 时，边界外的点不算命中。
    CHECK(jewel::hitTestShape(shape, Point{104.0f, 50.0f}) == HitPart::None);
    CHECK(jewel::hitTestShape(shape, Point{-4.0f, 50.0f}) == HitPart::None);
}

TEST_CASE("Tolerance turns the boundary band into a hit", "[hit]") {
    const Shape shape = square(100.0f);
    // 4 DIP 容差把边界外 4 DIP 内的点算作描边命中，再远一点仍然是留白。
    CHECK(jewel::hitTestShape(shape, Point{103.0f, 50.0f}, 4.0f) == HitPart::Stroke);
    CHECK(jewel::hitTestShape(shape, Point{-3.0f, 50.0f}, 4.0f) == HitPart::Stroke);
    CHECK(jewel::hitTestShape(shape, Point{106.0f, 50.0f}, 4.0f) == HitPart::None);
    // 内部点不会因为容差变成描边。
    CHECK(jewel::hitTestShape(shape, Point{50.0f, 50.0f}, 4.0f) == HitPart::Fill);
    // 负容差按 0 处理。
    CHECK(jewel::hitTestShape(shape, Point{103.0f, 50.0f}, -5.0f) == HitPart::None);
}

TEST_CASE("A hollow ring is hittable on its band only", "[hit]") {
    const Shape shape = ring();
    REQUIRE_FALSE(shape.isEmpty());
    // 环带内部（外框与内框之间）。
    CHECK(jewel::hitTestShape(shape, Point{4.0f, 50.0f}) == HitPart::Fill);
    CHECK(jewel::hitTestShape(shape, Point{50.0f, 4.0f}) == HitPart::Fill);
    // 孔洞：不在填充区；容差够大时靠近内边界的一段才算描边。
    CHECK(jewel::hitTestShape(shape, Point{50.0f, 50.0f}) == HitPart::None);
    CHECK(jewel::hitTestShape(shape, Point{9.0f, 50.0f}, 2.0f) == HitPart::Stroke);
    CHECK(jewel::hitTestShape(shape, Point{50.0f, 50.0f}, 2.0f) == HitPart::None);
    // 外边界之外。
    CHECK(jewel::hitTestShape(shape, Point{102.0f, 50.0f}) == HitPart::None);
    CHECK(jewel::hitTestShape(shape, Point{102.0f, 50.0f}, 4.0f) == HitPart::Stroke);
}

TEST_CASE("An empty shape never hits", "[hit]") {
    CHECK(jewel::hitTestShape(Shape{}, Point{0.0f, 0.0f}, 10.0f) == HitPart::None);
}
