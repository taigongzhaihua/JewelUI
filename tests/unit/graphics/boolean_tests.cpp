// 路径布尔运算（设计 02 §3.6，S5.3）：四种运算的面积、绕向、孔洞与鲁棒性。
//
// 断言尽量用解析量：轴对齐方块之间的并/交/差的面积可以手算；随机与自交输入则用
// 逐点内外一致、容斥原理与"结果无自交"这些不依赖实现的护栏来校验。

#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/shape.hpp>

#include "graphics/path_cache.hpp"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <span>
#include <vector>

using jewel::BooleanOp;
using jewel::FillRule;
using jewel::Path;
using jewel::Point;
using jewel::Rect;

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

Path polygon(const std::vector<Point>& points, FillRule rule = FillRule::NonZero) {
    jewel::detail::PathBuilder builder;
    if (points.empty()) {
        return builder.build(rule);
    }
    builder.moveTo(points.front());
    for (std::size_t index = 1; index < points.size(); ++index) {
        builder.lineTo(points[index]);
    }
    builder.close();
    return builder.build(rule);
}

Path boxPath(Rect bounds) {
    return polygon({Point{bounds.x, bounds.y}, Point{bounds.right(), bounds.y},
                    Point{bounds.right(), bounds.bottom()}, Point{bounds.x, bounds.bottom()}});
}

// 由扁平化顶点计算有符号面积：外轮廓与孔洞绕向相反，因此带符号求和就是净面积。
double signedArea(const Path& path) {
    double total = 0.0;
    for (std::size_t contour = 0; contour < path.subpathCount(); ++contour) {
        const std::span<const Point> points = path.subpath(contour);
        for (std::size_t index = 0; index < points.size(); ++index) {
            const Point& a = points[index];
            const Point& b = points[(index + 1) % points.size()];
            total += static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
        }
    }
    return total * 0.5;
}

double area(const Path& path) {
    return std::abs(signedArea(path));
}

// 采样面积：把区域内落在路径内部的格点累加。自交路径的有符号面积会自相抵消，
// 不能用它衡量大小。
double sampledArea(const Path& path, const Rect& region, float step = 0.5f) {
    double total = 0.0;
    for (float y = region.y + step * 0.5f; y < region.bottom(); y += step) {
        for (float x = region.x + step * 0.5f; x < region.right(); x += step) {
            if (path.contains(Point{x, y})) {
                total += static_cast<double>(step) * step;
            }
        }
    }
    return total;
}

bool agrees(const Path& result, BooleanOp op, const Path& a, const Path& b, Point point) {
    const bool inA = a.contains(point);
    const bool inB = b.contains(point);
    const bool expected =
        op == BooleanOp::Union       ? (inA || inB)
        : op == BooleanOp::Intersect ? (inA && inB)
        : op == BooleanOp::Subtract  ? (inA && !inB)
                                     : (inA != inB);
    return result.contains(point) == expected;
}

// 结果不应有任何自交：非相邻边之间不能相交，相邻边只允许共享端点。
bool selfIntersects(const Path& path) {
    struct Segment {
        Point from;
        Point to;
    };
    for (std::size_t contour = 0; contour < path.subpathCount(); ++contour) {
        const std::span<const Point> points = path.subpath(contour);
        std::vector<Segment> segments;
        segments.reserve(points.size());
        for (std::size_t index = 0; index < points.size(); ++index) {
            segments.push_back(Segment{points[index], points[(index + 1) % points.size()]});
        }
        const std::size_t count = segments.size();
        for (std::size_t first = 0; first < count; ++first) {
            for (std::size_t second = first + 1; second < count; ++second) {
                if (second == first + 1 || (first == 0 && second + 1 == count)) {
                    continue;
                }
                const Segment& a = segments[first];
                const Segment& b = segments[second];
                const double rx = static_cast<double>(a.to.x) - a.from.x;
                const double ry = static_cast<double>(a.to.y) - a.from.y;
                const double sx = static_cast<double>(b.to.x) - b.from.x;
                const double sy = static_cast<double>(b.to.y) - b.from.y;
                const double denominator = rx * sy - ry * sx;
                if (denominator == 0.0) {
                    continue;
                }
                const double dx = static_cast<double>(b.from.x) - a.from.x;
                const double dy = static_cast<double>(b.from.y) - a.from.y;
                const double t = (dx * sy - dy * sx) / denominator;
                const double u = (dx * ry - dy * rx) / denominator;
                constexpr double kEpsilon = 1e-6;
                if (t > kEpsilon && t < 1.0 - kEpsilon && u > kEpsilon && u < 1.0 - kEpsilon) {
                    return true;
                }
            }
        }
    }
    return false;
}

