#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <render/api/image_sampling.hpp>
#include <render/api/instance.hpp>
#include <render/api/scene_builder.hpp>
#include <render/path_sdf.hpp>
#include <vector>

namespace {

using jewel::BoxShape;
using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::CornerSmoothing;
using jewel::EllipseShape;
using jewel::GradientStop;
using jewel::LinearGradientBrush;
using jewel::Point;
using jewel::PolygonShape;
using jewel::RadialGradientBrush;
using jewel::Rect;
using jewel::Shape;
using jewel::Size;
using jewel::SolidBrush;
using jewel::SweepGradientBrush;
using jewel::Transform2D;
using jewel::render::BatchKey;
using jewel::render::buildScene;
using jewel::render::BuiltScene;
using jewel::render::DrawKind;
using jewel::render::GlyphItem;
using jewel::render::GlyphQuad;
using jewel::render::kMaxPolygonEdges;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;

Shape box(float width, float height, float radius = 0.0f) {
    return jewel::rectShape(jewel::Rect{0.0f, 0.0f, width, height},
                            jewel::CornerRadii::uniform(radius));
}

SceneSnapshot sceneOf(float width, float height, float dpiScale = 1.0f) {
    SceneSnapshot scene;
    scene.viewport = {width, height};
    scene.dpiScale = dpiScale;
    return scene;
}

ShapeItem solidItem(Shape shape, Color color, Transform2D transform = Transform2D::identity()) {
    ShapeItem item;
    item.shape = std::move(shape);
    item.brush = SolidBrush{color};
    item.transform = transform;
    return item;
}

// 按与片元着色器完全一致的方式求凸半平面值。
float halfPlaneDistance(const jewel::render::InstanceData& instance, Point point) {
    float distance = -std::numeric_limits<float>::max();
    for (std::uint32_t index = 0; index < kMaxPolygonEdges; ++index) {
        const float* edge = instance.edges[index];
        distance = std::max(distance, edge[0] * point.x + edge[1] * point.y - edge[2]);
    }
    return distance;
}

} // namespace

TEST_CASE("Instances carry the shape geometry and paint", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(200.0f, 100.0f);
    BoxShape rounded;
    rounded.size = {80.0f, 40.0f};
    rounded.corners = CornerRadii{4.0f, 8.0f, 12.0f, 16.0f};
    rounded.smoothing = CornerSmoothing{0.25f, 0.5f, 0.75f, 1.0f};

    ShapeItem item = solidItem(static_cast<Shape>(rounded), Color{0.25f, 0.5f, 0.75f, 0.5f});
    item.transform = Transform2D::translation({10.0f, 20.0f});
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    REQUIRE(built.batches.size() == 1);
    CHECK(built.batches.front().key.sdfKind == jewel::render::SdfKind::Box);
    CHECK(built.batches.front().key.materialKind == jewel::render::MaterialKind::Solid);
    CHECK(built.batches.front().firstInstance == 0);
    CHECK(built.batches.front().instanceCount == 1);

    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.localBounds[0] == 0.0f);
    CHECK(instance.localBounds[1] == 0.0f);
    CHECK(instance.localBounds[2] == 80.0f);
    CHECK(instance.localBounds[3] == 40.0f);
    CHECK(instance.radii[0] == 4.0f);
    CHECK(instance.radii[1] == 8.0f);
    CHECK(instance.radii[2] == 12.0f);
    CHECK(instance.radii[3] == 16.0f);
    CHECK(instance.smoothing[0] == 0.25f);
    CHECK(instance.smoothing[3] == 1.0f);
    CHECK(instance.transform[0] == 1.0f);
    CHECK(instance.transform[3] == 1.0f);
    CHECK(instance.translation[0] == 10.0f);
    CHECK(instance.translation[1] == 20.0f);
    CHECK(instance.translation[2] == 1.0f);
    CHECK(instance.stopColors[0][0] == 0.25f);
    CHECK(instance.stopColors[0][3] == 0.5f);
    CHECK(instance.extra[3] == 1.0f);
}

TEST_CASE("Item and brush opacity multiply, and zero culls", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    ShapeItem item = solidItem(box(50.0f, 50.0f), Color{1.0f, 1.0f, 1.0f, 1.0f});
    item.opacity = 0.5f;
    item.brush = item.brush.withOpacity(0.5f);
    scene.items.push_back(item);
    item.opacity = 0.0f;
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    CHECK(built.instances.front().translation[2] == Catch::Approx(0.25f));
    CHECK(built.stats.drawn == 1);
    CHECK(built.stats.dropped == 1);
    CHECK(built.stats.submitted == 2);
}

TEST_CASE("Items the pipeline cannot draw are dropped", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(100.0f, 100.0f);

    ShapeItem none = solidItem(box(10.0f, 10.0f), Color{});
    none.brush = Brush::none();
    scene.items.push_back(none);

    ShapeItem empty;
    empty.brush = SolidBrush{Color{1.0f, 0.0f, 0.0f, 1.0f}};
    scene.items.push_back(empty);

    SweepGradientBrush sweep;
    sweep.stops = {GradientStop{0.0f, Color{1.0f, 0.0f, 0.0f, 1.0f}},
                   GradientStop{1.0f, Color{0.0f, 0.0f, 1.0f, 1.0f}}};
    ShapeItem sweepItem = solidItem(box(10.0f, 10.0f), Color{});
    sweepItem.brush = sweep;
    scene.items.push_back(sweepItem);

    // 位于视口之外。
    scene.items.push_back(solidItem(box(10.0f, 10.0f),
                                    Color{1.0f, 1.0f, 1.0f, 1.0f},
                                    Transform2D::translation({400.0f, 0.0f})));

    const BuiltScene built = buildScene(scene);
    CHECK(built.instances.empty());
    CHECK(built.batches.empty());
    CHECK(built.stats.dropped == 4);
}

TEST_CASE("A boolean result is baked as a path instead of dropped", "[scenebuilder]") {
    jewel::render::clearPathSdfCache();
    SceneSnapshot scene = sceneOf(100.0f, 100.0f);

    // 布尔组合没有闭式距离：渲染回退把它转成路径后烘焙距离场，因此它既能命中也能画。
    jewel::GroupShape group;
    group.a = box(40.0f, 40.0f);
    group.b = box(40.0f, 40.0f).transformed(Transform2D::translation({20.0f, 20.0f}));
    group.op = jewel::BooleanOp::Union;
    const Shape unionShape = group;
    CHECK(unionShape.contains(Point{50.0f, 50.0f}));
    CHECK_FALSE(unionShape.contains(Point{60.0f, 10.0f}));

    scene.items.push_back(solidItem(unionShape, Color{1.0f, 1.0f, 1.0f, 1.0f}));
    const BuiltScene built = buildScene(scene);

    REQUIRE(built.instances.size() == 1);
    CHECK(built.stats.dropped == 0);
    CHECK(built.batches.front().key.sdfKind == jewel::render::SdfKind::Texture);
    CHECK(built.images.size() == 1);
}

TEST_CASE("Painter order is kept and only adjacent equal keys merge", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);
    const Color white{1.0f, 1.0f, 1.0f, 1.0f};

    scene.items.push_back(solidItem(box(10.0f, 10.0f), white));
    scene.items.push_back(
        solidItem(box(10.0f, 10.0f), white, Transform2D::translation({20.0f, 0.0f})));

    LinearGradientBrush gradient;
    gradient.stops = {GradientStop{0.0f, Color{1.0f, 0.0f, 0.0f, 1.0f}},
                      GradientStop{1.0f, Color{0.0f, 0.0f, 1.0f, 1.0f}}};
    ShapeItem gradientItem = solidItem(box(10.0f, 10.0f), white);
    gradientItem.brush = gradient;
    scene.items.push_back(gradientItem);

    scene.items.push_back(
        solidItem(box(10.0f, 10.0f), white, Transform2D::translation({0.0f, 40.0f})));

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 4);
    REQUIRE(built.batches.size() == 3);
    CHECK(built.batches[0].key.materialKind == jewel::render::MaterialKind::Solid);
    CHECK(built.batches[0].firstInstance == 0);
    CHECK(built.batches[0].instanceCount == 2);
    CHECK(built.batches[1].key.materialKind == jewel::render::MaterialKind::Linear);
    CHECK(built.batches[1].firstInstance == 2);
    CHECK(built.batches[2].key.materialKind == jewel::render::MaterialKind::Solid);
    CHECK(built.batches[2].firstInstance == 3);

    // 提交顺序得以保留：索引 3 的实例是最后绘制的。
    CHECK(built.instances[3].translation[1] == 40.0f);
}

