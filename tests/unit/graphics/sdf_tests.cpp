#include <catch_amalgamated.hpp>

#include "graphics/sdf.hpp"

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

#include <array>
#include <cmath>
#include <vector>

namespace {

using jewel::CornerRadii;
using jewel::CornerSmoothing;
using jewel::FillRule;
using jewel::Point;
using jewel::Rect;

constexpr float kTolerance = 0.001f;

/// Unit square from (0,0) to (10,4).
constexpr Rect kBox{0.0f, 0.0f, 10.0f, 4.0f};

} // namespace

TEST_CASE("A sharp box has the half-plane distance", "[sdf]") {
    const CornerRadii sharp{};
    const CornerSmoothing smooth{};

    // Inside: distance to the nearest edge, negative.
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, sharp, smooth) ==
          Catch::Approx(-2.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{1.0f, 3.5f}, kBox, sharp, smooth) ==
          Catch::Approx(-0.5f).margin(kTolerance));

    // Outside, straight out from an edge.
    CHECK(jewel::detail::sdRoundedBox(Point{-3.0f, 2.0f}, kBox, sharp, smooth) ==
          Catch::Approx(3.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 9.0f}, kBox, sharp, smooth) ==
          Catch::Approx(5.0f).margin(kTolerance));

    // Outside, diagonally off a corner: Euclidean distance.
    CHECK(jewel::detail::sdRoundedBox(Point{-3.0f, -4.0f}, kBox, sharp, smooth) ==
          Catch::Approx(5.0f).margin(kTolerance));

    // Exactly on the boundary.
    CHECK(jewel::detail::sdRoundedBox(Point{0.0f, 2.0f}, kBox, sharp, smooth) ==
          Catch::Approx(0.0f).margin(kTolerance));
}

TEST_CASE("Rounded corners keep the arc distance", "[sdf]") {
    const CornerRadii radii = CornerRadii::uniform(1.0f);
    const CornerSmoothing smooth{};

    // One radius in from the corner is the arc centre, so the distance is -r.
    CHECK(jewel::detail::sdRoundedBox(Point{1.0f, 1.0f}, kBox, radii, smooth) ==
          Catch::Approx(-1.0f).margin(kTolerance));
    // Centre of the box is unaffected by the rounding.
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, radii, smooth) ==
          Catch::Approx(-2.0f).margin(kTolerance));
    // The very corner of the bounding box is outside by the arc inset.
    CHECK(jewel::detail::sdRoundedBox(Point{0.0f, 0.0f}, kBox, radii, smooth) ==
          Catch::Approx(std::sqrt(2.0f) - 1.0f).margin(kTolerance));
}

TEST_CASE("Each corner uses its own radius", "[sdf]") {
    const CornerRadii radii{2.0f, 0.0f, 0.0f, 0.0f};  // only top-left is round
    const CornerSmoothing smooth{};

    // Top-left corner is cut away...
    CHECK(jewel::detail::sdRoundedBox(Point{0.0f, 0.0f}, kBox, radii, smooth) > 0.5f);
    // ...while the top-right corner stays sharp and exactly on the boundary.
    CHECK(jewel::detail::sdRoundedBox(Point{10.0f, 0.0f}, kBox, radii, smooth) ==
          Catch::Approx(0.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{9.5f, 0.5f}, kBox, radii, smooth) < 0.0f);
}

TEST_CASE("Oversized radii are scaled down instead of overlapping", "[sdf]") {
    // Two 8 unit radii cannot fit on a 10 unit edge; they shrink to 5 each.
    const CornerRadii radii = CornerRadii::uniform(8.0f);
    const CornerSmoothing smooth{};

    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, radii, smooth) < 0.0f);
    // The shape degenerates to a capsule; the middle of the top edge is a boundary.
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 0.0f}, kBox, radii, smooth) ==
          Catch::Approx(0.0f).margin(0.01f));
}

TEST_CASE("Smoothing bends corners towards a squircle", "[sdf]") {
    const CornerRadii radii = CornerRadii::uniform(1.0f);
    const CornerSmoothing sharpSmoothing{};
    const CornerSmoothing squircle{1.0f, 1.0f, 1.0f, 1.0f};

    // A point on the diagonal of the corner is outside the circular corner but
    // inside the squircle, which reaches further out.
    const Point diagonal{0.2f, 0.2f};
    const float circle = jewel::detail::sdRoundedBox(diagonal, kBox, radii, sharpSmoothing);
    const float smooth = jewel::detail::sdRoundedBox(diagonal, kBox, radii, squircle);
    CHECK(circle > 0.0f);
    CHECK(smooth < circle);
    CHECK(smooth < 0.0f);

    // The centre and the edges keep the plain box distance.
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, radii, squircle) ==
          Catch::Approx(-2.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{-1.0f, 2.0f}, kBox, radii, squircle) ==
          Catch::Approx(1.0f).margin(kTolerance));
}

TEST_CASE("An inset box moves its edges inwards", "[sdf]") {
    const Rect inset{2.0f, 1.0f, 6.0f, 2.0f};
    const CornerRadii sharp{};
    const CornerSmoothing smooth{};

    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, inset, sharp, smooth) ==
          Catch::Approx(-1.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{0.5f, 2.0f}, inset, sharp, smooth) ==
          Catch::Approx(1.5f).margin(kTolerance));
}

