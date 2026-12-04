// 声明式路径几何（设计 02 §3.1，WPF 风格的 `PathShape`）：聚合初始化、与
// `jewel::detail::PathBuilder` 的等价性，以及 SVG/WPF 迷你语言的解析。

#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/path_shape.hpp>

#include <catch_amalgamated.hpp>

#include <cmath>
#include <vector>

using jewel::ArcSegment;
using jewel::BezierSegment;
using jewel::LineSegment;
using jewel::Path;
using jewel::PathFigure;
using jewel::PathShape;
using jewel::Point;
using jewel::PolyLineSegment;
using jewel::QuadraticBezierSegment;
using jewel::Rect;
using jewel::Shape;
using jewel::Size;
using jewel::SweepDirection;

namespace {

Path triangleByBuilder() {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{20.0f, 20.0f});
    builder.lineTo(Point{108.0f, 20.0f});
    builder.lineTo(Point{20.0f, 100.0f});
    builder.close();
    return builder.build();
}

double signedArea(const Path& path) {
    double total = 0.0;
    for (std::size_t contour = 0; contour < path.subpathCount(); ++contour) {
        const std::span<const Point> points = path.subpath(contour);
        for (std::size_t index = 0; index < points.size(); ++index) {
            const Point& a = points[index];
            const Point& b = points[(index + 1) % points.size()];
            total += static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
        }
    }
    return std::abs(total) * 0.5;
}

} // namespace

TEST_CASE("A declarative geometry matches the builder output", "[pathshape]") {
    // 同一串命令，一种写成声明式，一种用构建器累加：产出的路径必须完全相同。
    const PathShape geometry{
        .figures = {PathFigure{.startPoint = {20.0f, 20.0f},
                               .segments = {LineSegment{{108.0f, 20.0f}},
                                            LineSegment{{20.0f, 100.0f}}},
                               .isClosed = true}},
    };
    CHECK(geometry.toPath() == triangleByBuilder());
    CHECK(signedArea(geometry.toPath()) == Catch::Approx(88.0 * 80.0 * 0.5));

    // 直接当形状用：命中与路径自身一致。
    const Shape shape = geometry;
    CHECK(shape.contains(Point{30.0f, 30.0f}));
    CHECK_FALSE(shape.contains(Point{100.0f, 90.0f}));

    // 空几何与没有线段的图形都等于空路径。
    CHECK(PathShape{}.isEmpty());
    CHECK(PathShape{}.toPath().isEmpty());
    CHECK(PathShape{.figures = {PathFigure{.startPoint = {1.0f, 2.0f}}}}.isEmpty());
}

TEST_CASE("Every segment kind maps to its builder command", "[pathshape]") {
    const PathShape curves{
        .figures = {
            PathFigure{
                .startPoint = {0.0f, 0.0f},
                .segments = {QuadraticBezierSegment{{10.0f, 0.0f}, {20.0f, 10.0f}},
                             BezierSegment{{30.0f, 20.0f}, {40.0f, 20.0f}, {50.0f, 10.0f}},
                             PolyLineSegment{{{60.0f, 20.0f}, {70.0f, 30.0f}}},
                             ArcSegment{{90.0f, 50.0f}, Size{20.0f, 20.0f}, 0.0f, false,
                                        SweepDirection::Clockwise}},
            },
        },
    };
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.quadTo(Point{10.0f, 0.0f}, Point{20.0f, 10.0f});
    builder.cubicTo(Point{30.0f, 20.0f}, Point{40.0f, 20.0f}, Point{50.0f, 10.0f});
    builder.lineTo(Point{60.0f, 20.0f});
    builder.lineTo(Point{70.0f, 30.0f});
    builder.arcTo(Size{20.0f, 20.0f}, 0.0f, false, true, Point{90.0f, 50.0f});
    CHECK(curves.toPath() == builder.build());

    // 多段版本：控制点/终点成对、三三分组，末尾落单的项被忽略。
    const PathShape poly{
        .figures = {PathFigure{
            .startPoint = {0.0f, 0.0f},
            .segments = {jewel::PolyQuadraticBezierSegment{{{10.0f, 0.0f}, {20.0f, 10.0f}, {99.0f, 0.0f}}},
                         jewel::PolyBezierSegment{{{30.0f, 20.0f}, {40.0f, 20.0f}, {50.0f, 10.0f}}}},
        }},
    };
    jewel::detail::PathBuilder polyBuilder;
    polyBuilder.moveTo(Point{0.0f, 0.0f});
    polyBuilder.quadTo(Point{10.0f, 0.0f}, Point{20.0f, 10.0f});
    polyBuilder.cubicTo(Point{30.0f, 20.0f}, Point{40.0f, 20.0f}, Point{50.0f, 10.0f});
    CHECK(poly.toPath() == polyBuilder.build());
}