TEST_CASE("Clips become scissor rectangles in device pixels", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(100.0f, 100.0f, 2.0f);
    const Color white{1.0f, 1.0f, 1.0f, 1.0f};

    ShapeItem clipped = solidItem(box(50.0f, 50.0f), white);
    clipped.clip = Rect{10.5f, 20.25f, 30.0f, 40.0f};
    scene.items.push_back(clipped);

    // 覆盖整个目标的裁剪区域不得打断批次。
    ShapeItem full = solidItem(box(50.0f, 50.0f), white);
    full.clip = Rect{-10.0f, -10.0f, 400.0f, 400.0f};
    scene.items.push_back(full);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 2);
    REQUIRE(built.batches.size() == 2);

    const BatchKey& key = built.batches[0].key;
    CHECK(key.clipped);
    CHECK(key.left == 21);    // floor(10.5 * 2)
    CHECK(key.top == 40);     // floor(20.25 * 2)
    CHECK(key.right == 81);   // ceil(40.5 * 2)
    CHECK(key.bottom == 121); // ceil(60.25 * 2)
    CHECK_FALSE(built.batches[1].key.clipped);
    CHECK(built.stats.clipped == 1);

    // 完全落在目标之外的裁剪区域会剔除该条目。
    SceneSnapshot outside = sceneOf(100.0f, 100.0f);
    ShapeItem off = solidItem(box(10.0f, 10.0f), white);
    off.clip = Rect{200.0f, 200.0f, 10.0f, 10.0f};
    outside.items.push_back(off);
    const BuiltScene culled = buildScene(outside);
    CHECK(culled.instances.empty());
    CHECK(culled.stats.dropped == 1);
}

TEST_CASE("Shape transforms flatten into the instance matrix", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);
    const Shape rotated = box(40.0f, 20.0f).transformed(Transform2D::rotation(0.5f));
    ShapeItem item = solidItem(rotated, Color{1.0f, 1.0f, 1.0f, 1.0f});
    item.transform = Transform2D::translation({50.0f, 60.0f});
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);

    // `item.transform` 在形状自身的变换之后施加。
    const Transform2D expected =
        Transform2D::rotation(0.5f).then(Transform2D::translation({50.0f, 60.0f}));
    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.transform[0] == Catch::Approx(expected.m11));
    CHECK(instance.transform[1] == Catch::Approx(expected.m12));
    CHECK(instance.transform[2] == Catch::Approx(expected.m21));
    CHECK(instance.transform[3] == Catch::Approx(expected.m22));
    CHECK(instance.translation[0] == Catch::Approx(expected.dx));
    CHECK(instance.translation[1] == Catch::Approx(expected.dy));
}

TEST_CASE("Polygon half planes match the analytic shape", "[scenebuilder]") {
    const std::vector<Point> points{{0.0f, 0.0f}, {60.0f, 10.0f}, {40.0f, 50.0f}, {5.0f, 30.0f}};
    for (const bool reverse : {false, true}) {
        PolygonShape polygon;
        polygon.points = points;
        if (reverse) {
            std::reverse(polygon.points.begin(), polygon.points.end());
        }
        const Shape shape = static_cast<Shape>(polygon);

        SceneSnapshot scene = sceneOf(100.0f, 100.0f);
        scene.items.push_back(solidItem(shape, Color{1.0f, 1.0f, 1.0f, 1.0f}));

        const BuiltScene built = buildScene(scene);
        REQUIRE(built.instances.size() == 1);
        CHECK(built.batches.front().key.sdfKind == jewel::render::SdfKind::ConvexPolygon);

        const jewel::render::InstanceData& instance = built.instances.front();
        for (float y = -5.0f; y <= 60.0f; y += 5.0f) {
            for (float x = -5.0f; x <= 70.0f; x += 5.0f) {
                const Point point{x, y};
                const float fromEdges = halfPlaneDistance(instance, point);
                // 跳过边界带：在该区域里解析距离只有符号是准确的。
                if (std::abs(shape.distance(point)) < 1.0f) {
                    continue;
                }
                CHECK((fromEdges < 0.0f) == shape.contains(point));
            }
        }
    }
}

TEST_CASE("Concave and oversized polygons take the unsupported path", "[scenebuilder]") {
    PolygonShape concave;
    concave.points = {{0.0f, 0.0f}, {40.0f, 0.0f}, {20.0f, 20.0f}, {40.0f, 40.0f}, {0.0f, 40.0f}};
    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    scene.items.push_back(solidItem(static_cast<Shape>(concave), Color{1.0f, 1.0f, 1.0f, 1.0f}));

    PolygonShape many;
    for (int index = 0; index < 12; ++index) {
        const float angle = static_cast<float>(index) * 6.2831853f / 12.0f;
        many.points.push_back({50.0f + 20.0f * std::cos(angle), 50.0f + 20.0f * std::sin(angle)});
    }
    scene.items.push_back(solidItem(static_cast<Shape>(many), Color{1.0f, 1.0f, 1.0f, 1.0f}));

    const BuiltScene built = buildScene(scene);
    CHECK(built.instances.empty());
    CHECK(built.stats.dropped == 2);
}

TEST_CASE("Long gradients are resampled to four stops", "[scenebuilder]") {
    LinearGradientBrush linear;
    for (int index = 0; index < 6; ++index) {
        const float offset = static_cast<float>(index) / 5.0f;
        linear.stops.push_back(GradientStop{offset, Color{offset, 0.0f, 0.0f, 1.0f}});
    }
    linear.start = {0.0f, 0.0f};
    linear.end = {1.0f, 0.0f};

    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    ShapeItem item = solidItem(box(100.0f, 100.0f), Color{});
    item.brush = linear;
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.extra[3] == 4.0f);
    CHECK(instance.stopOffsets[0] == 0.0f);
    CHECK(instance.stopOffsets[1] == Catch::Approx(1.0f / 3.0f));
    CHECK(instance.stopOffsets[2] == Catch::Approx(2.0f / 3.0f));
    CHECK(instance.stopOffsets[3] == 1.0f);
    // 对线性斜坡重采样仍然是线性斜坡。
    CHECK(instance.stopColors[1][0] == Catch::Approx(1.0f / 3.0f));
    CHECK(instance.stopColors[2][0] == Catch::Approx(2.0f / 3.0f));
    CHECK(instance.axis[2] == 1.0f);
    CHECK(instance.extra[2] == static_cast<float>(jewel::GradientSpread::Clamp));
}

TEST_CASE("Radial gradients keep the focal point", "[scenebuilder]") {
    RadialGradientBrush radial;
    radial.center = {0.4f, 0.6f};
    radial.radius = {0.3f, 0.2f};
    radial.origin = {0.5f, 0.5f};
    radial.stops = {GradientStop{0.0f, Color{1.0f, 1.0f, 1.0f, 1.0f}},
                    GradientStop{1.0f, Color{0.0f, 0.0f, 0.0f, 1.0f}}};

    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    ShapeItem item =
        solidItem(static_cast<Shape>(EllipseShape{Rect{0.0f, 0.0f, 80.0f, 80.0f}}), Color{});
    item.brush = radial;
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    CHECK(built.batches.front().key.sdfKind == jewel::render::SdfKind::Ellipse);
    CHECK(built.batches.front().key.materialKind == jewel::render::MaterialKind::Radial);
    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.axis[0] == 0.4f);
    CHECK(instance.axis[1] == 0.6f);
    CHECK(instance.axis[2] == 0.3f);
    CHECK(instance.axis[3] == 0.2f);
    CHECK(instance.extra[0] == 0.5f);
    CHECK(instance.extra[1] == 0.5f);
    CHECK(instance.extra[3] == 2.0f);
}