TEST_CASE("A circle distance is exact", "[sdf]") {
    const Rect circle{0.0f, 0.0f, 20.0f, 20.0f};

    CHECK(jewel::detail::sdEllipse(Point{10.0f, 10.0f}, circle) ==
          Catch::Approx(-10.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{10.0f, 12.0f}, circle) ==
          Catch::Approx(-8.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{10.0f, 0.0f}, circle) ==
          Catch::Approx(0.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{10.0f, 25.0f}, circle) ==
          Catch::Approx(5.0f).margin(kTolerance));
}

TEST_CASE("An ellipse keeps the correct sign and axis distances", "[sdf]") {
    const Rect ellipse{0.0f, 0.0f, 20.0f, 10.0f};  // radii 10 x 5

    CHECK(jewel::detail::sdEllipse(Point{10.0f, 5.0f}, ellipse) ==
          Catch::Approx(-5.0f).margin(kTolerance));
    // Exact on both axes.
    CHECK(jewel::detail::sdEllipse(Point{20.0f, 5.0f}, ellipse) ==
          Catch::Approx(0.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{15.0f, 5.0f}, ellipse) ==
          Catch::Approx(-5.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{10.0f, 15.0f}, ellipse) ==
          Catch::Approx(5.0f).margin(kTolerance));

    // Inside and outside stay signed correctly off the axes.
    CHECK(jewel::detail::sdEllipse(Point{11.0f, 5.0f}, ellipse) < 0.0f);
    CHECK(jewel::detail::sdEllipse(Point{18.0f, 25.0f}, ellipse) > 0.0f);
}

TEST_CASE("Polygon distance uses the nearest edge", "[sdf]") {
    const std::vector<Point> square{{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 10.0f}, {0.0f, 10.0f}};
    const std::span<const Point> points{square};

    CHECK(jewel::detail::sdPolygon(Point{5.0f, 5.0f}, points, FillRule::NonZero) ==
          Catch::Approx(-5.0f).margin(kTolerance));
    CHECK(jewel::detail::sdPolygon(Point{5.0f, 12.0f}, points, FillRule::NonZero) ==
          Catch::Approx(2.0f).margin(kTolerance));
    CHECK(jewel::detail::sdPolygon(Point{-3.0f, -4.0f}, points, FillRule::NonZero) ==
          Catch::Approx(5.0f).margin(kTolerance));
}

TEST_CASE("A concave polygon keeps the correct inside", "[sdf]") {
    // An L shape covering the bottom and left arms.
    const std::vector<Point> shape{{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 4.0f},
                                   {4.0f, 4.0f},  {4.0f, 10.0f}, {0.0f, 10.0f}};
    const std::span<const Point> points{shape};

    CHECK(jewel::detail::sdPolygon(Point{2.0f, 2.0f}, points, FillRule::NonZero) < 0.0f);
    CHECK(jewel::detail::sdPolygon(Point{8.0f, 2.0f}, points, FillRule::NonZero) < 0.0f);
    CHECK(jewel::detail::sdPolygon(Point{2.0f, 8.0f}, points, FillRule::NonZero) < 0.0f);
    // The removed quadrant is outside; the nearest edge is the notch bottom.
    CHECK(jewel::detail::sdPolygon(Point{8.0f, 8.0f}, points, FillRule::NonZero) ==
          Catch::Approx(4.0f).margin(0.01f));
    // Diagonally off the inner corner keeps the corner distance.
    CHECK(jewel::detail::sdPolygon(Point{3.0f, 3.0f}, points, FillRule::NonZero) < 0.0f);
}

TEST_CASE("Fill rules disagree only on self overlapping polygons", "[sdf]") {
    // A five pointed star traced with the standard crossing order: the centre is
    // inside under NonZero and outside under EvenOdd.
    const std::vector<Point> star{{5.0f, 0.0f},  {9.51f, 9.06f}, {0.49f, 3.82f},
                                  {9.51f, 3.82f}, {0.49f, 9.06f}};
    const std::span<const Point> points{star};

    CHECK(jewel::detail::sdPolygon(Point{5.0f, 5.0f}, points, FillRule::NonZero) < 0.0f);
    CHECK(jewel::detail::sdPolygon(Point{5.0f, 5.0f}, points, FillRule::EvenOdd) > 0.0f);
}

TEST_CASE("A degenerate polygon is empty", "[sdf]") {
    const std::array<Point, 2> line{Point{0.0f, 0.0f}, Point{1.0f, 1.0f}};
    CHECK(std::isinf(jewel::detail::sdPolygon(Point{0.0f, 0.0f}, {line.data(), line.size()},
                                              FillRule::NonZero)));
}

TEST_CASE("The scale factor follows the smallest singular value", "[sdf]") {
    using jewel::Transform2D;
    CHECK(jewel::detail::minScaleFactor(Transform2D::identity()) == Catch::Approx(1.0f));
    CHECK(jewel::detail::minScaleFactor(Transform2D::scale(2.0f, 0.5f)) ==
          Catch::Approx(0.5f));
    CHECK(jewel::detail::minScaleFactor(Transform2D::scale(3.0f, 3.0f)) == Catch::Approx(3.0f));
    CHECK(jewel::detail::minScaleFactor(Transform2D::rotation(0.7f)) == Catch::Approx(1.0f));
    // Mirroring has unit singular values.
    CHECK(jewel::detail::minScaleFactor(Transform2D::reflection(true, false)) ==
          Catch::Approx(1.0f));
}
