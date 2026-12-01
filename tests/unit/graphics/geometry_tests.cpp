#include <catch_amalgamated.hpp>

#include <jewel/graphics/geometry.hpp>

#include <type_traits>

namespace {

using jewel::CornerRadii;
using jewel::CornerSmoothing;
using jewel::EdgeInsets;
using jewel::Point;
using jewel::Rect;
using jewel::Size;
using jewel::Thickness;

} // namespace

TEST_CASE("Geometry types are plain value types", "[geometry]") {
    static_assert(std::is_trivially_copyable_v<Point>);
    static_assert(std::is_trivially_copyable_v<Size>);
    static_assert(std::is_trivially_copyable_v<Rect>);
    static_assert(std::is_trivially_copyable_v<Thickness>);
    static_assert(std::is_trivially_copyable_v<CornerRadii>);
    static_assert(std::is_trivially_copyable_v<CornerSmoothing>);
    static_assert(std::is_trivially_copyable_v<EdgeInsets>);

    static_assert(std::is_trivially_copy_constructible_v<Rect>);
    static_assert(std::is_trivially_destructible_v<Rect>);
    CHECK(sizeof(Point) == 2 * sizeof(float));
    CHECK(sizeof(Rect) == 4 * sizeof(float));
}

TEST_CASE("Defaults are zero except the colour alpha", "[geometry]") {
    const Point point;
    const Size size;
    const Rect rect;
    const Thickness thickness;
    const EdgeInsets insets;

    CHECK(point == Point{0.0f, 0.0f});
    CHECK(size == Size{0.0f, 0.0f});
    CHECK(rect == Rect{0.0f, 0.0f, 0.0f, 0.0f});
    CHECK(thickness == Thickness{0.0f, 0.0f, 0.0f, 0.0f});
    CHECK(insets == EdgeInsets{0.0f, 0.0f, 0.0f, 0.0f});
}

TEST_CASE("Rect edges derive from position and size", "[geometry]") {
    const Rect rect{10.0f, 20.0f, 100.0f, 50.0f};
    CHECK(rect.right() == Catch::Approx(110.0f));
    CHECK(rect.bottom() == Catch::Approx(70.0f));

    const Rect negative{-10.0f, -5.0f, 4.0f, 2.0f};
    CHECK(negative.right() == Catch::Approx(-6.0f));
    CHECK(negative.bottom() == Catch::Approx(-3.0f));
}

TEST_CASE("Thickness factories match their documentation", "[geometry]") {
    CHECK(Thickness::all(4.0f) == Thickness{4.0f, 4.0f, 4.0f, 4.0f});
    CHECK(Thickness::symmetric(8.0f, 2.0f) == Thickness{8.0f, 2.0f, 8.0f, 2.0f});
    CHECK(CornerRadii::uniform(6.0f) == CornerRadii{6.0f, 6.0f, 6.0f, 6.0f});
}

TEST_CASE("Per-corner values stay independent", "[geometry]") {
    const CornerRadii radii{1.0f, 2.0f, 3.0f, 4.0f};
    CHECK(radii.topLeft == 1.0f);
    CHECK(radii.topRight == 2.0f);
    CHECK(radii.bottomRight == 3.0f);
    CHECK(radii.bottomLeft == 4.0f);
    CHECK(radii != CornerRadii::uniform(1.0f));

    const CornerSmoothing smoothing{0.0f, 0.25f, 0.5f, 1.0f};
    CHECK(smoothing.bottomLeft == 1.0f);
}
