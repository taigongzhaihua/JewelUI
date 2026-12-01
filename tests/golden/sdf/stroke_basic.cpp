// Golden image checks for strokes, dashes and four-edge borders.
//
// The reference is analytic: a centred stroke covers exactly `perimeter * width`,
// a dashed stroke covers the on fraction of that, and a border covers the outer
// box minus its inset box. Both catch gaps, double blends and broken arc length
// without storing a reference image.

#include <catch_amalgamated.hpp>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include "support/golden_fixture.hpp"

#include <cmath>
#include <numbers>

namespace {

using namespace jewel::golden;

using jewel::BorderStyle;
using jewel::Color;
using jewel::DashStyle;
using jewel::EdgeStroke;
using jewel::Rect;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::StrokeScaling;
using jewel::StrokeStyle;
using jewel::Transform2D;

const Color kWhite = Color::fromHex(0xFFFFFF);
const Color kRed = Color::fromHex(0xCC2222);
const Color kGreen = Color::fromHex(0x22CC44);
const Color kBlue = Color::fromHex(0x2244CC);
const Color kYellow = Color::fromHex(0xEECC22);

/// A stroke item: the shape's outline painted with `width` DIP, no dashes.
ShapeItem strokeItem(Shape shape, Color color, float width,
                     Transform2D transform = Transform2D::identity()) {
    ShapeItem shapeItem = item(std::move(shape), Brush{}, transform);
    shapeItem.paint = ShapePaint::Stroke;
    shapeItem.stroke.width = width;
    shapeItem.stroke.brush = SolidBrush{color};
    return shapeItem;
}

/// Counts how many pixels along a row are covered, which measures a band that
/// crosses the row.
int coveredAlongRow(const Image& image, int y, double threshold = 0.5) {
    int count = 0;
    for (int x = 0; x < static_cast<int>(image.width); ++x) {
        if (image.coverage(x, y) > threshold) {
            ++count;
        }
    }
    return count;
}

} // namespace