TEST_CASE("A transformed gradient degrades to its first stop", "[scenebuilder]") {
    LinearGradientBrush linear;
    linear.stops = {GradientStop{0.0f, Color{0.25f, 0.5f, 0.75f, 1.0f}},
                    GradientStop{1.0f, Color{0.0f, 0.0f, 0.0f, 1.0f}}};
    linear.transform = Transform2D::translation({0.5f, 0.0f});

    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    ShapeItem item = solidItem(box(50.0f, 50.0f), Color{});
    item.brush = linear;
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    CHECK(built.batches.front().key.materialKind == jewel::render::MaterialKind::Solid);
    CHECK(built.instances.front().stopColors[0][0] == 0.25f);
    CHECK(built.instances.front().stopColors[0][1] == 0.5f);
    CHECK(built.instances.front().stopColors[0][2] == 0.75f);
}

TEST_CASE("Pixel helpers round outwards", "[scenebuilder]") {
    CHECK(jewel::render::pixelFloor(10.5f, 2.0f) == 21);
    CHECK(jewel::render::pixelCeil(10.5f, 2.0f) == 21);
    CHECK(jewel::render::pixelFloor(10.2f, 1.0f) == 10);
    CHECK(jewel::render::pixelCeil(10.2f, 1.0f) == 11);
    CHECK(jewel::render::pixelCeil(-1.2f, 1.0f) == -1);
}

TEST_CASE("A stroke item carries its own width, paint and key", "[scenebuilder][stroke]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);

    ShapeItem strokeItem;
    strokeItem.shape = box(80.0f, 40.0f, 10.0f);
    // 描边会忽略 `brush`，画笔取自样式的画刷。
    strokeItem.brush = Brush::none();
    strokeItem.paint = jewel::render::ShapePaint::Stroke;
    strokeItem.stroke.width = 6.0f;
    strokeItem.stroke.brush = SolidBrush{Color{0.25f, 0.5f, 0.75f, 1.0f}};
    strokeItem.transform = Transform2D::translation({20.0f, 30.0f});
    scene.items.push_back(strokeItem);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    CHECK(built.batches.front().key.paint == jewel::render::ShapePaint::Stroke);
    CHECK(built.batches.front().key.materialKind == jewel::render::MaterialKind::Solid);

    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.stroke[0] == 6.0f);
    CHECK(instance.stroke[1] == 0.0f); // 实线
    CHECK(instance.stroke[3] == 0.0f); // 随形状缩放
    CHECK(instance.stopColors[0][0] == 0.25f);
    // 轮廓长度可用于拟合虚线：两段 60 DIP、两段 20 DIP，外加四段半径 10 的
    // 四分之一圆弧。
    CHECK(instance.metrics[0] ==
          Catch::Approx(2.0f * 60.0f + 2.0f * 20.0f + 2.0f * 3.14159265f * 10.0f));
}

TEST_CASE("Dashes are packed into the instance, long ones fall back to solid",
          "[scenebuilder][stroke]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);

    ShapeItem dashed;
    dashed.shape = box(100.0f, 100.0f);
    dashed.paint = jewel::render::ShapePaint::Stroke;
    dashed.stroke.width = 4.0f;
    dashed.stroke.brush = SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};
    dashed.stroke.dash.pattern = {6.0f, 4.0f};
    dashed.stroke.dash.offset = 3.0f;
    scene.items.push_back(dashed);

    // 奇数段长会复制一份，因此不再放得下：这种情形按实线渲染。
    ShapeItem odd = dashed;
    odd.stroke.dash.pattern = {6.0f, 4.0f, 2.0f};
    scene.items.push_back(odd);

    // 四段刚好吃得下。
    ShapeItem four = dashed;
    four.stroke.dash.pattern = {8.0f, 2.0f, 2.0f, 2.0f};
    scene.items.push_back(four);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 3);

    const jewel::render::InstanceData& two = built.instances[0];
    CHECK(two.stroke[1] == 2.0f);
    CHECK(two.dashPattern[0] == 6.0f);
    CHECK(two.dashPattern[1] == 4.0f);
    CHECK(two.stroke[2] == 3.0f);

    CHECK(built.instances[1].stroke[1] == 0.0f);
    CHECK(built.instances[2].stroke[1] == 4.0f);
    CHECK(built.instances[2].dashPattern[3] == 2.0f);
}

TEST_CASE("adjustToPerimeter fits the dash to the outline", "[scenebuilder][stroke]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);

    ShapeItem dashed;
    // 无圆角的 100x100 盒子周长为 400。
    dashed.shape = box(100.0f, 100.0f);
    dashed.paint = jewel::render::ShapePaint::Stroke;
    dashed.stroke.width = 4.0f;
    dashed.stroke.brush = SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};
    dashed.stroke.dash.pattern = {7.0f, 3.0f};
    dashed.stroke.dash.adjustToPerimeter = true;
    scene.items.push_back(dashed);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    const jewel::render::InstanceData& instance = built.instances.front();
    // 400 / 10 本身就是整数个周期，因此不做缩放。
    CHECK(instance.dashPattern[0] == Catch::Approx(7.0f));
    CHECK(instance.dashPattern[1] == Catch::Approx(3.0f));

    // 边长 96 的盒子周长为 384，即 38.4 个周期 10：图案按 384 / 380 放大，
    // 接缝因此闭合。
    SceneSnapshot uneven = sceneOf(200.0f, 200.0f);
    ShapeItem adjusted = dashed;
    adjusted.shape = box(96.0f, 96.0f);
    uneven.items.push_back(adjusted);
    const BuiltScene even = buildScene(uneven);
    REQUIRE(even.instances.size() == 1);
    const float scale = 384.0f / 380.0f;
    CHECK(even.instances.front().metrics[0] == Catch::Approx(384.0f));
    CHECK(even.instances.front().dashPattern[0] == Catch::Approx(7.0f * scale));
    CHECK(even.instances.front().dashPattern[1] == Catch::Approx(3.0f * scale));
}

TEST_CASE("A border carries four widths, colours and scaling flags", "[scenebuilder][stroke]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);

    ShapeItem bordered;
    bordered.shape = box(100.0f, 60.0f, 8.0f);
    bordered.brush = Brush::none();
    bordered.paint = jewel::render::ShapePaint::Border;
    bordered.border.top.width = 4.0f;
    bordered.border.top.brush = SolidBrush{Color{1.0f, 0.0f, 0.0f, 1.0f}};
    bordered.border.right.width = 8.0f;
    bordered.border.right.brush = SolidBrush{Color{0.0f, 1.0f, 0.0f, 1.0f}};
    bordered.border.right.scaling = jewel::StrokeScaling::NonScaling;
    bordered.border.bottom.width = 2.0f;
    bordered.border.bottom.brush = SolidBrush{Color{0.0f, 0.0f, 1.0f, 1.0f}};
    bordered.border.left.width = 6.0f;
    bordered.border.left.brush = SolidBrush{Color{1.0f, 1.0f, 0.0f, 1.0f}};
    bordered.border.opacity = 0.5f;
    scene.items.push_back(bordered);

    // 边框只对盒形轮廓存在。
    ShapeItem onCircle;
    onCircle.shape = static_cast<Shape>(jewel::EllipseShape{});
    onCircle.paint = jewel::render::ShapePaint::Border;
    onCircle.border.top.width = 2.0f;
    onCircle.border.top.brush = SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};
    scene.items.push_back(onCircle);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    CHECK(built.stats.dropped == 1);
    CHECK(built.batches.front().key.paint == jewel::render::ShapePaint::Border);
    CHECK(built.batches.front().key.materialKind == jewel::render::MaterialKind::Solid);

    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.borderWidths[0] == 4.0f);
    CHECK(instance.borderWidths[1] == 8.0f);
    CHECK(instance.borderWidths[2] == 2.0f);
    CHECK(instance.borderWidths[3] == 6.0f);
    CHECK(instance.borderColors[0][0] == 1.0f);
    CHECK(instance.borderColors[1][1] == 1.0f);
    CHECK(instance.borderColors[2][2] == 1.0f);
    CHECK(instance.borderColors[3][0] == 1.0f);
    // 只有右边不随形状缩放：标志位为 bit 2。
    CHECK(static_cast<std::uint32_t>(instance.stroke[3]) == (1u << 2));
    CHECK(instance.translation[2] == Catch::Approx(0.5f));
}

