// 任意形状的填充与描边（设计 02 §3.1.2、§3.9，S5.2/S5.3）：形状 → `toPath()` →
// 距离场烘焙 → 纹理采样 → 覆盖率。
//
// 断言用解析量：填充面积就是路径多边形的鞋带面积，描边面积是周长乘线宽，两者都不
// 依赖烘焙分辨率。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include "support/golden_fixture.hpp"

#include <cmath>
#include <span>

namespace {

using namespace jewel::golden;

using jewel::Color;
using jewel::Path;
using jewel::Point;
using jewel::Rect;
using jewel::SolidBrush;

const Color kWhite = Color::fromHex(0xFFFFFF);
const Color kBlue = Color::fromHex(0x2244CC);

// 路径的鞋带面积，单位 DIP²；外轮廓与孔洞的绕向相反时相互抵消。
double pathArea(const Path& path) {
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

ShapeItem pathItem(const Path& path, Color color) {
    ShapeItem shapeItem = item(static_cast<Shape>(path), SolidBrush{color});
    shapeItem.paint = ShapePaint::Fill;
    return shapeItem;
}

// 某一行上被覆盖的像素数。
int coveredAlongRow(const Image& image, int y, double threshold = 0.5) {
    int count = 0;
    for (int x = 0; x < static_cast<int>(image.width); ++x) {
        if (image.coverage(x, y) > threshold) {
            ++count;
        }
    }
    return count;
}


// 某一列上被覆盖的像素数。
int coveredAlongColumn(const Image& image, int x, double threshold = 0.5) {
    int count = 0;
    for (int y = 0; y < static_cast<int>(image.height); ++y) {
        if (image.coverage(x, y) > threshold) {
            ++count;
        }
    }
    return count;
}

Path triangle() {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{20.0f, 20.0f});
    builder.lineTo(Point{108.0f, 20.0f});
    builder.lineTo(Point{20.0f, 100.0f});
    builder.close();
    return builder.build();
}

} // namespace

TEST_CASE("A filled path covers exactly its area", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    const Path path = triangle();
    SceneSnapshot scene;
    scene.items.push_back(pathItem(path, kWhite));
    const Image image = g.render(scene);
    dump(image, "path_fill");

    // 88x80 的直角三角形，面积是两条直角边乘积的一半。
    CHECK(pathArea(path) == Catch::Approx(88.0 * 80.0 * 0.5));
    CHECK(image.area() == Catch::Approx(88.0 * 80.0 * 0.5).epsilon(0.02));
    // 内部实心、外部空、斜边外侧空：距离场在斜边附近也必须准确。
    CHECK(image.coverage(30, 30) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(100, 90) < 0.02);
    CHECK(image.coverage(10, 10) < 0.02);
    CHECK(image.coverage(90, 24) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(96, 34) < 0.02);
    // 顶边横跨 88 像素、左边纵跨 80 像素。
    CHECK(coveredAlongRow(image, 22) == Catch::Approx(86.0).margin(2.0));
    CHECK(coveredAlongColumn(image, 24) == Catch::Approx(77.0).margin(2.0));
}

