#include <catch_amalgamated.hpp>

#include <render/api/instance.hpp>
#include <render/api/scene_builder.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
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
using jewel::render::kMaxPolygonEdges;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;

Shape box(float width, float height, float radius = 0.0f) {
    BoxShape shape;
    shape.size = {width, height};
    shape.corners = CornerRadii::uniform(radius);
    return static_cast<Shape>(shape);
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

/// Evaluates the convex half planes exactly like the fragment shader does.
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

    // A boolean group needs the path fallback that does not exist yet.
    jewel::GroupShape group;
    group.a = box(10.0f, 10.0f);
    group.b = box(5.0f, 5.0f);
    group.op = jewel::BooleanOp::Union;
    scene.items.push_back(solidItem(static_cast<Shape>(group), Color{1.0f, 1.0f, 1.0f, 1.0f}));

    // Outside the viewport.
    scene.items.push_back(
        solidItem(box(10.0f, 10.0f), Color{1.0f, 1.0f, 1.0f, 1.0f}, Transform2D::translation({400.0f, 0.0f})));

    const BuiltScene built = buildScene(scene);
    CHECK(built.instances.empty());
    CHECK(built.batches.empty());
    CHECK(built.stats.dropped == 5);
}

TEST_CASE("Painter order is kept and only adjacent equal keys merge", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(200.0f, 200.0f);
    const Color white{1.0f, 1.0f, 1.0f, 1.0f};

    scene.items.push_back(solidItem(box(10.0f, 10.0f), white));
    scene.items.push_back(solidItem(box(10.0f, 10.0f), white, Transform2D::translation({20.0f, 0.0f})));

    LinearGradientBrush gradient;
    gradient.stops = {GradientStop{0.0f, Color{1.0f, 0.0f, 0.0f, 1.0f}},
                      GradientStop{1.0f, Color{0.0f, 0.0f, 1.0f, 1.0f}}};
    ShapeItem gradientItem = solidItem(box(10.0f, 10.0f), white);
    gradientItem.brush = gradient;
    scene.items.push_back(gradientItem);

    scene.items.push_back(solidItem(box(10.0f, 10.0f), white, Transform2D::translation({0.0f, 40.0f})));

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

    // The submission order survives: the instance at index 3 is the last drawn.
    CHECK(built.instances[3].translation[1] == 40.0f);
}

TEST_CASE("Clips become scissor rectangles in device pixels", "[scenebuilder]") {
    SceneSnapshot scene = sceneOf(100.0f, 100.0f, 2.0f);
    const Color white{1.0f, 1.0f, 1.0f, 1.0f};

    ShapeItem clipped = solidItem(box(50.0f, 50.0f), white);
    clipped.clip = Rect{10.5f, 20.25f, 30.0f, 40.0f};
    scene.items.push_back(clipped);

    // A clip that covers the whole target must not break the batch.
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

    // A clip entirely outside the target culls the item.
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

    // `item.transform` is applied after the shape's own transform.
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
                // Skip the boundary band, where the analytic distance is only
                // accurate in sign.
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
    // Resampling a linear ramp keeps the ramp.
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
    ShapeItem item = solidItem(
        static_cast<Shape>(EllipseShape{Rect{0.0f, 0.0f, 80.0f, 80.0f}}), Color{});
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