TEST_CASE("A stroke widens the culling bounds", "[scenebuilder][stroke]") {
    // 轮廓完全位于视口左侧，但较宽的描边会探入视口。
    const Shape offset =
        box(20.0f, 20.0f, 0.0f).transformed(Transform2D::translation({-30.0f, 40.0f}));

    SceneSnapshot fillScene = sceneOf(100.0f, 100.0f);
    fillScene.items.push_back(solidItem(offset, Color{1.0f, 1.0f, 1.0f, 1.0f}));
    CHECK(buildScene(fillScene).instances.empty());

    SceneSnapshot strokeScene = sceneOf(100.0f, 100.0f);
    ShapeItem strokeItem;
    strokeItem.shape = offset;
    strokeItem.paint = jewel::render::ShapePaint::Stroke;
    strokeItem.stroke.width = 30.0f;
    strokeItem.stroke.brush = SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};
    strokeScene.items.push_back(strokeItem);
    CHECK(buildScene(strokeScene).instances.size() == 1);
}

TEST_CASE("Polygon edges carry a tangent origin and cumulative lengths",
          "[scenebuilder][stroke][polygon]") {
    const std::vector<Point> points{{10.0f, 10.0f}, {90.0f, 10.0f}, {90.0f, 50.0f}, {10.0f, 50.0f}};

    for (const bool reverse : {false, true}) {
        PolygonShape polygon;
        polygon.points = points;
        if (reverse) {
            std::reverse(polygon.points.begin(), polygon.points.end());
        }

        SceneSnapshot scene = sceneOf(128.0f, 128.0f);
        ShapeItem strokeItem;
        strokeItem.shape = static_cast<Shape>(polygon);
        strokeItem.paint = jewel::render::ShapePaint::Stroke;
        strokeItem.stroke.width = 4.0f;
        strokeItem.stroke.brush = SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};
        strokeItem.stroke.dash.pattern = {8.0f, 4.0f};
        scene.items.push_back(strokeItem);

        const BuiltScene built = buildScene(scene);
        REQUIRE(built.instances.size() == 1);
        const jewel::render::InstanceData& instance = built.instances.front();

        // 无论环绕方向如何，80 + 40 + 80 + 40 = 240。
        CHECK(instance.metrics[0] == Catch::Approx(240.0f));
        CHECK(instance.edgeStarts[0] == 0.0f);
        CHECK(instance.edgeStarts[1] == Catch::Approx(80.0f));
        CHECK(instance.edgeStarts[2] == Catch::Approx(120.0f));
        CHECK(instance.edgeStarts[3] == Catch::Approx(200.0f));

        // 重排环绕方向后，第一条边沿上边从左到右，因此其外法线指向上方。
        CHECK(instance.edges[0][0] == 0.0f);
        CHECK(instance.edges[0][1] == -1.0f);
        CHECK(instance.edges[0][2] == -10.0f);
        // 上边向内 30 DIP 处的点，投影到边起点为 30。
        CHECK(instance.edges[0][3] == Catch::Approx(10.0f));
        CHECK(instance.stroke[1] == 2.0f);
    }
}

TEST_CASE("Glyphs batch by format and clip only", "[scenebuilder][glyph]") {
    SceneSnapshot scene;
    scene.viewport = Size{512.0f, 256.0f};

    jewel::render::GlyphItem item;
    item.format = jewel::GlyphFormat::Alpha8;
    for (int index = 0; index < 4; ++index) {
        jewel::render::GlyphQuad quad;
        quad.bounds = Rect{0.0f, 0.0f, 8.0f, 12.0f};
        quad.uv = Rect{0.0f, 0.0f, 0.01f, 0.01f};
        quad.transform = Transform2D::translation(Point{4.0f + 10.0f * index, 20.0f});
        // 交替的页不得拆分批：页是数组层。
        quad.layer = static_cast<std::uint32_t>(index % 2);
        item.glyphs.push_back(quad);
    }
    scene.glyphs.push_back(item);

    const BuiltScene built = buildScene(scene);
    CHECK(built.glyphInstances.size() == 4);
    REQUIRE(built.batches.size() == 1);
    CHECK(built.batches[0].key.kind == jewel::render::DrawKind::Glyph);
    CHECK(built.batches[0].instanceCount == 4);
    CHECK(built.stats.glyphs == 4);

    // 字形实例与四边形一一对应：本地盒子、uv、变换与层。
    const jewel::render::GlyphInstance& glyph = built.glyphInstances.at(1);
    CHECK(glyph.rect[2] == Catch::Approx(8.0f));
    CHECK(glyph.rect[3] == Catch::Approx(12.0f));
    CHECK(glyph.uv[2] == Catch::Approx(0.01f));
    CHECK(glyph.translation[0] == Catch::Approx(14.0f));
    CHECK(glyph.translation[1] == Catch::Approx(20.0f));
    CHECK(glyph.layer == 1);
    CHECK(glyph.flags == static_cast<std::uint32_t>(jewel::GlyphFormat::Alpha8));
}

TEST_CASE("Ten thousand glyphs stay within two draws", "[scenebuilder][glyph]") {
    SceneSnapshot scene;
    scene.viewport = Size{1024.0f, 1024.0f};

    // 一半覆盖率格式、一半距离格式的字形：只有格式差异才允许拆分批，
    // 因此这是重文本帧的最坏情形。
    for (const jewel::GlyphFormat format :
         {jewel::GlyphFormat::Alpha8, jewel::GlyphFormat::Distance}) {
        jewel::render::GlyphItem item;
        item.format = format;
        item.glyphs.reserve(5000);
        for (int index = 0; index < 5000; ++index) {
            jewel::render::GlyphQuad quad;
            quad.bounds = Rect{0.0f, 0.0f, 10.0f, 14.0f};
            quad.uv = Rect{0.0f, 0.0f, 0.01f, 0.01f};
            quad.transform = Transform2D::translation(
                Point{20.0f + 12.0f * (index % 80), 20.0f + 16.0f * (index / 80)});
            quad.layer = static_cast<std::uint32_t>(index % 4);
            item.glyphs.push_back(quad);
        }
        scene.glyphs.push_back(std::move(item));
    }

    const BuiltScene built = buildScene(scene);
    CHECK(built.glyphInstances.size() == 10000);
    CHECK(built.batches.size() <= 2);
    CHECK(built.stats.glyphs == 10000);

    std::uint32_t total = 0;
    for (const jewel::render::DrawBatch& batch : built.batches) {
        CHECK(batch.key.kind == jewel::render::DrawKind::Glyph);
        total += batch.instanceCount;
    }
    CHECK(total == 10000);
}

TEST_CASE("An image brush becomes an image material", "[scenebuilder]") {
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255, 0, 255, 0, 255};
    jewel::ImageBrush brush;
    brush.image = jewel::Bitmap::fromPixels(Size{2.0f, 1.0f}, pixels);
    brush.tint = jewel::SolidBrush{Color{1.0f, 1.0f, 1.0f, 0.5f}};
    REQUIRE_FALSE(brush.image.isEmpty());

    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    ShapeItem item;
    item.shape = jewel::rectShape(Rect{0.0f, 0.0f, 40.0f, 20.0f});
    item.brush = brush;
    scene.items.push_back(item);

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.instances.size() == 1);
    REQUIRE(built.batches.size() == 1);
    CHECK(built.batches.front().key.materialKind == jewel::render::MaterialKind::Image);
    CHECK(built.batches.front().key.imageSlot == 0);
    REQUIRE(built.images.size() == 1);
    CHECK(built.images.front() == brush.image);

    const jewel::render::InstanceData& instance = built.instances.front();
    // `Stretch::Fill` 不改变映射，源矩形默认覆盖整幅图。
    CHECK(instance.imageRect[0] == 0.0f);
    CHECK(instance.imageRect[2] == 1.0f);
    CHECK(instance.imageScale[0] == Catch::Approx(1.0f));
    CHECK(instance.imageScale[1] == Catch::Approx(1.0f));
    CHECK(instance.imageScale[2] == 0.0f);
    CHECK(instance.imageScale[3] == 0.0f);
    CHECK(instance.imageBreak[0] == 0.0f);
    CHECK(instance.imageBreak[1] == 1.0f);
    CHECK(instance.imageSource[1] == 1.0f);
    CHECK(instance.imageTransform[0] == 1.0f);
    CHECK(instance.imageTransform[3] == 1.0f);
    CHECK(instance.imageOffset[2] == 2.0f);
    CHECK(instance.imageOffset[3] == 1.0f);
    // 色调折进图像材质读取的单色槽。
    CHECK(instance.stopColors[0][3] == Catch::Approx(0.5f));
}

