// 命中测试的预算检查。时间断言只在 release 构建中生效；debug 构建只打印耗时。
//
// 目的不是刷分，而是回答一个问题：指针移动时逐控件做精确命中，是否需要额外建立
// 空间加速结构。结论记录在计划 S5.5 的状态里。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/shape_hit.hpp>

#include <chrono>
#include <cmath>
#include <random>
#include <vector>

namespace {

using jewel::HitPart;
using jewel::Path;
using jewel::Point;
using jewel::Shape;

constexpr float kTwoPi = 6.28318530717958647692f;

// 千级顶点的星形：每帧被指针扫描的"最坏形状"。
Shape denseStar(int vertices) {
    std::mt19937 engine(20240607u);
    std::uniform_real_distribution<float> radius(40.0f, 90.0f);
    const float step = kTwoPi / static_cast<float>(vertices);
    jewel::detail::PathBuilder builder;
    for (int index = 0; index < vertices; ++index) {
        const float angle = static_cast<float>(index) * step;
        const float r = radius(engine);
        const Point point{std::cos(angle) * r, std::sin(angle) * r};
        if (index == 0) {
            builder.moveTo(point);
        } else {
            builder.lineTo(point);
        }
    }
    builder.close();
    return static_cast<Shape>(builder.build());
}

} // namespace

TEST_CASE("Pointer-scale shape hittest stays cheap", "[perf][hit]") {
    const Shape shape = denseStar(1000);
    REQUIRE_FALSE(shape.isEmpty());

    // 指针在形状的一小块区域内移动：大部分查询落在填充区，少数落在外面。
    constexpr int kQueries = 20000;
    std::mt19937 engine(7u);
    std::uniform_real_distribution<float> offset(-100.0f, 100.0f);
    std::vector<Point> points;
    points.reserve(kQueries);
    for (int index = 0; index < kQueries; ++index) {
        points.push_back(Point{offset(engine), offset(engine)});
    }

    // 预热：让缓存与分支预测稳定。
    for (int index = 0; index < 100; ++index) {
        (void)jewel::hitTestShape(shape, points[static_cast<std::size_t>(index)], 4.0f);
    }

    const auto start = std::chrono::steady_clock::now();
    int hits = 0;
    for (int index = 0; index < kQueries; ++index) {
        if (jewel::hitTestShape(shape, points[static_cast<std::size_t>(index)], 4.0f) !=
            HitPart::None) {
            ++hits;
        }
    }
    const auto elapsed = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - start);
    const double perQuery = elapsed.count() / kQueries;

    INFO("hittest 1000-vertex shape: " << perQuery << " us per query, hits " << hits);
    REQUIRE(hits > 0);

    // 一次指针移动可能扫过几十个控件。千级顶点是最坏情况，release 实测约 27 µs；
    // 图标级几何（≤128 顶点）约 4 µs。预算按"最坏情况仍留在一帧内"给定。
#if defined(NDEBUG)
    CHECK(perQuery < 40.0);
#else
    CHECK(perQuery < 250.0);
#endif
}