TEST_CASE("The mini-language parses absolute commands", "[pathshape]") {
    const jewel::Result<PathShape> parsed =
        PathShape::parse("M20,20 L108,20 L20,100 Z");
    REQUIRE(parsed.hasValue());
    CHECK(parsed.value().toPath() == triangleByBuilder());
    CHECK(parsed.value().figures.size() == 1);
    CHECK(parsed.value().figures.front().isClosed);

    // 分隔符可以省略、也可以稀疏；科学计数法与正号都接受。
    const jewel::Result<PathShape> loose =
        PathShape::parse("M 0 0L1e2 .5L+100,100z");
    REQUIRE(loose.hasValue());
    const Path path = loose.value().toPath();
    REQUIRE(path.subpathCount() == 1);
    CHECK(path.subpath(0)[1].x == Catch::Approx(100.0f));
    CHECK(path.subpath(0)[1].y == Catch::Approx(0.5f));

    // `M` 之后的坐标对按直线处理（SVG 语义）。
    const jewel::Result<PathShape> implicitLine = PathShape::parse("M0,0 10,0 10,10 Z");
    REQUIRE(implicitLine.hasValue());
    CHECK(implicitLine.value().figures.front().segments.size() == 2);
}

TEST_CASE("The mini-language handles relative commands and reflections", "[pathshape]") {
    // 相对命令：h/v 只推进一个轴。
    const jewel::Result<PathShape> relative = PathShape::parse("m10,10 h50 v50 h-50 z");
    REQUIRE(relative.hasValue());
    const Path square = relative.value().toPath();
    CHECK(square.bounds() == (Rect{10.0f, 10.0f, 50.0f, 50.0f}));
    CHECK(signedArea(square) == Catch::Approx(2500.0));

    // `S` 隐含的控制点是上一段控制点关于当前点的反射，因此光滑曲线对称。
    const jewel::Result<PathShape> smooth = PathShape::parse("M0,0 C10,-10 20,-10 30,0 S50,10 60,0");
    REQUIRE(smooth.hasValue());
    const std::vector<jewel::PathSegment>& segments = smooth.value().figures.front().segments;
    REQUIRE(segments.size() == 2);
    const auto& second = std::get<BezierSegment>(segments[1]);
    CHECK(second.control1 == (Point{40.0f, 10.0f}));

    // `T` 同理，反射的是二次曲线的控制点。
    const jewel::Result<PathShape> smoothQuad = PathShape::parse("M0,0 Q10,-10 20,0 T40,0");
    REQUIRE(smoothQuad.hasValue());
    const auto& quad = std::get<QuadraticBezierSegment>(smoothQuad.value().figures.front().segments[1]);
    CHECK(quad.control == (Point{30.0f, 10.0f}));

    // `A` 的半径、旋转与两个标志；弧的标志可以紧挨着写（`01` = 大弧关、方向开）。
    const jewel::Result<PathShape> arc = PathShape::parse("M0,0 a25,25 -30 01 50,-25");
    REQUIRE(arc.hasValue());
    const auto& segment = std::get<ArcSegment>(arc.value().figures.front().segments.front());
    CHECK(segment.size.width == Catch::Approx(25.0f));
    CHECK(segment.rotationAngle == Catch::Approx(-30.0f));
    CHECK_FALSE(segment.isLargeArc);
    CHECK(segment.sweepDirection == SweepDirection::Clockwise);
    CHECK(segment.point == (Point{50.0f, -25.0f}));

    // 两个标志都为 1 时选大弧、逆时针。
    const jewel::Result<PathShape> large = PathShape::parse("M0,0A25,25 0 10 50,25");
    REQUIRE(large.hasValue());
    const auto& largeArc = std::get<ArcSegment>(large.value().figures.front().segments.front());
    CHECK(largeArc.isLargeArc);
    CHECK(largeArc.sweepDirection == SweepDirection::Counterclockwise);
}

TEST_CASE("Malformed path data reports a parse error", "[pathshape]") {
    CHECK_FALSE(PathShape::parse("M").hasValue());
    CHECK_FALSE(PathShape::parse("M10").hasValue());
    CHECK_FALSE(PathShape::parse("M10,10 X20,20").hasValue());
    CHECK_FALSE(PathShape::parse("L10,10").hasValue());
    CHECK_FALSE(PathShape::parse("M0,0 A10,10 0 2,0 20,20").hasValue());
    const jewel::Result<PathShape> error = PathShape::parse("M10,10 L20");
    REQUIRE_FALSE(error.hasValue());
    CHECK(error.error().code == jewel::ErrorCode::ParseError);

    // 空数据是空几何，不是错误。
    const jewel::Result<PathShape> empty = PathShape::parse("   ");
    REQUIRE(empty.hasValue());
    CHECK(empty.value().isEmpty());
}

TEST_CASE("Parsed geometry fills like any other path", "[pathshape]") {
    const jewel::Result<PathShape> parsed = PathShape::parse("M20,20 H108 V100 H20 Z");
    REQUIRE(parsed.hasValue());
    const Path rect = parsed.value().toPath();
    CHECK(rect.bounds() == (Rect{20.0f, 20.0f, 88.0f, 80.0f}));
    CHECK(signedArea(rect) == Catch::Approx(88.0 * 80.0));

    // 声明式几何产出的路径同样能参与布尔运算，并被包装成可命中的形状。
    CHECK_FALSE(jewel::booleanOp(rect, triangleByBuilder(), jewel::BooleanOp::Intersect)
                    .isEmpty());
    const Shape shape = parsed.value();
    CHECK(shape.contains(Point{30.0f, 30.0f}));
    CHECK_FALSE(shape.contains(Point{10.0f, 30.0f}));
}