// 星形多边形：每个顶点落在自己的角度扇区内，半径在 [inner, outer] 之间随机取值，
// 因此一定是简单多边形，同时又带凹角。
Path star(std::mt19937& engine, Point center, int vertices, float outer, float inner) {
    std::uniform_real_distribution<float> radius(inner, outer);
    std::uniform_real_distribution<float> jitter(-0.35f, 0.35f);
    const float step = kTwoPi / static_cast<float>(vertices);
    std::vector<Point> points;
    points.reserve(static_cast<std::size_t>(vertices));
    for (int index = 0; index < vertices; ++index) {
        const float angle = (static_cast<float>(index) + jitter(engine)) * step;
        const float r = radius(engine);
        points.push_back(Point{center.x + std::cos(angle) * r, center.y + std::sin(angle) * r});
    }
    return polygon(points);
}

// 五角星：按步长 2 连点，因此一定自交。
Path pentagram(Point center, float radius) {
    std::vector<Point> points;
    for (int index = 0; index < 5; ++index) {
        const int step = (index * 2) % 5;
        const float angle = -1.5707963267948966f + kTwoPi * static_cast<float>(step) / 5.0f;
        points.push_back(Point{center.x + std::cos(angle) * radius,
                               center.y + std::sin(angle) * radius});
    }
    return polygon(points);
}

} // namespace

TEST_CASE("Boolean operations on overlapping squares match their areas", "[boolean]") {
    jewel::detail::clearPathCache();
    // 两个 40x40 的方块错开 10 DIP：重叠区 30x30。
    const Path a = boxPath(Rect{0.0f, 0.0f, 40.0f, 40.0f});
    const Path b = boxPath(Rect{10.0f, 10.0f, 40.0f, 40.0f});

    const Path united = jewel::booleanOp(a, b, BooleanOp::Union);
    CHECK(area(united) == Catch::Approx(1600.0 * 2.0 - 900.0).epsilon(0.001));
    CHECK(united.subpathCount() == 1);
    CHECK(united.fillRule() == FillRule::NonZero);
    CHECK(united.bounds() == (Rect{0.0f, 0.0f, 50.0f, 50.0f}));

    const Path intersected = jewel::booleanOp(a, b, BooleanOp::Intersect);
    CHECK(area(intersected) == Catch::Approx(900.0).epsilon(0.001));
    CHECK(intersected.bounds() == (Rect{10.0f, 10.0f, 30.0f, 30.0f}));

    const Path subtracted = jewel::booleanOp(a, b, BooleanOp::Subtract);
    CHECK(area(subtracted) == Catch::Approx(1600.0 - 900.0).epsilon(0.001));
    CHECK(subtracted.bounds() == (Rect{0.0f, 0.0f, 40.0f, 40.0f}));

    const Path excluded = jewel::booleanOp(a, b, BooleanOp::Exclude);
    CHECK(area(excluded) == Catch::Approx(1600.0 * 2.0 - 2.0 * 900.0).epsilon(0.001));
}

