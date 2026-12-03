// 场景构建器的预算检查。它断言两件会悄悄退化的事：真实列表需要多少次绘制调用，
// 以及扁平化需要多长时间。时间断言只在 release 构建中生效；debug 构建只打印耗时。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <render/api/scene_builder.hpp>

#include <chrono>
#include <string>

namespace {

using jewel::BoxShape;
using jewel::Color;
using jewel::CornerRadii;
using jewel::GradientStop;
using jewel::LinearGradientBrush;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::Transform2D;
using jewel::render::buildScene;
using jewel::render::BuiltScene;
using jewel::render::SceneSnapshot;
using jewel::render::ShapeItem;

const Color kWhite = Color::fromHex(0xFFFFFF);

Shape roundedBox(float size, float radius) {
    BoxShape box;
    box.size = {size, size};
    box.corners = CornerRadii::uniform(radius);
    return static_cast<Shape>(box);
}

// 两种共 2000 个条目，按显示列表的方式排布：先铺面板层，再在上面叠强调色层。
// 显示列表就绪后 UI 层会按这种方式发布条目（按通道分组），因此这正是批处理
// 预算必须应对的形态。
SceneSnapshot realisticScene(int count) {
    SceneSnapshot scene;
    scene.viewport = {1920.0f, 1080.0f};
    scene.dpiScale = 1.0f;
    scene.items.reserve(static_cast<std::size_t>(count) * 2u);

    LinearGradientBrush header;
    header.start = {0.0f, 0.0f};
    header.end = {1.0f, 0.0f};
    header.stops = {GradientStop{0.0f, Color::fromHex(0x3366CC)},
                    GradientStop{1.0f, Color::fromHex(0xCC6633)}};

    const auto position = [](int index) {
        const int column = index % 4;
        const int row = index / 4;
        return Transform2D::translation({24.0f + static_cast<float>(column) * 460.0f,
                                         24.0f + static_cast<float>(row % 12) * 86.0f});
    };

    for (int index = 0; index < count; ++index) {
        ShapeItem panel;
        panel.shape = roundedBox(440.0f, 12.0f);
        panel.brush = SolidBrush{kWhite};
        panel.transform = position(index);
        scene.items.push_back(panel);
    }
    for (int index = 0; index < count; ++index) {
        ShapeItem accent;
        accent.shape = roundedBox(16.0f, 8.0f);
        accent.brush = header;
        accent.transform = position(index).then(Transform2D::translation({16.0f, 16.0f}));
        scene.items.push_back(accent);
    }
    return scene;
}

} // namespace

TEST_CASE("A realistic layer list batches into a handful of draw calls", "[perf][batch]") {
    const SceneSnapshot scene = realisticScene(1000);
    const BuiltScene built = buildScene(scene);

    REQUIRE(built.stats.submitted == 2000);
    REQUIRE(built.stats.drawn == 2000);
    CHECK(built.instances.size() == 2000);
    // 面板成一个批次，强调色成另一个：批次数量跟随通道数，而不是条目数。
    CHECK(built.batches.size() == 2);
    CHECK(built.batches[0].key.materialKind == jewel::render::MaterialKind::Solid);
    CHECK(built.batches[0].instanceCount == 1000);
    CHECK(built.batches[1].key.materialKind == jewel::render::MaterialKind::Linear);
    CHECK(built.batches[1].firstInstance == 1000);
    CHECK(built.batches[1].instanceCount == 1000);
    CHECK(built.stats.dropped == 0);
}

TEST_CASE("Interleaved kinds keep painter order instead of sorting", "[perf][batch]") {
    SceneSnapshot scene = realisticScene(500);
    const BuiltScene built = buildScene(scene);

    REQUIRE(built.instances.size() == 1000);
    CHECK(built.batches.size() == 2);
    // 第一个实例仍是最先提交的面板，最后一个是最后提交的强调色：没有为了减少
    // 绘制调用而重排。
    CHECK(built.instances.front().localBounds[2] == 440.0f);
    CHECK(built.instances.back().localBounds[2] == 16.0f);

    // 交替的类型必须拆分批次，而不是重排。
    SceneSnapshot alternating;
    alternating.viewport = scene.viewport;
    for (int index = 0; index < 200; ++index) {
        alternating.items.push_back(scene.items[static_cast<std::size_t>(index)]);
        alternating.items.push_back(scene.items[static_cast<std::size_t>(500 + index)]);
    }
    const BuiltScene split = buildScene(alternating);
    CHECK(split.instances.size() == 400);
    CHECK(split.batches.size() == 400);
}

TEST_CASE("Adjacent items with the same key merge into one draw", "[perf][batch]") {
    SceneSnapshot scene;
    scene.viewport = {1920.0f, 1080.0f};
    for (int index = 0; index < 1000; ++index) {
        ShapeItem item;
        item.shape = roundedBox(40.0f, 4.0f);
        item.brush = SolidBrush{kWhite};
        item.transform = Transform2D::translation(
            {static_cast<float>(index % 40) * 42.0f, static_cast<float>(index / 40) * 42.0f});
        scene.items.push_back(item);
    }

    const BuiltScene built = buildScene(scene);
    CHECK(built.stats.drawn == 1000);
    CHECK(built.batches.size() == 1);
    CHECK(built.batches.front().instanceCount == 1000);
}

TEST_CASE("Building a thousand instances stays fast", "[perf][timing]") {
    const SceneSnapshot scene = realisticScene(1000);

    // 先预热，避免首次分配主导测量结果。
    (void)buildScene(scene);

    const auto start = std::chrono::steady_clock::now();
    constexpr int kIterations = 10;
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        const BuiltScene built = buildScene(scene);
        REQUIRE(built.instances.size() == 2000);
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start);
    const double perBuild = elapsed.count() / kIterations;

    INFO("buildScene for 2000 instances: " << perBuild << " ms");
    // 16.6 ms 是 60 Hz 下的一帧；构建绝不能成为瓶颈。
#if defined(NDEBUG)
    CHECK(perBuild < 16.0);
#else
    CHECK(perBuild < 120.0);
#endif
}
