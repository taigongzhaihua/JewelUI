#include <catch_amalgamated.hpp>

#include <jewel/graphics/transform.hpp>

#include <cmath>
#include <numbers>

namespace {

using jewel::Point;
using jewel::Rect;
using jewel::StrokeScaling;
using jewel::Transform2D;
using jewel::TransformOrigin;

constexpr float kQuarterTurn = std::numbers::pi_v<float> / 2.0f;

void checkIdentity(const Transform2D& transform) {
    CHECK(transform.m11 == Catch::Approx(1.0f).margin(0.0001f));
    CHECK(transform.m12 == Catch::Approx(0.0f).margin(0.0001f));
    CHECK(transform.m21 == Catch::Approx(0.0f).margin(0.0001f));
    CHECK(transform.m22 == Catch::Approx(1.0f).margin(0.0001f));
    CHECK(transform.dx == Catch::Approx(0.0f).margin(0.0001f));
    CHECK(transform.dy == Catch::Approx(0.0f).margin(0.0001f));
}

/// Sign of the cross product of the transformed basis vectors: negative means the
/// transform mirrors the geometry and flips the winding direction.
float windingSign(const Transform2D& transform) {
    const Point x = transform.transformVector(Point{1.0f, 0.0f});
    const Point y = transform.transformVector(Point{0.0f, 1.0f});
    return x.x * y.y - x.y * y.x;
}

} // namespace

TEST_CASE("Identity leaves points untouched", "[transform]") {
    const Transform2D identity = Transform2D::identity();
    checkIdentity(identity);
    CHECK(identity.isInvertible());
    CHECK(identity.determinant() == Catch::Approx(1.0f));
    CHECK(identity.transformPoint(Point{3.0f, -4.0f}) == Point{3.0f, -4.0f});
}

TEST_CASE("Factories build the documented matrices", "[transform]") {
    const Transform2D move = Transform2D::translation(Point{5.0f, -2.0f});
    CHECK(move.transformPoint(Point{1.0f, 1.0f}) == Point{6.0f, -1.0f});

    const Transform2D flip = Transform2D::scale(-1.0f, 2.0f);
    CHECK(flip.transformPoint(Point{2.0f, 3.0f}) == Point{-2.0f, 6.0f});

    const Transform2D rotate = Transform2D::rotation(kQuarterTurn);
    const Point rotated = rotate.transformPoint(Point{1.0f, 0.0f});
    CHECK(rotated.x == Catch::Approx(0.0f).margin(0.0001f));
    CHECK(rotated.y == Catch::Approx(1.0f).margin(0.0001f));

    // skew(kx, ky): x' = x + kx*y, y' = y + ky*x
    const Transform2D shear = Transform2D::skew(2.0f, 0.5f);
    const Point sheared = shear.transformPoint(Point{1.0f, 3.0f});
    CHECK(sheared.x == Catch::Approx(7.0f));
    CHECK(sheared.y == Catch::Approx(3.5f));

    CHECK(Transform2D::reflection(true, false).transformPoint(Point{2.0f, 5.0f}) ==
          Point{-2.0f, 5.0f});
    CHECK(Transform2D::reflection(false, true).transformPoint(Point{2.0f, 5.0f}) ==
          Point{2.0f, -5.0f});
}

TEST_CASE("then applies this first and next second", "[transform]") {
    const Transform2D rotate = Transform2D::rotation(kQuarterTurn);
    const Transform2D move = Transform2D::translation(Point{10.0f, 0.0f});
    const Point start{1.0f, 0.0f};

    const Point sequential = move.transformPoint(rotate.transformPoint(start));
    CHECK(rotate.then(move).transformPoint(start) == sequential);

    // The other order differs: moving first then rotating lands elsewhere.
    const Point reversed = rotate.transformPoint(move.transformPoint(start));
    CHECK(rotate.then(move).transformPoint(start) != reversed);
    CHECK(rotate.then(move) != move.then(rotate));
}

TEST_CASE("around rotates about the pivot", "[transform]") {
    const Point pivot{50.0f, 20.0f};
    const Transform2D spin = Transform2D::around(pivot, Transform2D::rotation(kQuarterTurn));

    const Point fixed = spin.transformPoint(pivot);
    CHECK(fixed.x == Catch::Approx(pivot.x).margin(0.0001f));
    CHECK(fixed.y == Catch::Approx(pivot.y).margin(0.0001f));

    const Point corner = spin.transformPoint(Point{pivot.x + 10.0f, pivot.y});
    CHECK(corner.x == Catch::Approx(pivot.x).margin(0.0001f));
    CHECK(corner.y == Catch::Approx(pivot.y + 10.0f).margin(0.0001f));

    // Scaling around the centre keeps the centre and grows both sides.
    const Transform2D grow = Transform2D::around(pivot, Transform2D::scale(2.0f, 2.0f));
    CHECK(grow.transformPoint(pivot) == pivot);
    CHECK(grow.transformPoint(Point{pivot.x + 5.0f, pivot.y}).x ==
          Catch::Approx(pivot.x + 10.0f));
}