TEST_CASE("A path can carry a hole", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 外框套内框：两条子路径绕向相同，用 `EvenOdd` 才挖出中间的洞。
    jewel::detail::PathBuilder builder;
    builder.addRect(Rect{20.0f, 20.0f, 88.0f, 88.0f});
    builder.addRect(Rect{36.0f, 36.0f, 56.0f, 56.0f});
    const Path ring = builder.build(jewel::FillRule::EvenOdd);
    REQUIRE(ring.subpathCount() == 2);
    CHECK_FALSE(ring.contains(Point{64.0f, 64.0f}));
    CHECK(ring.contains(Point{28.0f, 64.0f}));

    SceneSnapshot scene;
    scene.items.push_back(pathItem(ring, kWhite));
    const Image image = g.render(scene);
    dump(image, "path_hole");

    CHECK(image.area() == Catch::Approx(88.0 * 88.0 - 56.0 * 56.0).epsilon(0.02));
    CHECK(image.coverage(28, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(64, 28) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(64, 64) < 0.02);
    CHECK(image.coverage(10, 64) < 0.02);
}

TEST_CASE("A stroked path keeps its width", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{24.0f, 64.0f});
    builder.lineTo(Point{64.0f, 40.0f});
    builder.lineTo(Point{104.0f, 64.0f});
    const Path chevron = builder.build();

    ShapeItem shapeItem = item(static_cast<Shape>(chevron), Brush{});
    shapeItem.paint = ShapePaint::Stroke;
    shapeItem.stroke.width = 8.0f;
    shapeItem.stroke.brush = SolidBrush{kWhite};

    SceneSnapshot scene;
    scene.items.push_back(shapeItem);
    const Image image = g.render(scene);
    dump(image, "path_stroke");

    // 竖直方向量到的是 8 / cos(倾角) 的覆盖带；两段各长 sqrt(40² + 24²)。
    const float slope = 24.0f / 40.0f;
    const double band = 8.0 / std::cos(std::atan(slope));
    CHECK(coveredAlongColumn(image, 44) == Catch::Approx(band).margin(2.0));
    CHECK(image.coverage(44, 52) == Catch::Approx(1.0).margin(0.05));
    CHECK(image.coverage(44, 30) < 0.02);

    // 虚线由 `Path::stroked()` 在 CPU 侧展开，因此路径描边同样能画虚线：6/6 的模式
    // 大致留下一半面积。
    ShapeItem dashed = shapeItem;
    dashed.stroke.dash.pattern = {6.0f, 6.0f};
    SceneSnapshot dashedScene;
    dashedScene.items.push_back(dashed);
    const Image dashedImage = g.render(dashedScene);
    dump(dashedImage, "path_stroke_dash");
    const double ratio = dashedImage.area() / image.area();
    CHECK(ratio > 0.35);
    CHECK(ratio < 0.65);
}

TEST_CASE("A clipped ellipse fills as a disc", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    jewel::EllipseShape circle;
    circle.bounds = Rect{4.0f, 4.0f, 24.0f, 24.0f};
    const Shape scaled =
        static_cast<Shape>(circle).transformed(jewel::Transform2D::scale(4.0f, 4.0f));
    const Shape frame = jewel::rectShape(Rect{0.0f, 0.0f, 128.0f, 128.0f});
    const Shape clipped = scaled & frame;

    SceneSnapshot scene;
    scene.items.push_back(item(clipped, SolidBrush{kWhite}));
    const Image image = g.render(scene);
    jewel::golden::dump(image, "path_clipped_ellipse");

    CHECK(image.area() == Catch::Approx(3.14159265 * 48.0 * 48.0).epsilon(0.04));
    CHECK(image.coverage(64, 64) > 0.95);
    CHECK(image.coverage(4, 4) < 0.05);
}

TEST_CASE("A boolean result renders like its operand geometry", "[golden][sdf]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 矩形减去圆：结果是一块带凹弧的路径，渲染面积应与路径自身的鞋带面积一致。
    jewel::detail::PathBuilder rectBuilder;
    rectBuilder.addRect(Rect{24.0f, 24.0f, 80.0f, 80.0f});
    jewel::detail::PathBuilder circleBuilder;
    circleBuilder.addEllipse(Rect{72.0f, 40.0f, 48.0f, 48.0f});
    const Path rect = rectBuilder.build();
    const Path circle = circleBuilder.build();
    const Path bite = jewel::booleanOp(rect, circle, jewel::BooleanOp::Subtract);
    REQUIRE_FALSE(bite.isEmpty());
    REQUIRE(bite.subpathCount() == 1);

    SceneSnapshot scene;
    scene.items.push_back(pathItem(bite, kBlue));
    const Image image = g.render(scene);
    dump(image, "path_boolean_bite");

    // 颜色：蓝色通道高、红色通道低。
    CHECK(image.channel(32, 32, 2) > 150);
    CHECK(image.channel(32, 32, 0) < 80);
    CHECK(image.channel(96, 64, 2) < 20);

    // 面积用白色版本度量，避免色相影响覆盖率的读数。
    SceneSnapshot whiteScene;
    whiteScene.items.push_back(pathItem(bite, kWhite));
    const Image measured = g.render(whiteScene);
    CHECK(measured.area() == Catch::Approx(pathArea(bite)).epsilon(0.02));
    // 咬掉的部分空出来，其余三个角仍在。
    CHECK(measured.coverage(96, 64) < 0.02);
    CHECK(measured.coverage(110, 64) < 0.02);
    CHECK(measured.coverage(32, 32) == Catch::Approx(1.0).margin(0.03));
    CHECK(measured.coverage(96, 96) == Catch::Approx(1.0).margin(0.03));
}