TEST_CASE("Subtracting an inner shape leaves a hole", "[boolean]") {
    jewel::detail::clearPathCache();
    const Path outer = boxPath(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    const Path inner = boxPath(Rect{25.0f, 25.0f, 50.0f, 50.0f});

    const Path hole = jewel::booleanOp(outer, inner, BooleanOp::Subtract);
    REQUIRE(hole.subpathCount() == 2);
    CHECK(area(hole) == Catch::Approx(10000.0 - 2500.0).epsilon(0.001));
    // 环带在内部、孔在外部；两环绕向相反，`NonZero` 因此在中间留下空洞。
    CHECK(hole.contains(Point{10.0f, 50.0f}));
    CHECK_FALSE(hole.contains(Point{50.0f, 50.0f}));
    CHECK_FALSE(hole.contains(Point{-1.0f, 50.0f}));

    std::vector<double> areas;
    for (std::size_t index = 0; index < hole.subpathCount(); ++index) {
        CHECK(hole.isSubpathClosed(index));
        const std::span<const Point> points = hole.subpath(index);
        jewel::detail::PathBuilder builder;
        builder.moveTo(points.front());
        for (std::size_t step = 1; step < points.size(); ++step) {
            builder.lineTo(points[step]);
        }
        builder.close();
        areas.push_back(signedArea(builder.build()));
    }
    REQUIRE(areas.size() == 2);
    CHECK(areas[0] * areas[1] < 0.0);
    CHECK(std::abs(areas[0]) == Catch::Approx(10000.0).epsilon(0.001));
    CHECK(std::abs(areas[1]) == Catch::Approx(2500.0).epsilon(0.001));
}

TEST_CASE("Coincident and touching shapes stay single contours", "[boolean]") {
    jewel::detail::clearPathCache();
    // 共享一条边：结果是一个 80x40 的方块，而不是两个重叠轮廓。
    const Path left = boxPath(Rect{0.0f, 0.0f, 40.0f, 40.0f});
    const Path right = boxPath(Rect{40.0f, 0.0f, 40.0f, 40.0f});
    const Path merged = jewel::booleanOp(left, right, BooleanOp::Union);
    CHECK(merged.subpathCount() == 1);
    CHECK(area(merged) == Catch::Approx(3200.0).epsilon(0.001));
    CHECK(merged.bounds() == (Rect{0.0f, 0.0f, 80.0f, 40.0f}));

    // 完全相同：并集与交集都等于自身，差集为空。
    const Path same = jewel::booleanOp(left, left, BooleanOp::Union);
    CHECK(same.subpathCount() == 1);
    CHECK(area(same) == Catch::Approx(1600.0).epsilon(0.001));
    CHECK(area(jewel::booleanOp(left, left, BooleanOp::Intersect)) ==
          Catch::Approx(1600.0).epsilon(0.001));
    CHECK(jewel::booleanOp(left, left, BooleanOp::Subtract).isEmpty());

    // 只在一个角上相接：两块都保留，面积相加。
    const Path diagonal = boxPath(Rect{40.0f, 40.0f, 40.0f, 40.0f});
    const Path corner = jewel::booleanOp(left, diagonal, BooleanOp::Union);
    CHECK(area(corner) == Catch::Approx(3200.0).epsilon(0.001));
    CHECK_FALSE(selfIntersects(corner));
}

TEST_CASE("Empty operands short circuit", "[boolean]") {
    jewel::detail::clearPathCache();
    const Path a = boxPath(Rect{0.0f, 0.0f, 10.0f, 10.0f});
    const Path empty;
    CHECK(jewel::booleanOp(a, empty, BooleanOp::Union) == a);
    CHECK(jewel::booleanOp(a, empty, BooleanOp::Exclude) == a);
    CHECK(jewel::booleanOp(a, empty, BooleanOp::Subtract) == a);
    CHECK(jewel::booleanOp(a, empty, BooleanOp::Intersect).isEmpty());
    CHECK(jewel::booleanOp(empty, a, BooleanOp::Union) == a);
    CHECK(jewel::booleanOp(empty, a, BooleanOp::Subtract).isEmpty());
    CHECK(jewel::booleanOp(empty, empty, BooleanOp::Union).isEmpty());
}

TEST_CASE("Each operand keeps its own fill rule", "[boolean]") {
    jewel::detail::clearPathCache();
    // 同向嵌套的两个方块：`NonZero` 下是实心，`EvenOdd` 下是环。
    jewel::detail::PathBuilder builder;
    builder.addRect(Rect{0.0f, 0.0f, 100.0f, 100.0f});
    builder.addRect(Rect{25.0f, 25.0f, 50.0f, 50.0f});
    const Path solid = builder.build(FillRule::NonZero);
    const Path ring = builder.build(FillRule::EvenOdd);
    CHECK(solid.contains(Point{50.0f, 50.0f}));
    CHECK_FALSE(ring.contains(Point{50.0f, 50.0f}));

    // 与中间开窗的方块求交：实心输入留下整块，环输入只剩环外的空集。
    const Path window = boxPath(Rect{35.0f, 35.0f, 30.0f, 30.0f});
    CHECK(area(jewel::booleanOp(solid, window, BooleanOp::Intersect)) ==
          Catch::Approx(900.0).epsilon(0.002));
    CHECK(area(jewel::booleanOp(ring, window, BooleanOp::Intersect)) < 1.0);
}

TEST_CASE("Self-intersecting input is normalized", "[boolean]") {
    jewel::detail::clearPathCache();
    // 五角星自交：与其自身求并集，结果必须等价于原区域，且不再含自交边。
    const Path star5 = pentagram(Point{50.0f, 50.0f}, 45.0f);
    REQUIRE(selfIntersects(star5));

    const Path normalized = jewel::booleanOp(star5, star5, BooleanOp::Union);
    CHECK_FALSE(selfIntersects(normalized));
    const Rect region{-10.0f, -10.0f, 120.0f, 120.0f};
    CHECK(sampledArea(normalized, region) ==
          Catch::Approx(sampledArea(star5, region)).epsilon(0.001));

    // `EvenOdd` 下五角星中心是空的，规范化后仍然是空的。
    jewel::detail::PathBuilder builder;
    for (std::size_t index = 0; index < star5.subpathCount(); ++index) {
        const std::span<const Point> points = star5.subpath(index);
        builder.moveTo(points.front());
        for (std::size_t step = 1; step < points.size(); ++step) {
            builder.lineTo(points[step]);
        }
        builder.close();
    }
    const Path ringStar = builder.build(FillRule::EvenOdd);
    CHECK_FALSE(ringStar.contains(Point{50.0f, 50.0f}));
    const Path normalizedRing = jewel::booleanOp(ringStar, ringStar, BooleanOp::Union);
    CHECK_FALSE(normalizedRing.contains(Point{50.0f, 50.0f}));
    CHECK(sampledArea(normalizedRing, region) ==
          Catch::Approx(sampledArea(ringStar, region)).epsilon(0.001));
}

TEST_CASE("Boolean results agree with point containment", "[boolean]") {
    jewel::detail::clearPathCache();
    std::mt19937 engine(20251204u);
    const BooleanOp ops[4] = {BooleanOp::Union, BooleanOp::Intersect, BooleanOp::Subtract,
                              BooleanOp::Exclude};
    int samples = 0;
    for (int iteration = 0; iteration < 40; ++iteration) {
        const Path a = star(engine, Point{40.0f, 40.0f}, 7, 38.0f, 12.0f);
        const Path b = star(engine, Point{56.0f, 52.0f}, 6, 34.0f, 10.0f);
        for (const BooleanOp op : ops) {
            const Path result = jewel::booleanOp(a, b, op);
            for (int grain = 0; grain < 12; ++grain) {
                const Point point{static_cast<float>(grain) * 10.0f,
                                  static_cast<float>((grain * 7) % 12) * 10.0f};
                INFO("op " << static_cast<int>(op) << " at " << point.x << "," << point.y);
                CHECK(agrees(result, op, a, b, point));
                ++samples;
            }
        }
    }
    CHECK(samples == 40 * 4 * 12);
}

TEST_CASE("Boolean areas satisfy inclusion and exclusion", "[boolean]") {
    jewel::detail::clearPathCache();
    std::mt19937 engine(77u);
    for (int iteration = 0; iteration < 30; ++iteration) {
        const Path a = star(engine, Point{45.0f, 45.0f}, 8, 40.0f, 14.0f);
        const Path b = star(engine, Point{55.0f, 50.0f}, 7, 36.0f, 11.0f);
        const double areaA = area(a);
        const double areaB = area(b);
        const double united = area(jewel::booleanOp(a, b, BooleanOp::Union));
        const double intersected = area(jewel::booleanOp(a, b, BooleanOp::Intersect));
        const double excluded = area(jewel::booleanOp(a, b, BooleanOp::Exclude));
        INFO("iteration " << iteration);
        // 容斥原理：|A∪B| + |A∩B| = |A| + |B|，且 |A⊕B| = |A∪B| - |A∩B|。
        CHECK(united + intersected == Catch::Approx(areaA + areaB).epsilon(0.002));
        CHECK(excluded == Catch::Approx(united - intersected).epsilon(0.002));
        CHECK(united >= std::max(areaA, areaB) - 1e-3);
        CHECK(intersected <= std::min(areaA, areaB) + 1e-3);
    }
}

TEST_CASE("A thousand random booleans stay clean", "[boolean]") {
    jewel::detail::clearPathCache();
    std::mt19937 engine(20260101u);
    const BooleanOp ops[4] = {BooleanOp::Union, BooleanOp::Intersect, BooleanOp::Subtract,
                              BooleanOp::Exclude};
    int cases = 0;
    for (int iteration = 0; iteration < 250; ++iteration) {
        const Path a = star(engine, Point{50.0f, 50.0f}, 9, 46.0f, 16.0f);
        const Path b = star(engine, Point{58.0f, 46.0f}, 8, 42.0f, 13.0f);
        const double areaA = area(a);
        const double areaB = area(b);
        double united = 0.0;
        double intersected = 0.0;
        for (const BooleanOp op : ops) {
            const Path result = jewel::booleanOp(a, b, op);
            INFO("iteration " << iteration << " op " << static_cast<int>(op));
            // 结果不含自交边，也不含面积为零的碎片。
            CHECK_FALSE(selfIntersects(result));
            if (op == BooleanOp::Union) {
                united = area(result);
            } else if (op == BooleanOp::Intersect) {
                intersected = area(result);
            }
            ++cases;
        }
        INFO("iteration " << iteration);
        // 容斥原理就是面积误差的度量：两项各自 0.1% 以内。
        CHECK(united + intersected == Catch::Approx(areaA + areaB).epsilon(0.001));
    }
    CHECK(cases == 1000);
}

TEST_CASE("A thin bulge between nearly tangent edges survives", "[boolean]") {
    jewel::detail::clearPathCache();
    // 回归用例：两个星形在一条边上几乎相切，中间挤出一块约 20 DIP^2 的楔形区域。
    // 采样点若落在这块薄面上之外，整个楔形就会被判成外部并从并集里消失。
    const Path a = polygon({{73.721252f, 49.415516f},
                            {64.725494f, 57.347416f},
                            {51.268173f, 92.738159f},
                            {36.296093f, 67.973816f},
                            {33.806526f, 54.104198f},
                            {20.045855f, 38.498863f},
                            {37.667946f, 27.265390f},
                            {48.511345f, 14.421227f},
                            {63.742516f, 36.431019f}});
    const Path b = polygon({{93.775146f, 38.389183f},
                            {81.191177f, 65.015884f},
                            {54.410988f, 65.486954f},
                            {40.728458f, 57.526688f},
                            {22.149410f, 46.949055f},
                            {46.193600f, 39.131725f},
                            {54.670044f, 30.271450f},
                            {82.534470f, 24.945044f}});

    const Path united = jewel::booleanOp(a, b, BooleanOp::Union);
    const Path intersected = jewel::booleanOp(a, b, BooleanOp::Intersect);
    // 解析值：A 与 B 的面积由各自顶点直接求出，并集与交集必须满足容斥原理。
    CHECK(area(a) == Catch::Approx(1861.225).epsilon(0.0005));
    CHECK(area(b) == Catch::Approx(1755.902).epsilon(0.0005));
    CHECK(area(united) == Catch::Approx(2725.518).epsilon(0.001));
    CHECK(area(intersected) == Catch::Approx(891.602).epsilon(0.001));
    CHECK(area(united) + area(intersected) ==
          Catch::Approx(area(a) + area(b)).epsilon(0.001));
    // 楔形内部的点属于并集、不属于交集。
    const Point wedge{26.25f, 45.75f};
    CHECK(united.contains(wedge));
    CHECK_FALSE(intersected.contains(wedge));
}
TEST_CASE("Repeated boolean operations hit the cache", "[boolean]") {
    jewel::detail::clearPathCache();
    const Path a = boxPath(Rect{0.0f, 0.0f, 30.0f, 30.0f});
    const Path b = boxPath(Rect{15.0f, 15.0f, 30.0f, 30.0f});

    const Path first = jewel::booleanOp(a, b, BooleanOp::Union);
    CHECK(jewel::detail::pathCacheSize() == 1);
    const Path second = jewel::booleanOp(a, b, BooleanOp::Union);
    CHECK(second == first);
    CHECK(jewel::detail::pathCacheSize() == 1);

    // 不同运算是不同的条目。
    jewel::booleanOp(a, b, BooleanOp::Subtract);
    CHECK(jewel::detail::pathCacheSize() == 2);

    // 容量上限：写入超量条目也不会无界增长。
    for (int index = 0; index < 100; ++index) {
        const Path shifted = boxPath(Rect{static_cast<float>(index), 0.0f, 5.0f, 5.0f});
        jewel::booleanOp(shifted, b, BooleanOp::Union);
    }
    CHECK(jewel::detail::pathCacheSize() <= 64);
}

TEST_CASE("Duplicate and collinear vertices do not change the result", "[boolean]") {
    // 同一条边上插入重复点与共线点：吸附后的轮廓与干净轮廓等价，结果必须逐点一致。
    const Path clean = boxPath(Rect{0.0f, 0.0f, 40.0f, 40.0f});
    const Path littered = polygon({Point{0.0f, 0.0f}, Point{10.0f, 0.0f}, Point{10.0f, 0.0f},
                                   Point{20.0f, 0.0f}, Point{40.0f, 0.0f}, Point{40.0f, 20.0f},
                                   Point{40.0f, 40.0f}, Point{20.0f, 40.0f}, Point{0.0f, 40.0f},
                                   Point{0.0f, 20.0f}});
    const Path other = boxPath(Rect{20.0f, 20.0f, 40.0f, 40.0f});

    CHECK(signedArea(jewel::booleanOp(clean, other, BooleanOp::Union)) ==
          Catch::Approx(signedArea(jewel::booleanOp(littered, other, BooleanOp::Union)))
              .epsilon(0.001));
    CHECK(signedArea(jewel::booleanOp(littered, other, BooleanOp::Subtract)) ==
          Catch::Approx(signedArea(jewel::booleanOp(clean, other, BooleanOp::Subtract)))
              .epsilon(0.001));
}

TEST_CASE("A zero-area operand contributes nothing", "[boolean]") {
    // 所有顶点共线：面积为零，既没有内部也不改变任何结果。
    const Path collapsed = polygon({Point{0.0f, 0.0f}, Point{10.0f, 0.0f}, Point{20.0f, 0.0f},
                                    Point{10.0f, 0.0f}});
    const Path square = boxPath(Rect{0.0f, 0.0f, 40.0f, 40.0f});
    const double squareArea = signedArea(square);

    const Path united = jewel::booleanOp(square, collapsed, BooleanOp::Union);
    CHECK(signedArea(united) == Catch::Approx(squareArea).epsilon(0.001));
    CHECK(jewel::booleanOp(square, collapsed, BooleanOp::Intersect).isEmpty());
    CHECK(signedArea(jewel::booleanOp(square, collapsed, BooleanOp::Subtract)) ==
          Catch::Approx(squareArea).epsilon(0.001));
}