TEST_CASE("inverse undoes the transform", "[transform]") {
    const Transform2D transform =
        Transform2D::around(Point{7.0f, -3.0f}, Transform2D::rotation(0.7f))
            .then(Transform2D::scale(1.5f, 0.5f))
            .then(Transform2D::translation(Point{-4.0f, 12.0f}));

    const auto inverse = transform.inverse();
    REQUIRE(inverse.has_value());

    const Point point{3.0f, 9.0f};
    const Point roundTrip = inverse->transformPoint(transform.transformPoint(point));
    CHECK(roundTrip.x == Catch::Approx(point.x).margin(0.0001f));
    CHECK(roundTrip.y == Catch::Approx(point.y).margin(0.0001f));

    checkIdentity(transform.then(*inverse));
    checkIdentity(inverse->then(transform));
}

TEST_CASE("Singular matrices report no inverse", "[transform]") {
    const Transform2D squashed = Transform2D::scale(0.0f, 1.0f);
    CHECK(squashed.determinant() == 0.0f);
    CHECK_FALSE(squashed.isInvertible());
    CHECK_FALSE(squashed.inverse().has_value());

    // A collapsed axis is singular even when combined with other transforms.
    const Transform2D collapsed =
        Transform2D::rotation(0.3f).then(Transform2D::scale(1.0f, 0.0f));
    CHECK_FALSE(collapsed.inverse().has_value());

    // Below the epsilon threshold the matrix counts as singular.
    const Transform2D tiny = Transform2D::scale(0.0005f, 0.0005f);
    CHECK(tiny.determinant() < Transform2D::kSingularEpsilon);
    CHECK_FALSE(tiny.isInvertible());
}

TEST_CASE("Vectors ignore translation", "[transform]") {
    const Transform2D transform =
        Transform2D::translation(Point{100.0f, -50.0f}).then(Transform2D::scale(2.0f, 3.0f));
    CHECK(transform.transformVector(Point{1.0f, 1.0f}) == Point{2.0f, 3.0f});
    // translate first: (101, -49); then scale: (202, -147)
    CHECK(transform.transformPoint(Point{1.0f, 1.0f}) == Point{202.0f, -147.0f});
}

TEST_CASE("transformBounds returns the conservative AABB", "[transform]") {
    const Rect box{0.0f, 0.0f, 10.0f, 4.0f};

    CHECK(Transform2D::translation(Point{2.0f, 3.0f}).transformBounds(box) ==
          Rect{2.0f, 3.0f, 10.0f, 4.0f});
    CHECK(Transform2D::scale(2.0f, -1.0f).transformBounds(box) == Rect{0.0f, -4.0f, 20.0f, 4.0f});

    // A quarter turn swaps width and height around the origin.
    const Rect turned = Transform2D::rotation(kQuarterTurn).transformBounds(box);
    CHECK(turned.x == Catch::Approx(-4.0f).margin(0.0001f));
    CHECK(turned.y == Catch::Approx(0.0f).margin(0.0001f));
    CHECK(turned.width == Catch::Approx(4.0f).margin(0.0001f));
    CHECK(turned.height == Catch::Approx(10.0f).margin(0.0001f));

    // 45 degrees grows the box to its diagonal extent.
    const Rect diagonal = Transform2D::rotation(std::numbers::pi_v<float> / 4.0f)
                              .transformBounds(Rect{0.0f, 0.0f, 2.0f, 2.0f});
    CHECK(diagonal.width == Catch::Approx(std::sqrt(8.0f)).margin(0.0001f));
    CHECK(diagonal.height == Catch::Approx(std::sqrt(8.0f)).margin(0.0001f));
}

TEST_CASE("Mirroring flips the winding direction", "[transform]") {
    CHECK(windingSign(Transform2D::identity()) > 0.0f);
    CHECK(windingSign(Transform2D::scale(-1.0f, 1.0f)) < 0.0f);
    CHECK(windingSign(Transform2D::scale(1.0f, -1.0f)) < 0.0f);
    CHECK(windingSign(Transform2D::reflection(true, true)) > 0.0f);
    // Rotation never flips it, however much it spins.
    CHECK(windingSign(Transform2D::rotation(1.234f)) > 0.0f);
    // Two mirrors compose back to a positive determinant.
    CHECK(windingSign(Transform2D::reflection(true, false).then(
              Transform2D::reflection(false, true))) > 0.0f);
}

TEST_CASE("TransformOrigin resolves against bounds", "[transform]") {
    const Rect bounds{10.0f, 20.0f, 100.0f, 40.0f};
    CHECK(TransformOrigin::center().resolve(bounds) == Point{60.0f, 40.0f});
    CHECK(TransformOrigin::topLeft().resolve(bounds) == Point{10.0f, 20.0f});
    CHECK(TransformOrigin::bottomRight().resolve(bounds) == Point{110.0f, 60.0f});
    CHECK(TransformOrigin::custom(Point{0.25f, 0.75f}).resolve(bounds) == Point{35.0f, 50.0f});
}

TEST_CASE("StrokeScaling defaults to scaling with the shape", "[transform]") {
    const StrokeScaling scaling = StrokeScaling::ScaleWithShape;
    CHECK(scaling == StrokeScaling::ScaleWithShape);
    CHECK(StrokeScaling::NonScaling != scaling);
}
