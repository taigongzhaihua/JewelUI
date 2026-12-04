// 布尔运算的预算检查。时间断言只在 release 构建中生效并放宽；debug 构建只打印耗时。
//
// 采样点是"简单但不规整的多边形"：星形扇区保证不自交，凹角与随机半径保证每次运算
// 都要真的求交，而不是空跑包围盒。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <vector>

#include "graphics/path_cache.hpp"

namespace {

using jewel::BooleanOp;
using jewel::Path;
using jewel::Point;

constexpr float kTwoPi = 6.28318530717958647692f;

Path star(std::mt19937& engine, Point center, int vertices, float outer, float inner) {
    std::uniform_real_distribution<float> radius(inner, outer);
    std::uniform_real_distribution<float> jitter(-0.35f, 0.35f);
    const float step = kTwoPi / static_cast<float>(vertices);
    jewel::detail::PathBuilder builder;
    for (int index = 0; index < vertices; ++index) {
        const float angle = (static_cast<float>(index) + jitter(engine)) * step;
        const float r = radius(engine);
        const Point point{center.x + std::cos(angle) * r, center.y + std::sin(angle) * r};
        if (index == 0) {
            builder.moveTo(point);
        } else {
            builder.lineTo(point);
        }
    }
    builder.close();
    return builder.build();
}

// 一对相交的星形，顶点数与半径接近：布尔运算在这里最费时。
struct Pair {
    Path a;
    Path b;
};

Pair pairOf(int vertices) {
    std::mt19937 engine(20240607u);
    Pair pair;
    pair.a = star(engine, Point{0.0f, 0.0f}, vertices, 90.0f, 40.0f);
    pair.b = star(engine, Point{45.0f, 20.0f}, vertices, 90.0f, 40.0f);
    return pair;
}

double meanMilliseconds(const Pair& pair, BooleanOp op, int iterations) {
    const auto start = std::chrono::steady_clock::now();
    for (int iteration = 0; iteration < iterations; ++iteration) {
        // 每次清缓存，测的才是真实运算成本而不是命中率。
        jewel::detail::clearPathCache();
        const Path result = jewel::booleanOp(pair.a, pair.b, op);
        if (result.isEmpty()) {
            return -1.0;
        }
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start);
    return elapsed.count() / iterations;
}

} // namespace

TEST_CASE("Boolean cost grows with vertex count", "[perf][boolean]") {
    // 只打印标度：这是给"图标 / 徽标级几何"选尺寸用的参考表，不做时间断言。
    for (int vertices : {64, 128, 256, 512}) {
        const Pair pair = pairOf(vertices);
        const double unionMs = meanMilliseconds(pair, BooleanOp::Union, 1);
        INFO(vertices << " vertices: " << unionMs << " ms");
        REQUIRE(unionMs > 0.0);
    }
}

TEST_CASE("A UI-scale boolean stays inside one frame", "[perf][boolean]") {
    // 128 顶点是图标与徽标的典型规模：一次冷运算必须能在一帧内完成。
    const Pair pair = pairOf(128);

    const double unionMs = meanMilliseconds(pair, BooleanOp::Union, 5);
    INFO("union of 2x128 vertices: " << unionMs << " ms");
    REQUIRE(unionMs > 0.0);

    const double subtractMs = meanMilliseconds(pair, BooleanOp::Subtract, 5);
    INFO("subtract of 2x128 vertices: " << subtractMs << " ms");
    REQUIRE(subtractMs > 0.0);

    // debug 构建带着迭代器调试与末内联，只做宽松上限；release 才是帧预算。
#if defined(NDEBUG)
    CHECK(unionMs < 6.0);
    CHECK(subtractMs < 6.0);
#else
    CHECK(unionMs < 120.0);
    CHECK(subtractMs < 120.0);
#endif
}

TEST_CASE("A thousand-vertex boolean stays bounded", "[perf][boolean]") {
    // 千级顶点不是 UI 几何的常态：这里只守住"不会卡死"，并记录真实成本。
    const Pair pair = pairOf(1000);

    const double unionMs = meanMilliseconds(pair, BooleanOp::Union, 1);
    INFO("union of 2x1000 vertices: " << unionMs << " ms");
    REQUIRE(unionMs > 0.0);

#if defined(NDEBUG)
    CHECK(unionMs < 600.0);
#else
    CHECK(unionMs < 4000.0);
#endif
}

TEST_CASE("Repeated identical booleans are served from the cache", "[perf][boolean]") {
    const Pair pair = pairOf(200);

    const auto start = std::chrono::steady_clock::now();
    constexpr int kIterations = 200;
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        const Path result = jewel::booleanOp(pair.a, pair.b, BooleanOp::Intersect);
        REQUIRE_FALSE(result.isEmpty());
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start);
    const double perCall = elapsed.count() / kIterations;

    INFO("cached intersect of 2x200 vertices: " << perCall << " ms");
    // 命中缓存时只剩内容比较：200 顶点的比较远低于重新运算。
#if defined(NDEBUG)
    CHECK(perCall < 0.5);
#else
    CHECK(perCall < 5.0);
#endif
}
