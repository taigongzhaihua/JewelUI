// 矢量路径（设计 02 §3.1/§3.7，S5.1）：构造、扁平化、填充规则、距离、变换与形状桥接。
//
// 断言尽量用解析值而不是“看起来对”：包围盒来自曲线自身的极值，椭圆覆盖率与 πab
// 比较，距离符号在随机多边形上与包含判定互相校验。

#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/shape.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <vector>

#include "graphics/shape_desc.hpp"

using jewel::CornerRadii;
using jewel::FillRule;
using jewel::Path;
using jewel::Point;
using jewel::Rect;
using jewel::Shape;
using jewel::Size;
using jewel::Transform2D;

namespace {

constexpr float kPi = 3.14159265358979323846f;

// 扁平化容差是 0.02 DIP，断言留一点余量。
constexpr float kTolerance = 0.05f;

Path rectPath(Rect bounds, FillRule rule = FillRule::NonZero) {
    jewel::detail::PathBuilder builder;
    builder.addRect(bounds);
    return builder.build(rule);
}

// 顶点是否都在包围盒（外扩容差）之内。
void checkInsideBounds(const Path& path) {
    const Rect bounds = path.bounds();
    for (std::size_t index = 0; index < path.subpathCount(); ++index) {
        for (const Point& point : path.subpath(index)) {
            INFO("subpath " << index << " point " << point.x << "," << point.y);
            CHECK(point.x >= bounds.x - kTolerance);
            CHECK(point.y >= bounds.y - kTolerance);
            CHECK(point.x <= bounds.right() + kTolerance);
            CHECK(point.y <= bounds.bottom() + kTolerance);
        }
    }
}

// 确定性线性同余，避免测试依赖平台随机数实现。
struct Random {
    std::uint32_t state = 0x9E3779B9u;

    float next() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / static_cast<float>(1u << 24);
    }

    float range(float low, float high) { return low + (high - low) * next(); }
};

} // namespace

TEST_CASE("A rect path keeps its bounds and its area", "[path]") {
    const Rect bounds{10.0f, 20.0f, 40.0f, 30.0f};
    const Path path = rectPath(bounds);

    REQUIRE_FALSE(path.isEmpty());
    CHECK(path.bounds() == bounds);
    CHECK(path.subpathCount() == 1);
    CHECK(path.isSubpathClosed(0));
    // 闭合子路径的首尾不重复存储：四个角各一次。
    CHECK(path.subpath(0).size() == 4);

    CHECK(path.contains(Point{30.0f, 35.0f}));
    CHECK_FALSE(path.contains(Point{5.0f, 35.0f}));
    // 中心到最近边 15，内部为负。
    CHECK(path.distance(Point{30.0f, 35.0f}) == Catch::Approx(-15.0f).margin(kTolerance));
    CHECK(path.distance(Point{0.0f, 35.0f}) == Catch::Approx(10.0f).margin(kTolerance));

    // 空构建器得到空路径。
    const Path empty = jewel::detail::PathBuilder{}.build();
    CHECK(empty.isEmpty());
    CHECK(empty.bounds() == Rect{});
    CHECK_FALSE(empty.contains(Point{}));
    CHECK(std::isinf(empty.distance(Point{})));
}