TEST_CASE("Repeated bitmaps share one texture slot", "[scenebuilder]") {
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255};
    jewel::ImageBrush first;
    first.image = jewel::Bitmap::fromPixels(Size{1.0f, 1.0f}, pixels);
    jewel::ImageBrush second;
    second.image = first.image;

    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    for (int index = 0; index < 2; ++index) {
        ShapeItem item;
        item.shape = jewel::rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f});
        item.brush = index == 0 ? first : second;
        scene.items.push_back(item);
    }

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.images.size() == 1);
    // 槽位相同，相邻条目因此仍然合批。
    CHECK(built.batches.size() == 1);
    CHECK(built.batches.front().instanceCount == 2);
}

TEST_CASE("Distinct bitmaps break the batch", "[scenebuilder]") {
    const std::vector<std::uint8_t> red{255, 0, 0, 255};
    const std::vector<std::uint8_t> green{0, 255, 0, 255};
    jewel::ImageBrush first;
    first.image = jewel::Bitmap::fromPixels(Size{1.0f, 1.0f}, red);
    jewel::ImageBrush second;
    second.image = jewel::Bitmap::fromPixels(Size{1.0f, 1.0f}, green);

    SceneSnapshot scene = sceneOf(100.0f, 100.0f);
    for (const jewel::ImageBrush* brush : {&first, &second}) {
        ShapeItem item;
        item.shape = jewel::rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f});
        item.brush = *brush;
        scene.items.push_back(item);
    }

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.images.size() == 2);
    REQUIRE(built.batches.size() == 2);
    CHECK(built.batches[0].key.imageSlot == 0);
    CHECK(built.batches[1].key.imageSlot == 1);
}

TEST_CASE("Uniform stretch letterboxes the image inside the destination", "[scenebuilder]") {
    const std::vector<std::uint8_t> pixels(4 * 4 * 4, 255);
    jewel::ImageBrush brush;
    brush.image = jewel::Bitmap::fromPixels(Size{4.0f, 4.0f}, pixels);
    brush.stretch = jewel::Stretch::Uniform;

    // 目标比图像宽：纵向填满、左右留白，因此 x 轴的采样缩放大于 1。
    jewel::Rect destination{0.0f, 0.0f, 16.0f, 8.0f};
    const std::optional<jewel::render::ImageSampling> sampling =
        jewel::render::describeImageSampling(brush, destination);
    REQUIRE(sampling.has_value());
    CHECK(sampling->scale[0] == Catch::Approx(2.0f));
    CHECK(sampling->scale[1] == Catch::Approx(1.0f));
    CHECK((static_cast<std::uint32_t>(sampling->scale[3]) & jewel::render::kImageFlagClipToSource) !=
          0u);
}

TEST_CASE("Auto stretch keeps small images natural and fits large ones", "[scenebuilder]") {
    const std::vector<std::uint8_t> smallPixels(4 * 2 * 4, 255);
    jewel::ImageBrush small;
    small.image = jewel::Bitmap::fromPixels(Size{4.0f, 2.0f}, smallPixels);
    small.stretch = jewel::Stretch::Auto;

    // 4×2 放进 16×16：保留原尺寸并居中，不放大。
    const std::optional<jewel::render::ImageSampling> natural =
        jewel::render::describeImageSampling(small, jewel::Rect{0.0f, 0.0f, 16.0f, 16.0f});
    REQUIRE(natural.has_value());
    CHECK(natural->scale[0] == Catch::Approx(4.0f));
    CHECK(natural->scale[1] == Catch::Approx(8.0f));
    CHECK((static_cast<std::uint32_t>(natural->scale[3]) & jewel::render::kImageFlagClipToSource) !=
          0u);

    const std::vector<std::uint8_t> largePixels(32 * 16 * 4, 255);
    jewel::ImageBrush large;
    large.image = jewel::Bitmap::fromPixels(Size{32.0f, 16.0f}, largePixels);
    large.stretch = jewel::Stretch::Auto;

    // 32×16 放进 16×16：超过边界，按 Uniform 缩成 16×8，上下居中留白。
    const std::optional<jewel::render::ImageSampling> fitted =
        jewel::render::describeImageSampling(large, jewel::Rect{0.0f, 0.0f, 16.0f, 16.0f});
    REQUIRE(fitted.has_value());
    CHECK(fitted->scale[0] == Catch::Approx(1.0f));
    CHECK(fitted->scale[1] == Catch::Approx(2.0f));
    CHECK((static_cast<std::uint32_t>(fitted->scale[3]) & jewel::render::kImageFlagClipToSource) !=
          0u);
}

TEST_CASE("Tiling repeats the image at its natural size", "[scenebuilder]") {
    const std::vector<std::uint8_t> pixels(4 * 4 * 4, 255);
    jewel::ImageBrush brush;
    brush.image = jewel::Bitmap::fromPixels(Size{4.0f, 4.0f}, pixels);
    brush.stretch = jewel::Stretch::None;
    brush.tile = jewel::TileMode::Tile;

    jewel::Rect destination{0.0f, 0.0f, 12.0f, 12.0f};
    const std::optional<jewel::render::ImageSampling> sampling =
        jewel::render::describeImageSampling(brush, destination);
    REQUIRE(sampling.has_value());
    // 12 DIP 的目标装 4 DIP 的图：一个方向重复三次，采样坐标因此被拉宽三倍。
    CHECK(sampling->scale[0] == Catch::Approx(3.0f));
    CHECK(sampling->scale[1] == Catch::Approx(3.0f));
    CHECK(sampling->scale[2] == Catch::Approx(static_cast<float>(jewel::TileMode::Tile)));
    // 平铺时图像外的区域由重复填充，不需要丢弃片元。
    CHECK((static_cast<std::uint32_t>(sampling->scale[3]) &
           jewel::render::kImageFlagClipToSource) == 0u);
}

TEST_CASE("A nine-slice keeps the corners and stretches the middle", "[scenebuilder]") {
    const std::vector<std::uint8_t> pixels(8 * 8 * 4, 255);
    jewel::ImageBrush brush;
    brush.image = jewel::Bitmap::fromPixels(Size{8.0f, 8.0f}, pixels);
    brush.nineSlice.insets = jewel::Thickness{2.0f, 2.0f, 2.0f, 2.0f};

    jewel::Rect destination{0.0f, 0.0f, 40.0f, 40.0f};
    const std::optional<jewel::render::ImageSampling> sampling =
        jewel::render::describeImageSampling(brush, destination);
    REQUIRE(sampling.has_value());
    // 目标断点：2 / 40 = 0.05，源断点：2 / 8 = 0.25。
    CHECK(sampling->breaks[0] == Catch::Approx(0.05f));
    CHECK(sampling->breaks[1] == Catch::Approx(0.95f));
    CHECK(sampling->source[0] == Catch::Approx(0.25f));
    CHECK(sampling->source[1] == Catch::Approx(0.75f));
    CHECK(sampling->source[2] == Catch::Approx(0.25f));
    CHECK(sampling->source[3] == Catch::Approx(0.75f));
}

TEST_CASE("A source rectangle narrows the sampled region", "[scenebuilder]") {
    const std::vector<std::uint8_t> pixels(4 * 4 * 4, 255);
    jewel::ImageBrush brush;
    brush.image = jewel::Bitmap::fromPixels(Size{4.0f, 4.0f}, pixels);
    brush.sourceRect = Rect{0.25f, 0.25f, 0.5f, 0.5f};

    const std::optional<jewel::render::ImageSampling> sampling =
        jewel::render::describeImageSampling(brush, jewel::Rect{0.0f, 0.0f, 10.0f, 10.0f});
    REQUIRE(sampling.has_value());
    CHECK(sampling->rect[0] == Catch::Approx(0.25f));
    CHECK(sampling->rect[1] == Catch::Approx(0.25f));
    CHECK(sampling->rect[2] == Catch::Approx(0.75f));
    CHECK(sampling->rect[3] == Catch::Approx(0.75f));
}

