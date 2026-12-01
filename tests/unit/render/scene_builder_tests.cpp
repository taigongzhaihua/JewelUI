#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <limits>
#include <render/api/instance.hpp>
#include <render/api/scene_builder.hpp>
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
    scene.items.push_back(solidItem(box(10.0f, 10.0f),
                                    Color{1.0f, 1.0f, 1.0f, 1.0f},
                                    Transform2D::translation({400.0f, 0.0f})));

    const BuiltScene built = buildScene(scene);
    CHECK(built.instances.empty());
    CHECK(built.batches.empty());
    CHECK(built.stats.dropped == 5);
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
    // `brush` is ignored for strokes; the style's brush is the paint.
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
    CHECK(instance.stroke[1] == 0.0f); // solid
    CHECK(instance.stroke[3] == 0.0f); // scaling with the shape
    CHECK(instance.stopColors[0][0] == 0.25f);
    // The outline length is available for dash fitting: two 60 DIP runs, two 20 DIP
    // runs and four quarter arcs of radius 10.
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

    // An odd count duplicates, which no longer fits: that renders solid.
    ShapeItem odd = dashed;
    odd.stroke.dash.pattern = {6.0f, 4.0f, 2.0f};
    scene.items.push_back(odd);

    // Four runs fit exactly.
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
    // A 100x100 box with no radius has a perimeter of 400.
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
    // 400 / 10 is already a whole number of periods, so nothing is rescaled.
    CHECK(instance.dashPattern[0] == Catch::Approx(7.0f));
    CHECK(instance.dashPattern[1] == Catch::Approx(3.0f));

    // A 96 wide box gives 384, which is 38.4 periods of 10: the pattern grows by
    // 384 / 380 so the seam closes.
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

    // Borders only exist for box outlines.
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
    // Only the right edge is non-scaling: flag bit 2.
    CHECK(static_cast<std::uint32_t>(instance.stroke[3]) == (1u << 2));
    CHECK(instance.translation[2] == Catch::Approx(0.5f));
}

TEST_CASE("A stroke widens the culling bounds", "[scenebuilder][stroke]") {
    // The outline sits entirely left of the viewport, but a wide stroke reaches in.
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

        // 80 + 40 + 80 + 40 = 240 whatever the winding.
        CHECK(instance.metrics[0] == Catch::Approx(240.0f));
        CHECK(instance.edgeStarts[0] == 0.0f);
        CHECK(instance.edgeStarts[1] == Catch::Approx(80.0f));
        CHECK(instance.edgeStarts[2] == Catch::Approx(120.0f));
        CHECK(instance.edgeStarts[3] == Catch::Approx(200.0f));

        // The first edge runs along the top from left to right after the rewind,
        // so its outward normal points up.
        CHECK(instance.edges[0][0] == 0.0f);
        CHECK(instance.edges[0][1] == -1.0f);
        CHECK(instance.edges[0][2] == -10.0f);
        // A point 30 DIP along the top edge projects 30 from the edge start.
        CHECK(instance.edges[0][3] == Catch::Approx(10.0f));
        CHECK(instance.stroke[1] == 2.0f);
    }
}

TEST_CASE("Glyphs batch by format and clip only", "[scenebuilder][glyph]") {
    SceneSnapshot scene;
    scene.viewport = Size{512.0f, 256.0f};

    jewel::render::GlyphItem item;
    item.format = jewel::render::GlyphFormat::Alpha8;
    for (int index = 0; index < 4; ++index) {
        jewel::render::GlyphQuad quad;
        quad.bounds = Rect{0.0f, 0.0f, 8.0f, 12.0f};
        quad.uv = Rect{0.0f, 0.0f, 0.01f, 0.01f};
        quad.transform = Transform2D::translation(Point{4.0f + 10.0f * index, 20.0f});
        // Alternating pages must not split the batch: the page is an array layer.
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

    // The glyph instance mirrors the quad: local box, uv, transform and layer.
    const jewel::render::GlyphInstance& glyph = built.glyphInstances.at(1);
    CHECK(glyph.rect[2] == Catch::Approx(8.0f));
    CHECK(glyph.rect[3] == Catch::Approx(12.0f));
    CHECK(glyph.uv[2] == Catch::Approx(0.01f));
    CHECK(glyph.translation[0] == Catch::Approx(14.0f));
    CHECK(glyph.translation[1] == Catch::Approx(20.0f));
    CHECK(glyph.layer == 1);
    CHECK(glyph.flags == static_cast<std::uint32_t>(jewel::render::GlyphFormat::Alpha8));
}

TEST_CASE("Ten thousand glyphs stay within two draws", "[scenebuilder][glyph]") {
    SceneSnapshot scene;
    scene.viewport = Size{1024.0f, 1024.0f};

    // Half coverage, half distance glyphs: the two formats are the only thing that
    // may split the batch, so this is the worst case for a text heavy frame.
    for (const jewel::render::GlyphFormat format :
         {jewel::render::GlyphFormat::Alpha8, jewel::render::GlyphFormat::Distance}) {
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