TEST_CASE("Nested subpaths follow the fill rule", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.addRect(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    builder.addRect(Rect{25.0f, 25.0f, 50.0f, 50.0f});
    const Point center{50.0f, 50.0f};

    // 两条同向轮廓：NonZero 下是实心，EvenOdd 下是环。
    const Path filled = builder.build(FillRule::NonZero);
    REQUIRE(filled.subpathCount() == 2);
    CHECK(filled.contains(center));
    CHECK(filled.distance(center) == Catch::Approx(-25.0f).margin(kTolerance));
    // 环带里（两个矩形之间）在两个规则下都是内部。
    CHECK(filled.contains(Point{10.0f, 50.0f}));

    const Path ring = builder.build(FillRule::EvenOdd);
    CHECK_FALSE(ring.contains(center));
    CHECK(ring.distance(center) == Catch::Approx(25.0f).margin(kTolerance));
    CHECK(ring.contains(Point{10.0f, 50.0f}));
    // 同一条路径也能按另一种规则查询，命中测试因此不必重建几何。
    CHECK(ring.contains(center, FillRule::NonZero));
    CHECK_FALSE(filled.contains(center, FillRule::EvenOdd));
}

TEST_CASE("Curve bounds come from the curve, not its control points", "[path]") {
    jewel::detail::PathBuilder builder;
    // 控制点在 y = -100，而曲线在 t = 0.5 处只到 y = -75。
    builder.moveTo(Point{0.0f, 0.0f});
    builder.cubicTo(Point{0.0f, -100.0f}, Point{100.0f, -100.0f}, Point{100.0f, 0.0f});
    const Path path = builder.build();

    const Rect bounds = path.bounds();
    CHECK(bounds.x == Catch::Approx(0.0f).margin(kTolerance));
    CHECK(bounds.right() == Catch::Approx(100.0f).margin(kTolerance));
    // 三次曲线的极值 3/4 处到达控制点的 75%。
    CHECK(bounds.y == Catch::Approx(-75.0f).margin(0.1f));
    CHECK(bounds.bottom() == Catch::Approx(0.0f).margin(kTolerance));
    checkInsideBounds(path);

    // t = 0.5 的曲线点必须真的被扁平化出来。
    const std::span<const Point> points = path.subpath(0);
    REQUIRE(points.size() > 4);
    const bool found = std::any_of(points.begin(), points.end(), [](const Point& point) {
        return std::abs(point.x - 50.0f) < 0.5f && std::abs(point.y + 75.0f) < 0.1f;
    });
    CHECK(found);
    // 曲线越弯，细分越多：远多于一条直线。
    CHECK(points.size() > 8);
}

TEST_CASE("A quadratic converts to the same cubic geometry", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.quadTo(Point{50.0f, 100.0f}, Point{100.0f, 0.0f});
    const Path path = builder.build();

    // 屏幕坐标 y 向下：曲线向下鼓出，中点达到控制点高度的一半。
    CHECK(path.bounds().y == Catch::Approx(0.0f).margin(kTolerance));
    CHECK(path.bounds().bottom() == Catch::Approx(50.0f).margin(0.1f));
    checkInsideBounds(path);
}

TEST_CASE("An ellipse covers pi a b and stays inside its box", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.addEllipse(Rect{0.0f, 0.0f, 100.0f, 60.0f});
    const Path path = builder.build();

    CHECK(path.bounds() == (Rect{0.0f, 0.0f, 100.0f, 60.0f}));
    CHECK(path.isSubpathClosed(0));
    checkInsideBounds(path);

    // 以 0.5 DIP 步长采样：落在内部的点约等于椭圆面积。
    int hits = 0;
    int total = 0;
    for (float y = 0.25f; y < 60.0f; y += 0.5f) {
        for (float x = 0.25f; x < 100.0f; x += 0.5f) {
            ++total;
            if (path.contains(Point{x, y})) {
                ++hits;
            }
        }
    }
    const double expected = static_cast<double>(kPi) * 50.0 * 30.0 / (0.5 * 0.5);
    const double ratio = static_cast<double>(hits) / static_cast<double>(total);
    const double expectedRatio = expected / static_cast<double>(total);
    CHECK(std::abs(ratio - expectedRatio) < 0.005);
}

TEST_CASE("A rounded rect clips its corners", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.addRoundedRect(Rect{0.0f, 0.0f, 100.0f, 40.0f}, CornerRadii::uniform(10.0f));
    const Path path = builder.build();

    CHECK(path.bounds() == (Rect{0.0f, 0.0f, 100.0f, 40.0f}));
    CHECK(path.isSubpathClosed(0));
    checkInsideBounds(path);

    CHECK_FALSE(path.contains(Point{1.0f, 1.0f}));
    CHECK(path.contains(Point{10.0f, 1.0f}));
    CHECK(path.contains(Point{50.0f, 20.0f}));
    CHECK(path.contains(Point{1.0f, 20.0f}));

    // 半径超过一半短边时按比例收缩成胶囊：四角都被切掉。
    jewel::detail::PathBuilder clamped;
    clamped.addRoundedRect(Rect{0.0f, 0.0f, 100.0f, 40.0f}, CornerRadii::uniform(100.0f));
    const Path capsule = clamped.build();
    CHECK_FALSE(capsule.contains(Point{1.0f, 1.0f}));
    CHECK(capsule.contains(Point{50.0f, 20.0f}));
    // 胶囊的上下边距中心 20 DIP：(50, 1) 在内部，离顶边 1 DIP。
    CHECK(capsule.distance(Point{50.0f, 1.0f}) == Catch::Approx(-1.0f).margin(0.1f));
    CHECK(capsule.distance(Point{50.0f, -1.0f}) == Catch::Approx(1.0f).margin(0.1f));
}

TEST_CASE("An arc follows the SVG endpoint parameterization", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.arcTo(Size{3.0f, 3.0f}, 0.0f, false, true, Point{10.0f, 0.0f});
    const Path path = builder.build();

    // 半径 3 放不下弦长 10：按 SVG 规则放大到 5，成为上半圆（y 向下，顺时针）。
    REQUIRE(path.subpathCount() == 1);
    const Rect bounds = path.bounds();
    CHECK(bounds.x == Catch::Approx(0.0f).margin(kTolerance));
    CHECK(bounds.width == Catch::Approx(10.0f).margin(kTolerance));
    CHECK(bounds.y == Catch::Approx(-5.0f).margin(0.05f));
    CHECK(bounds.height == Catch::Approx(5.0f).margin(0.05f));

    // 每个顶点都落在以 (5,0) 为圆心、半径 5 的圆上。
    for (const Point& point : path.subpath(0)) {
        const float dx = point.x - 5.0f;
        const float dy = point.y;
        INFO("point " << point.x << "," << point.y);
        CHECK(std::abs(std::sqrt(dx * dx + dy * dy) - 5.0f) < kTolerance);
    }

    // 反向扫描得到下半圆。
    jewel::detail::PathBuilder mirrored;
    mirrored.moveTo(Point{0.0f, 0.0f});
    mirrored.arcTo(Size{5.0f, 5.0f}, 0.0f, false, false, Point{10.0f, 0.0f});
    const Path lower = mirrored.build();
    CHECK(lower.bounds().y == Catch::Approx(0.0f).margin(kTolerance));
    CHECK(lower.bounds().bottom() == Catch::Approx(5.0f).margin(0.05f));
}

TEST_CASE("Transform scales, mirrors and re-flattens", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.addEllipse(Rect{0.0f, 0.0f, 2.0f, 2.0f});
    const Path unit = builder.build();
    const std::size_t coarse = unit.subpath(0).size();

    // 放大十倍后容差相对变小，细分应该更密而不是把折线一起放大。
    const Path scaled = unit.transformed(Transform2D::scale(10.0f, 10.0f));
    CHECK(scaled.bounds().width == Catch::Approx(20.0f).margin(kTolerance));
    CHECK(scaled.bounds().height == Catch::Approx(20.0f).margin(kTolerance));
    CHECK(scaled.subpath(0).size() > coarse);
    checkInsideBounds(scaled);

    // 镜像把包围盒搬到负半轴，曲线方向翻转但不改变几何量。
    const Path mirrored = unit.transformed(Transform2D::reflection(true, false));
    CHECK(mirrored.bounds().x == Catch::Approx(-2.0f).margin(kTolerance));
    CHECK(mirrored.bounds().width == Catch::Approx(2.0f).margin(kTolerance));
    CHECK(mirrored.subpath(0).size() == Catch::Approx(coarse));

    // 退化变换收缩为空，避免命中测试除以零。
    CHECK(unit.transformed(Transform2D::scale(0.0f, 1.0f)).isEmpty());
}

TEST_CASE("The builder normalizes degenerate input", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.lineTo(Point{0.0f, 0.0f}); // 与当前点重合：丢弃
    builder.lineTo(Point{10.0f, 0.0f});
    builder.close();
    builder.moveTo(Point{50.0f, 50.0f}); // 只有一个点：构建时丢弃
    const Path path = builder.build();

    REQUIRE(path.subpathCount() == 1);
    CHECK(path.subpath(0).size() == 2);
    CHECK(path.isSubpathClosed(0));

    // 第一条命令隐式开始子路径，起点取当前点（构建器的初始位置）。
    jewel::detail::PathBuilder implicit;
    implicit.lineTo(Point{5.0f, 5.0f}).lineTo(Point{10.0f, 5.0f});
    const Path line = implicit.build();
    REQUIRE(line.subpathCount() == 1);
    REQUIRE(line.subpath(0).size() == 3);
    CHECK(line.subpath(0).front() == (Point{0.0f, 0.0f}));
    CHECK(line.subpath(0).back() == (Point{10.0f, 5.0f}));
}

TEST_CASE("Drawing continues from the start after close", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    builder.lineTo(Point{10.0f, 0.0f});
    builder.lineTo(Point{10.0f, 10.0f});
    builder.close();
    builder.lineTo(Point{0.0f, 10.0f});
    const Path path = builder.build();

    REQUIRE(path.subpathCount() == 2);
    CHECK(path.isSubpathClosed(0));
    CHECK_FALSE(path.isSubpathClosed(1));
    // 第二条子路径从闭合子路径的起点开始。
    CHECK(path.subpath(1).front() == (Point{0.0f, 0.0f}));
    CHECK(path.subpath(1).back() == (Point{0.0f, 10.0f}));
    // 越界查询是安全的空结果。
    CHECK(path.subpath(5).empty());
    CHECK_FALSE(path.isSubpathClosed(5));
}

TEST_CASE("Path equality and hash follow the normalized content", "[path]") {
    const Path a = rectPath(Rect{0.0f, 0.0f, 10.0f, 10.0f});
    jewel::detail::PathBuilder same;
    same.addRect(Rect{0.0f, 0.0f, 10.0f, 10.0f});
    const Path b = same.build();
    CHECK(a == b);
    CHECK(a.hash() == b.hash());
    CHECK(a.hash() != 0u);

    // 填充规则参与身份：同一条轮廓按不同规则解读是不同路径。
    const Path evenOdd = rectPath(Rect{0.0f, 0.0f, 10.0f, 10.0f}, FillRule::EvenOdd);
    CHECK(a != evenOdd);
    CHECK(a.hash() != evenOdd.hash());

    jewel::detail::PathBuilder moved;
    moved.addRect(Rect{0.0f, 0.0f, 10.0f, 11.0f});
    CHECK(a != moved.build());

    // 复制共享数据：指针相同、内容相同。
    const Path copy = a;
    CHECK(copy == a);
    CHECK(copy.bounds() == a.bounds());
    // 空路径的哈希是 0。
    CHECK(Path{}.hash() == 0u);
}

TEST_CASE("A path becomes a shape that answers the same geometry", "[path]") {
    jewel::detail::PathBuilder builder;
    builder.addRoundedRect(Rect{0.0f, 0.0f, 80.0f, 40.0f}, CornerRadii::uniform(8.0f));
    const Path path = builder.build();
    const Shape shape = path;

    CHECK(shape.bounds() == path.bounds());
    CHECK(shape.contains(Point{40.0f, 20.0f}) == path.contains(Point{40.0f, 20.0f}));
    CHECK(shape.contains(Point{1.0f, 1.0f}) == path.contains(Point{1.0f, 1.0f}));
    CHECK(shape.distance(Point{40.0f, 20.0f}) ==
          Catch::Approx(path.distance(Point{40.0f, 20.0f})));
    CHECK(shape.transformed(Transform2D::translation({10.0f, 5.0f})).bounds().x ==
          Catch::Approx(10.0f));

    // 任意轮廓没有闭式距离，渲染层按 `Path` 处理：描述里带着同一份扁平几何。
    CHECK(jewel::detail::describeShape(shape).kind ==
          jewel::detail::RenderableShapeKind::Path);
    CHECK(jewel::detail::describeShape(shape).path == path);
    CHECK(shape.toPath() == path);
    // 空路径转成空形状，参与布尔运算时被当作中性元。
    CHECK(Shape{Path{}}.isEmpty());
}

TEST_CASE("Random polygons keep containment and distance in agreement", "[path]") {
    Random random;
    for (int round = 0; round < 8; ++round) {
        // 以原点为中心、半径随机起伏的星形多边形：一类常见的闭合轮廓。
        const int vertices = 5 + round * 2;
        jewel::detail::PathBuilder builder;
        for (int index = 0; index < vertices; ++index) {
            const float angle = 2.0f * kPi * static_cast<float>(index) /
                                static_cast<float>(vertices);
            const float radius = random.range(20.0f, 80.0f);
            const Point point{std::cos(angle) * radius, std::sin(angle) * radius};
            if (index == 0) {
                builder.moveTo(point);
            } else {
                builder.lineTo(point);
            }
        }
        builder.close();
        const Path path = builder.build();
        REQUIRE_FALSE(path.isEmpty());
        checkInsideBounds(path);

        for (int sample = 0; sample < 200; ++sample) {
            const Point point{random.range(-100.0f, 100.0f), random.range(-100.0f, 100.0f)};
            const float distance = path.distance(point);
            // 边界附近两种判定都可能合理，跳过。
            if (std::abs(distance) < 1e-3f) {
                continue;
            }
            INFO("round " << round << " point " << point.x << "," << point.y << " d " << distance);
            CHECK(path.contains(point) == (distance < 0.0f));
        }
    }
}

TEST_CASE("A large path stays cheap to query", "[path]") {
    // 4 000 段折线：包围盒提前返回保证外部查询是常数时间。
    jewel::detail::PathBuilder builder;
    builder.moveTo(Point{0.0f, 0.0f});
    for (int index = 1; index <= 4000; ++index) {
        builder.lineTo(Point{static_cast<float>(index), static_cast<float>(index % 100)});
    }
    const Path path = builder.build();
    REQUIRE(path.subpathCount() == 1);
    CHECK(path.subpath(0).size() == 4001);
    CHECK_FALSE(path.contains(Point{-10.0f, -10.0f}));
    CHECK(path.distance(Point{-10.0f, -10.0f}) > 0.0f);
}