TEST_CASE("Path SDF distances are encoded linearly for bilinear filtering", "[scenebuilder]") {
    const auto encode = [](float distance) {
        return jewel::render::encodeDistance(distance, 2.0f);
    };
    CHECK(encode(0.0f) == Catch::Approx(0.5f));
    CHECK(encode(1.0f) == Catch::Approx(0.75f));
    CHECK(encode(-1.0f) == Catch::Approx(0.25f));
    CHECK(encode(4.0f) == Catch::Approx(1.0f));
    // 边界两侧的编码值直接线性插值时，中点必须还原成 0 距离；平方根编码做不到。
    const float midpoint = (encode(-0.5f) + encode(0.5f)) * 0.5f;
    CHECK((midpoint * 2.0f - 1.0f) * 2.0f == Catch::Approx(0.0f).margin(1e-6f));
}

TEST_CASE("Path SDF cover spans the full texel grid", "[scenebuilder]") {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{10.3f, 10.7f});
    builder.lineTo(Point{20.9f, 10.1f});
    builder.lineTo(Point{12.4f, 18.3f});
    builder.close();
    const jewel::Path path = builder.build();

    const float texel = 0.3f;
    const std::shared_ptr<const jewel::render::PathSdf> sdf =
        jewel::render::bakePathSdf(path, texel, 2.0f);
    REQUIRE(sdf != nullptr);
    const Size pixels = sdf->bitmap.pixelSize();
    // 纹素数量向上取整后，实际覆盖范围必须等于完整纹素网格的跨度，否则采样会
    // 相对几何发生缩放/偏移，直线会因归一化误差出现厚度波动。
    CHECK(sdf->cover.width == Catch::Approx(pixels.width * texel).margin(1e-4f));
    CHECK(sdf->cover.height == Catch::Approx(pixels.height * texel).margin(1e-4f));
    const jewel::Rect bounds = path.bounds();
    CHECK(sdf->cover.width >= bounds.width + 4.0f);
    CHECK(sdf->cover.height >= bounds.height + 4.0f);
}

TEST_CASE("Path SDF texels match signed distances across nested contours", "[scenebuilder]") {
    jewel::detail::PathBuilder builder;
    builder.moveTo({-12.5f, -5.25f});
    builder.lineTo({19.5f, -5.25f});
    builder.lineTo({18.0f, 16.75f});
    builder.lineTo({-12.5f, 16.75f});
    builder.close();
    builder.moveTo({-4.0f, 0.0f});
    builder.lineTo({10.0f, 0.0f});
    builder.lineTo({3.0f, 12.0f});
    builder.close();
    for (const auto rule : {jewel::FillRule::EvenOdd, jewel::FillRule::NonZero}) {
        const auto path = builder.build(rule);
        for (float step : {0.5f, 0.37f}) {
            const auto sdf = jewel::render::bakePathSdf(path, step, 1.25f);
            REQUIRE(sdf);
            const auto pixels = sdf->bitmap.pixels();
            const auto width = static_cast<std::size_t>(sdf->bitmap.pixelSize().width);
            REQUIRE(width > 0);
            std::size_t mismatches = 0;
            for (std::size_t i = 0; i < pixels.size() / 4; ++i) {
                const Point center{sdf->cover.x + (static_cast<float>(i % width) + 0.5f) * step,
                                   sdf->cover.y + (static_cast<float>(i / width) + 0.5f) * step};
                const float encoded = jewel::render::encodeDistance(path.distance(center), sdf->range);
                if (pixels[4 * i + 3] != std::lround(encoded * 255.0f)) {
                    ++mismatches;
                }
            }
            CHECK(mismatches == 0);
        }
    }
}

TEST_CASE("An empty bitmap or destination has nothing to sample", "[scenebuilder]") {
    jewel::ImageBrush empty;
    CHECK_FALSE(jewel::render::describeImageSampling(empty, Rect{0.0f, 0.0f, 10.0f, 10.0f})
                    .has_value());

    const std::vector<std::uint8_t> pixels{255, 255, 255, 255};
    jewel::ImageBrush brush;
    brush.image = jewel::Bitmap::fromPixels(Size{1.0f, 1.0f}, pixels);
    CHECK_FALSE(jewel::render::describeImageSampling(brush, Rect{}).has_value());

    SceneSnapshot scene = sceneOf(10.0f, 10.0f);
    ShapeItem item;
    item.shape = jewel::rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f});
    item.brush = empty;
    scene.items.push_back(item);
    const BuiltScene built = buildScene(scene);
    CHECK(built.instances.empty());
    CHECK(built.images.empty());
    CHECK(built.stats.dropped == 1);
}

TEST_CASE("A path bakes a distance field texture", "[scenebuilder]") {
    jewel::render::clearPathSdfCache();
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{20.0f, 20.0f});
    builder.lineTo(Point{108.0f, 20.0f});
    builder.lineTo(Point{20.0f, 100.0f});
    builder.close();
    const jewel::Path path = builder.build();

    SceneSnapshot scene = sceneOf(200.0f, 200.0f);
    scene.items.push_back(solidItem(static_cast<Shape>(path), Color{1.0f, 1.0f, 1.0f, 1.0f}));
    const BuiltScene built = buildScene(scene);

    REQUIRE(built.instances.size() == 1);
    REQUIRE(built.batches.size() == 1);
    CHECK(built.batches.front().key.sdfKind == jewel::render::SdfKind::Texture);
    CHECK(built.batches.front().key.paint == jewel::render::ShapePaint::Fill);

    // 贴图覆盖包围盒外各 2 DIP，每个设备像素 2×2 个纹素。
    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.sdfRect[0] == Catch::Approx(18.0f));
    CHECK(instance.sdfRect[1] == Catch::Approx(18.0f));
    CHECK(instance.sdfRect[2] == Catch::Approx(92.0f));
    CHECK(instance.sdfRect[3] == Catch::Approx(84.0f));
    CHECK(instance.sdfInfo[0] == Catch::Approx(2.0f));
    CHECK(instance.sdfInfo[1] == Catch::Approx(0.5f));
    REQUIRE(built.images.size() == 1);
    CHECK(built.images.front().pixelSize().width == Catch::Approx(184.0f));
    CHECK(built.images.front().pixelSize().height == Catch::Approx(168.0f));

    // 同一路径再次压平命中缓存，贴图不重建。
    CHECK(jewel::render::pathSdfCacheSize() == 1);
    const BuiltScene again = buildScene(scene);
    CHECK(jewel::render::pathSdfCacheSize() == 1);
    CHECK(again.images.front() == built.images.front());
}

TEST_CASE("Path SDF cache keeps a full screen icon working set", "[scenebuilder]") {
    jewel::render::clearPathSdfCache();
    SceneSnapshot scene = sceneOf(400.0f, 400.0f);
    for (int index = 0; index < 40; ++index) {
        const float x = 10.0f + static_cast<float>(index % 8) * 24.0f;
        const float y = 10.0f + static_cast<float>(index / 8) * 24.0f;
        jewel::detail::PathBuilder builder;
        builder.moveTo(Point{x, y});
        builder.lineTo(Point{x + 10.0f, y});
        builder.lineTo(Point{x + 5.0f, y + 10.0f});
        builder.close();
        scene.items.push_back(solidItem(static_cast<Shape>(builder.build()),
                                        Color{1.0f, 1.0f, 1.0f, 1.0f}));
    }

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.images.size() == 40);
    // 工作集大于 32 条路径时缓存不能抖动，否则每帧都会重新烘焙并上传全部图标。
    CHECK(jewel::render::pathSdfCacheSize() == 40);
    const BuiltScene again = buildScene(scene);
    REQUIRE(again.images.size() == built.images.size());
    for (std::size_t index = 0; index < built.images.size(); ++index) {
        CHECK(again.images[index] == built.images[index]);
    }
    jewel::render::clearPathSdfCache();
}