TEST_CASE("A solid stroke covers perimeter times width", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // A 88x88 rounded box with radius 12: perimeter = 2*(64+64) + 2*pi*12.
    const double radius = 12.0;
    const double perimeter = 2.0 * (88.0 - 2.0 * radius) * 2.0 + 2.0 * std::numbers::pi * radius;
    const double width = 8.0;

    SceneSnapshot scene;
    scene.items.push_back(strokeItem(box({20.0f, 20.0f, 88.0f, 88.0f}, 12.0f), kWhite, 8.0f));
    const Image image = g.render(scene);
    dump(image, "stroke_solid");

    // A centred band is the area between the outward and inward offsets, so it is
    // exactly the centreline perimeter times the width.
    CHECK(image.area() == Catch::Approx(perimeter * width).epsilon(0.02));
    // The inside and the outside stay clear.
    CHECK(image.coverage(64, 64) < 0.02);
    CHECK(image.coverage(2, 2) < 0.02);
    // The band straddles the outline: 16..24 on the left edge.
    CHECK(image.coverage(18, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(23, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(image.coverage(15, 64) < 0.02);
    CHECK(image.coverage(26, 64) < 0.02);
    CHECK(coveredAlongRow(image, 64) == Catch::Approx(16.0).margin(1.5));
}

TEST_CASE("Dashes follow the outline and the offset shifts them", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // No radius, so the outline starts at the top-left corner and runs right along
    // the top edge: 16 on, 16 off from there.
    ShapeItem dashed = strokeItem(box({20.0f, 20.0f, 88.0f, 88.0f}), kWhite, 8.0f);
    dashed.stroke.dash.pattern = {16.0f, 16.0f};

    SceneSnapshot scene;
    scene.items.push_back(dashed);
    const Image first = g.render(scene);
    dump(first, "stroke_dash");

    // The top edge band is at y in [16, 24]; sample its middle row. Arc length
    // starts at the top-left corner, so x=64 is 44 along: on (44 mod 32 = 12),
    // while x=40 is 20 along: off.
    CHECK(first.coverage(64, 20) == Catch::Approx(1.0).margin(0.03));
    CHECK(first.coverage(40, 20) < 0.03);
    // Half of the outline is painted.
    const double solid = 2.0 * (88.0 + 88.0) * 8.0;
    CHECK(first.area() == Catch::Approx(solid * 0.5).epsilon(0.05));

    // Shifting the phase by half a period swaps on and off. Nothing but the
    // instance data changed, so no geometry was rebuilt.
    ShapeItem shifted = dashed;
    shifted.stroke.dash.offset = 16.0f;
    SceneSnapshot second;
    second.items.push_back(shifted);
    const Image offset = g.render(second);
    dump(offset, "stroke_dash_offset");

    CHECK(offset.coverage(64, 20) < 0.03);
    CHECK(offset.coverage(40, 20) == Catch::Approx(1.0).margin(0.03));
    CHECK(offset.area() == Catch::Approx(first.area()).epsilon(0.02));
}

TEST_CASE("Dashes continue around rounded corners", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // Radius 12, dash 16/16. Arc length starts at the top-left arc's end, so the
    // top run is 0..64, the top-right arc 64..82.8 and the right run starts at 82.8.
    ShapeItem dashed = strokeItem(box({20.0f, 20.0f, 88.0f, 88.0f}, 12.0f), kWhite, 8.0f);
    dashed.stroke.dash.pattern = {16.0f, 16.0f};

    SceneSnapshot scene;
    scene.items.push_back(dashed);
    const Image image = g.render(scene);
    dump(image, "stroke_dash_rounded");

    // y=40.5 on the right edge is 91.35 along: 91.35 mod 32 = 27.35, so off. A
    // per-side restart would put it at 8.5 and paint it, so this pins the arc
    // length to be continuous across the corner.
    CHECK(image.coverage(108, 40) < 0.03);
    // A full period further down is on again.
    CHECK(image.coverage(108, 60) == Catch::Approx(1.0).margin(0.03));

    // Half the outline is painted, corners included.
    const double perimeter = 2.0 * (88.0 - 24.0) * 2.0 + 2.0 * std::numbers::pi * 12.0;
    CHECK(image.area() == Catch::Approx(perimeter * 8.0 * 0.5).epsilon(0.05));
}

TEST_CASE("A border stays continuous when the four edges differ", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    BorderStyle border;
    border.top.width = 10.0f;
    border.top.brush = SolidBrush{kRed};
    border.right.width = 20.0f;
    border.right.brush = SolidBrush{kGreen};
    border.bottom.width = 6.0f;
    border.bottom.brush = SolidBrush{kBlue};
    border.left.width = 14.0f;
    border.left.brush = SolidBrush{kYellow};

    ShapeItem bordered = item(box({16.0f, 16.0f, 96.0f, 96.0f}), Brush{});
    bordered.paint = ShapePaint::Border;
    bordered.border = border;

    SceneSnapshot scene;
    scene.items.push_back(bordered);
    const Image image = g.render(scene);
    dump(image, "border_edges");

    // Each side shows its own colour where it owns the fragment.
    CHECK(image.channel(64, 20, 0) > 180);  // red: high red, low green
    CHECK(image.channel(64, 20, 1) < 80);
    CHECK(image.channel(111, 64, 1) > 150); // green
    CHECK(image.channel(64, 111, 2) > 150); // blue
    CHECK(image.channel(20, 64, 0) > 180);  // yellow: high red and green
    CHECK(image.channel(20, 64, 1) > 150);
    CHECK(image.mask(64, 64) < 0.02);

    // The band is the outer box minus the inset box: no gaps at the corners and no
    // edge painted twice. Measuring that needs one colour, so the same widths are
    // rendered again in white.
    BorderStyle uniform = border;
    for (jewel::BorderEdge which : {jewel::BorderEdge::Top, jewel::BorderEdge::Right,
                                    jewel::BorderEdge::Bottom, jewel::BorderEdge::Left}) {
        uniform.edge(which).brush = SolidBrush{kWhite};
    }
    ShapeItem plain = item(box({16.0f, 16.0f, 96.0f, 96.0f}), Brush{});
    plain.paint = ShapePaint::Border;
    plain.border = uniform;

    SceneSnapshot plainScene;
    plainScene.items.push_back(plain);
    const Image measured = g.render(plainScene);

    const double outer = 96.0 * 96.0;
    const double inner = (96.0 - 14.0 - 20.0) * (96.0 - 10.0 - 6.0);
    CHECK(measured.area() == Catch::Approx(outer - inner).epsilon(0.01));
    // Widths are honoured: the right edge is the thickest, the inside stays clear.
    CHECK(measured.coverage(100, 64) == Catch::Approx(1.0).margin(0.02));
    CHECK(measured.coverage(89, 64) < 0.02);
}

TEST_CASE("Translucent border edges blend once", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // Four edges, same paint. Any overlap or seam would blend the corner twice and
    // show up as 0.75 instead of 0.5.
    BorderStyle border;
    for (jewel::BorderEdge which : {jewel::BorderEdge::Top, jewel::BorderEdge::Right,
                                    jewel::BorderEdge::Bottom, jewel::BorderEdge::Left}) {
        border.edge(which).width = 12.0f;
        border.edge(which).brush = SolidBrush{kWhite.withAlpha(0.5f)};
    }

    ShapeItem bordered = item(box({20.0f, 20.0f, 88.0f, 88.0f}, 10.0f), Brush{});
    bordered.paint = ShapePaint::Border;
    bordered.border = border;

    SceneSnapshot scene;
    scene.items.push_back(bordered);
    const Image image = g.render(scene);
    dump(image, "border_translucent");

    // Straight side plus all four mitres. The corners are rounded, so the sample
    // points sit on the diagonal just inside the band.
    checkChannel(image.channel(64, 20, 0), 0.5f, 2);
    checkChannel(image.channel(28, 28, 0), 0.5f, 2);
    checkChannel(image.channel(102, 28, 0), 0.5f, 2);
    checkChannel(image.channel(102, 102, 0), 0.5f, 2);
    checkChannel(image.channel(28, 102, 0), 0.5f, 2);
    // Inside stays clear.
    CHECK(image.coverage(64, 64) < 0.02);
}

TEST_CASE("A non-scaling stroke keeps its DIP width under scale", "[golden][stroke]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // A 40x40 box doubled: the outline lands on 40..120 and the band is measured
    // along the middle row.
    const Transform2D doubled =
        Transform2D::scale(2.0f, 2.0f).then(Transform2D::translation({20.0f, 0.0f}));

    ShapeItem scaled = strokeItem(box({20.0f, 20.0f, 40.0f, 40.0f}), kWhite, 4.0f, doubled);
    scaled.stroke.scaling = StrokeScaling::ScaleWithShape;

    ShapeItem fixed = scaled;
    fixed.stroke.scaling = StrokeScaling::NonScaling;

    SceneSnapshot scene;
    scene.items.push_back(scaled);
    const Image scaledImage = g.render(scene);
    dump(scaledImage, "stroke_scaled");

    SceneSnapshot tilted;
    tilted.items.push_back(fixed);
    const Image fixedImage = g.render(tilted);
    dump(fixedImage, "stroke_non_scaling");

    // ScaleWithShape doubles the width with the shape; NonScaling keeps 4 DIP.
    CHECK(coveredAlongRow(scaledImage, 44) == Catch::Approx(8.0).margin(1.5));
    CHECK(coveredAlongRow(fixedImage, 44) == Catch::Approx(4.0).margin(1.5));
}
