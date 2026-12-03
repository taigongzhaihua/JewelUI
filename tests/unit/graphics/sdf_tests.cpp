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

// 从 (0,0) 到 (10,4) 的参照矩形。
constexpr Rect kBox{0.0f, 0.0f, 10.0f, 4.0f};

} // namespace

TEST_CASE("A sharp box has the half-plane distance", "[sdf]") {
    const CornerRadii sharp{};
    const CornerSmoothing smooth{};

    // 内部：到最近边的距离，取负值。
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, sharp, smooth) ==
          Catch::Approx(-2.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{1.0f, 3.5f}, kBox, sharp, smooth) ==
          Catch::Approx(-0.5f).margin(kTolerance));

    // 外部，沿边的法线方向向外。
    CHECK(jewel::detail::sdRoundedBox(Point{-3.0f, 2.0f}, kBox, sharp, smooth) ==
          Catch::Approx(3.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 9.0f}, kBox, sharp, smooth) ==
          Catch::Approx(5.0f).margin(kTolerance));

    // 外部，沿对角线离开角点：欧氏距离。
    CHECK(jewel::detail::sdRoundedBox(Point{-3.0f, -4.0f}, kBox, sharp, smooth) ==
          Catch::Approx(5.0f).margin(kTolerance));

    // 恰好落在边界上。
    CHECK(jewel::detail::sdRoundedBox(Point{0.0f, 2.0f}, kBox, sharp, smooth) ==
          Catch::Approx(0.0f).margin(kTolerance));
}

TEST_CASE("Rounded corners keep the arc distance", "[sdf]") {
    const CornerRadii radii = CornerRadii::uniform(1.0f);
    const CornerSmoothing smooth{};

    // 从角点向内一个半径处是圆弧圆心，因此距离为 -r。
    CHECK(jewel::detail::sdRoundedBox(Point{1.0f, 1.0f}, kBox, radii, smooth) ==
          Catch::Approx(-1.0f).margin(kTolerance));
    // 盒子中心不受圆角影响。
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, radii, smooth) ==
          Catch::Approx(-2.0f).margin(kTolerance));
    // 包围盒的角点本身落在外部，偏移量等于圆弧内缩。
    CHECK(jewel::detail::sdRoundedBox(Point{0.0f, 0.0f}, kBox, radii, smooth) ==
          Catch::Approx(std::sqrt(2.0f) - 1.0f).margin(kTolerance));
}

TEST_CASE("Each corner uses its own radius", "[sdf]") {
    const CornerRadii radii{2.0f, 0.0f, 0.0f, 0.0f};  // 只有左上角是圆角
    const CornerSmoothing smooth{};

    // 左上角被切掉……
    CHECK(jewel::detail::sdRoundedBox(Point{0.0f, 0.0f}, kBox, radii, smooth) > 0.5f);
    // ……而右上角保持尖角，并且恰好落在边界上。
    CHECK(jewel::detail::sdRoundedBox(Point{10.0f, 0.0f}, kBox, radii, smooth) ==
          Catch::Approx(0.0f).margin(kTolerance));
    CHECK(jewel::detail::sdRoundedBox(Point{9.5f, 0.5f}, kBox, radii, smooth) < 0.0f);
}

TEST_CASE("Oversized radii are scaled down instead of overlapping", "[sdf]") {
    // 两个 8 单位的半径放不进 10 单位的边；各自缩小到 5。
    const CornerRadii radii = CornerRadii::uniform(8.0f);
    const CornerSmoothing smooth{};

    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 2.0f}, kBox, radii, smooth) < 0.0f);
    // 形状退化成胶囊形；上边中点成为边界。
    CHECK(jewel::detail::sdRoundedBox(Point{5.0f, 0.0f}, kBox, radii, smooth) ==
          Catch::Approx(0.0f).margin(0.01f));
}

TEST_CASE("Smoothing bends corners towards a squircle", "[sdf]") {
    const CornerRadii radii = CornerRadii::uniform(1.0f);
    const CornerSmoothing sharpSmoothing{};
    const CornerSmoothing squircle{1.0f, 1.0f, 1.0f, 1.0f};

    // 角点对角线上的点落在圆角之外，却落在方圆形之内，后者向外探得更远。
    const Point diagonal{0.2f, 0.2f};
    const float circle = jewel::detail::sdRoundedBox(diagonal, kBox, radii, sharpSmoothing);
    const float smooth = jewel::detail::sdRoundedBox(diagonal, kBox, radii, squircle);
    CHECK(circle > 0.0f);
    CHECK(smooth < circle);
    CHECK(smooth < 0.0f);

    // 中心与边上的点保持无圆角盒子的距离。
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
    const Rect ellipse{0.0f, 0.0f, 20.0f, 10.0f};  // 半径 10 x 5

    CHECK(jewel::detail::sdEllipse(Point{10.0f, 5.0f}, ellipse) ==
          Catch::Approx(-5.0f).margin(kTolerance));
    // 两个轴向上都精确。
    CHECK(jewel::detail::sdEllipse(Point{20.0f, 5.0f}, ellipse) ==
          Catch::Approx(0.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{15.0f, 5.0f}, ellipse) ==
          Catch::Approx(-5.0f).margin(kTolerance));
    CHECK(jewel::detail::sdEllipse(Point{10.0f, 15.0f}, ellipse) ==
          Catch::Approx(5.0f).margin(kTolerance));

    // 离开轴线后，内外符号依然正确。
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
    // 覆盖下臂与左臂的 L 形。
    const std::vector<Point> shape{{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 4.0f},
                                   {4.0f, 4.0f},  {4.0f, 10.0f}, {0.0f, 10.0f}};
    const std::span<const Point> points{shape};

    CHECK(jewel::detail::sdPolygon(Point{2.0f, 2.0f}, points, FillRule::NonZero) < 0.0f);
    CHECK(jewel::detail::sdPolygon(Point{8.0f, 2.0f}, points, FillRule::NonZero) < 0.0f);
    CHECK(jewel::detail::sdPolygon(Point{2.0f, 8.0f}, points, FillRule::NonZero) < 0.0f);
    // 被去掉的象限在外部；最近的边是缺口的底部。
    CHECK(jewel::detail::sdPolygon(Point{8.0f, 8.0f}, points, FillRule::NonZero) ==
          Catch::Approx(4.0f).margin(0.01f));
    // 沿对角线离开内角点时保持角点距离。
    CHECK(jewel::detail::sdPolygon(Point{3.0f, 3.0f}, points, FillRule::NonZero) < 0.0f);
}

TEST_CASE("Fill rules disagree only on self overlapping polygons", "[sdf]") {
    // 按标准交叉顺序描出的五角星：中心在 NonZero 下属于内部，
    // 在 EvenOdd 下属于外部。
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
    // 镜像变换的奇异值为 1。
    CHECK(jewel::detail::minScaleFactor(Transform2D::reflection(true, false)) ==
          Catch::Approx(1.0f));
}