TEST_CASE("A path stroke is expanded into an outline", "[scenebuilder]") {
    jewel::render::clearPathSdfCache();
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{40.0f, 40.0f});
    builder.lineTo(Point{120.0f, 40.0f});
    const jewel::Path line = builder.build();

    ShapeItem item = solidItem(static_cast<Shape>(line), Color{1.0f, 1.0f, 1.0f, 1.0f});
    item.paint = jewel::render::ShapePaint::Stroke;
    item.stroke.width = 8.0f;
    item.stroke.brush = SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};

    SceneSnapshot scene = sceneOf(200.0f, 200.0f);
    scene.items.push_back(item);
    const BuiltScene built = buildScene(scene);

    REQUIRE(built.instances.size() == 1);
    // 描边按填充绘制烘焙好的轮廓：四边形跟着轮廓长高了一个线宽，实例不再带线宽。
    CHECK(built.batches.front().key.paint == jewel::render::ShapePaint::Fill);
    CHECK(built.batches.front().key.sdfKind == jewel::render::SdfKind::Texture);
    const jewel::render::InstanceData& instance = built.instances.front();
    CHECK(instance.localBounds[1] == Catch::Approx(36.0f));
    CHECK(instance.localBounds[3] == Catch::Approx(8.0f));
    CHECK(instance.stroke[0] == 0.0f);
    CHECK(instance.stroke[1] == 0.0f);
}

namespace {

// 逐字节比较两帧压平结果：块级复用必须与全量压平产出完全相同的实例、批次与图层。
bool sameScene(const BuiltScene& left, const BuiltScene& right) {
    if (left.instances.size() != right.instances.size() ||
        left.glyphInstances.size() != right.glyphInstances.size() ||
        left.batches.size() != right.batches.size() || left.images.size() != right.images.size() ||
        left.layers.size() != right.layers.size()) {
        return false;
    }
    if (!left.instances.empty() &&
        std::memcmp(left.instances.data(), right.instances.data(),
                    left.instances.size() * sizeof(jewel::render::InstanceData)) != 0) {
        return false;
    }
    for (std::size_t index = 0; index < left.batches.size(); ++index) {
        if (!(left.batches[index].key == right.batches[index].key) ||
            left.batches[index].firstInstance != right.batches[index].firstInstance ||
            left.batches[index].instanceCount != right.batches[index].instanceCount) {
            return false;
        }
    }
    for (std::size_t index = 0; index < left.layers.size(); ++index) {
        const jewel::render::LayerSpan& expected = right.layers[index];
        const jewel::render::LayerSpan& actual = left.layers[index];
        if (actual.firstInstance != expected.firstInstance ||
            actual.instanceCount != expected.instanceCount ||
            actual.bounds.x != expected.bounds.x || actual.bounds.y != expected.bounds.y ||
            actual.bounds.width != expected.bounds.width ||
            actual.bounds.height != expected.bounds.height) {
            return false;
        }
    }
    return left.stats.drawn == right.stats.drawn && left.stats.dropped == right.stats.dropped &&
           left.stats.clipped == right.stats.clipped && left.stats.glyphs == right.stats.glyphs;
}

// 一个达到缓存门槛的场景：`blockCount` 段不可变块 + 一段可变尾部。
SceneSnapshot blockedScene(std::size_t blockItems, std::size_t blockCount, std::size_t tailItems) {
    SceneSnapshot scene;
    scene.viewport = {800.0f, 800.0f};
    for (std::size_t block = 0; block < blockCount; ++block) {
        auto items = std::make_shared<std::vector<ShapeItem>>();
        items->reserve(blockItems);
        for (std::size_t index = 0; index < blockItems; ++index) {
            const std::size_t ordinal = block * blockItems + index;
            const float x = static_cast<float>(ordinal % 40) * 20.0f;
            const float y = static_cast<float>(ordinal / 40) * 20.0f;
            items->push_back(
                solidItem(jewel::rectShape(Rect{x, y, 12.0f, 12.0f}), Color{1.0f, 0.5f, 0.25f, 1.0f}));
        }
        scene.items.appendBlock(std::move(items));
    }
    for (std::size_t index = 0; index < tailItems; ++index) {
        scene.items.push_back(solidItem(jewel::rectShape(Rect{0.0f, 0.0f, 8.0f, 8.0f}),
                                        Color{0.2f, 0.4f, 0.8f, 1.0f}));
    }
    return scene;
}

} // namespace

TEST_CASE("Freezing a subtree excludes an ancestor prefix and shares complete blocks", "[scenebuilder]") {
    jewel::render::BlockList<int> list;
    list.push_back(1);
    list.push_back(2);
    list.sealTail();
    list.push_back(3);
    std::vector<jewel::render::BlockList<int>::Block> child;
    list.freezeSuffix(1, child);
    REQUIRE(child.size() == 2);
    CHECK(*child[0] == std::vector<int>{2});
    CHECK(child[1] == list.frozenBlock(1));
    list.push_back(4);
    CHECK(*child[1] == std::vector<int>{3});
    list.freezeSuffix(list.size(), child);
    CHECK(child.empty());
}

TEST_CASE("A frame larger than the block cache flattens without eviction churn", "[scenebuilder][flattencache]") {
    const SceneSnapshot scene = blockedScene(2, jewel::render::kFlattenCacheMaxBlocks + 1, 0);
    REQUIRE(scene.items.size() >= jewel::render::kFlattenCacheMinItems);
    jewel::render::SceneFlattenCache cache;
    BuiltScene built;
    cache.build(scene, built);
    CHECK(sameScene(built, buildScene(scene)));
    CHECK(cache.rebuiltBlocks() == 0);
    CHECK(cache.cachedBlocks() == 0);
}

TEST_CASE("Block reuse matches a full flatten", "[scenebuilder][flattencache]") {
    const SceneSnapshot scene = blockedScene(400, 3, 400);
    REQUIRE(scene.items.size() >= jewel::render::kFlattenCacheMinItems);

    const BuiltScene expected = buildScene(scene);
    jewel::render::SceneFlattenCache cache;
    BuiltScene first;
    cache.build(scene, first);
    CHECK(sameScene(first, expected));
    CHECK(cache.reusedBlocks() == 0);
    CHECK(cache.rebuiltBlocks() == 3);

    // 第二帧块全部命中，结果仍必须与全量压平逐字节相同。
    BuiltScene second;
    cache.build(scene, second);
    CHECK(cache.reusedBlocks() == 3);
    CHECK(cache.rebuiltBlocks() == 0);
    CHECK(sameScene(second, expected));
}

TEST_CASE("Only the changed block is re-flattened", "[scenebuilder][flattencache]") {
    SceneSnapshot scene = blockedScene(400, 3, 0);
    jewel::render::SceneFlattenCache cache;
    BuiltScene built;
    cache.build(scene, built);
    REQUIRE(cache.cachedBlocks() == 3);

    // 换掉中间那块：只有它要重压，其余两块继续命中。
    auto middle = std::make_shared<std::vector<ShapeItem>>();
    middle->push_back(solidItem(jewel::rectShape(Rect{4.0f, 4.0f, 64.0f, 64.0f}),
                                Color{0.0f, 1.0f, 0.0f, 1.0f}));
    while (middle->size() < 400) {
        middle->push_back(solidItem(jewel::rectShape(Rect{0.0f, 0.0f, 12.0f, 12.0f}),
                                    Color{1.0f, 0.5f, 0.25f, 1.0f}));
    }
    SceneSnapshot changed = scene;
    changed.items = jewel::render::BlockList<ShapeItem>{};
    changed.items.appendBlock(scene.items.frozenBlock(0));
    changed.items.appendBlock(std::move(middle));
    changed.items.appendBlock(scene.items.frozenBlock(2));

    BuiltScene afterChange;
    cache.build(changed, afterChange);
    CHECK(cache.reusedBlocks() == 2);
    CHECK(cache.rebuiltBlocks() == 1);
    CHECK(sameScene(afterChange, buildScene(changed)));
}

TEST_CASE("The mutable tail is re-flattened every frame", "[scenebuilder][flattencache]") {
    SceneSnapshot scene = blockedScene(400, 3, 100);
    jewel::render::SceneFlattenCache cache;
    BuiltScene built;
    cache.build(scene, built);
    BuiltScene again;
    cache.build(scene, again);
    REQUIRE(cache.reusedBlocks() == 3);

    // 尾部是新录的内容：块继续命中，新条目就地压平，并与此前批次合成同一批。
    scene.items.push_back(solidItem(jewel::rectShape(Rect{2.0f, 2.0f, 10.0f, 10.0f}),
                                    Color{1.0f, 0.5f, 0.25f, 1.0f}));
    BuiltScene afterTail;
    cache.build(scene, afterTail);
    CHECK(cache.reusedBlocks() == 3);
    CHECK(sameScene(afterTail, buildScene(scene)));
}

TEST_CASE("Changing the viewport drops cached blocks", "[scenebuilder][flattencache]") {
    SceneSnapshot scene = blockedScene(400, 3, 0);
    jewel::render::SceneFlattenCache cache;
    BuiltScene built;
    cache.build(scene, built);
    BuiltScene again;
    cache.build(scene, again);
    REQUIRE(cache.reusedBlocks() == 3);

    // 视口变了，块内按旧视口剔除的结果不再有效。
    scene.viewport = {900.0f, 800.0f};
    BuiltScene resized;
    cache.build(scene, resized);
    CHECK(cache.reusedBlocks() == 0);
    CHECK(cache.rebuiltBlocks() == 3);
    CHECK(sameScene(resized, buildScene(scene)));
}

TEST_CASE("A layer spanning cached blocks keeps its instance range", "[scenebuilder][flattencache]") {
    SceneSnapshot scene = blockedScene(400, 3, 0);
    // 组跨过第 0 块的边界：实例区间必须按条目区间重新换算。
    jewel::render::SceneLayer layer;
    layer.firstItem = 300;
    layer.itemCount = 200;
    layer.opacity = 0.5f;
    layer.blurRadius = 4.0f;
    scene.layers.push_back(layer);

    const BuiltScene expected = buildScene(scene);
    jewel::render::SceneFlattenCache cache;
    BuiltScene built;
    cache.build(scene, built);
    CHECK(sameScene(built, expected));
    BuiltScene again;
    cache.build(scene, again);
    CHECK(cache.reusedBlocks() == 3);
    CHECK(sameScene(again, expected));
}

namespace {

// 一段只有一个字形的字形运行，用来核对字形与形状批次的先后。
GlyphItem glyphRun() {
    GlyphItem run;
    run.format = jewel::GlyphFormat::Alpha8;
    GlyphQuad quad;
    quad.bounds = Rect{0.0f, 0.0f, 8.0f, 8.0f};
    quad.uv = Rect{0.0f, 0.0f, 0.1f, 0.1f};
    quad.transform = Transform2D::translation(Point{10.0f, 10.0f});
    run.glyphs.push_back(quad);
    return run;
}

} // namespace

TEST_CASE("Glyph batches are interleaved by their paint position", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(200.0f, 100.0f);
    const Color color{0.5f, 0.5f, 0.5f, 1.0f};
    const Shape block = jewel::rectShape(Rect{0.0f, 0.0f, 20.0f, 20.0f});
    // 三个同键形状压平后本是一批；两段文字分别画在第 1、2 个形状之后，压平时必须把
    // 形状批次切开，把字形批次插在中间，后画的形状才能盖住先画的文字。
    scene.items.push_back(solidItem(block, color));
    scene.items.push_back(solidItem(block, color));
    scene.items.push_back(solidItem(block, color));
    scene.glyphs.push_back(glyphRun());
    scene.glyphs.push_back(glyphRun());
    scene.glyphPositions = {1, 2};

    const BuiltScene built = buildScene(scene);
    REQUIRE(built.batches.size() == 5);
    CHECK(built.batches[0].key.kind == DrawKind::Shape);
    CHECK(built.batches[0].firstInstance == 0);
    CHECK(built.batches[0].instanceCount == 1);
    CHECK(built.batches[1].key.kind == DrawKind::Glyph);
    CHECK(built.batches[1].firstInstance == 0);
    CHECK(built.batches[1].instanceCount == 1);
    CHECK(built.batches[2].key.kind == DrawKind::Shape);
    CHECK(built.batches[2].firstInstance == 1);
    CHECK(built.batches[2].instanceCount == 1);
    CHECK(built.batches[3].key.kind == DrawKind::Glyph);
    CHECK(built.batches[3].firstInstance == 1);
    CHECK(built.batches[3].instanceCount == 1);
    CHECK(built.batches[4].key.kind == DrawKind::Shape);
    CHECK(built.batches[4].firstInstance == 2);
    CHECK(built.batches[4].instanceCount == 1);

    // 没有位置记录的字形按旧规矩排在所有形状之后。
    SceneSnapshot legacy = scene;
    legacy.glyphPositions.clear();
    const BuiltScene tailOnly = buildScene(legacy);
    REQUIRE(tailOnly.batches.size() == 2);
    CHECK(tailOnly.batches[0].key.kind == DrawKind::Shape);
    CHECK(tailOnly.batches[0].instanceCount == 3);
    CHECK(tailOnly.batches[1].key.kind == DrawKind::Glyph);
    CHECK(tailOnly.batches[1].instanceCount == 2);
}

TEST_CASE("Text-only layers keep glyph ranges after culling", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(200.0f, 100.0f);
    auto hidden = glyphRun();
    hidden.clip = Rect{300, 300, 10, 10};
    scene.glyphs.push_back(hidden);
    scene.glyphs.push_back(glyphRun());
    scene.glyphs.push_back(glyphRun());
    scene.glyphs.push_back(glyphRun());
    scene.glyphPositions = {0, 0, 0, 0};
    jewel::render::SceneLayer layer;
    layer.firstGlyphRun = 2;
    layer.glyphRunCount = 1;
    layer.opacity = 0.5f;
    scene.layers.push_back(layer);
    const auto built = buildScene(scene);
    REQUIRE(built.layers.size() == 1);
    CHECK(built.glyphInstances.size() == 3);
    CHECK(built.layers[0].firstGlyph == 1);
    CHECK(built.layers[0].glyphCount == 1);
    CHECK(built.layers[0].bounds == Rect{10, 10, 8, 8});
}

TEST_CASE("The flatten cache interleaves glyphs like a full flatten", "[scenebuilder][flattencache]") {
    SceneSnapshot scene = blockedScene(400, 3, 400);
    scene.glyphs.push_back(glyphRun());
    scene.glyphs.push_back(glyphRun());
    scene.glyphPositions = {250, 1200};
    jewel::render::SceneLayer backdrop;
    backdrop.firstItem = 250;
    backdrop.firstGlyphRun = 1;
    backdrop.backdropBlurRadius = 4.0f;
    scene.layers.push_back(backdrop);

    const BuiltScene expected = buildScene(scene);
    // 字形批次落在形状批次之间：它之前的形状实例数等于它的位置。
    std::uint32_t shapesBeforeGlyph = 0;
    std::size_t glyphBatches = 0;
    std::uint32_t firstGlyphBoundary = 0;
    std::uint32_t secondGlyphBoundary = 0;
    for (const jewel::render::DrawBatch& batch : expected.batches) {
        if (batch.key.kind == DrawKind::Glyph) {
            if (glyphBatches == 0) {
                firstGlyphBoundary = shapesBeforeGlyph;
            } else if (glyphBatches == 1) {
                secondGlyphBoundary = shapesBeforeGlyph;
            }
            ++glyphBatches;
        } else {
            shapesBeforeGlyph += batch.instanceCount;
        }
    }
    CHECK(glyphBatches == 2);
    CHECK(firstGlyphBoundary == 250);
    CHECK(secondGlyphBoundary == 1200);

    jewel::render::SceneFlattenCache cache;
    BuiltScene built;
    cache.build(scene, built);
    CHECK(cache.rebuiltBlocks() == 3);
    CHECK(sameScene(built, expected));
    BuiltScene again;
    cache.build(scene, again);
    CHECK(cache.reusedBlocks() == 3);
    CHECK(sameScene(again, expected));
}
