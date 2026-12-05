// 效果路径的帧时间预算（设计 03 §7.4、M5-S6.4）：4K 离屏目标上画一整屏内容，
// 分别测"有玻璃面板"和"没有玻璃面板"两种场景。前者包含背景捕获、半分辨率高斯与
// 合成，后者是同一份内容的参考基线——两者的差就是模糊画刷的代价。
//
// 时间断言只在 release 构建中生效；debug 构建只打印耗时（离屏路径同步提交，
// 所以测量值包含 GPU 执行时间）。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <render/api/render_device.hpp>
#include <render/api/scene.hpp>

#include <chrono>
#include <string>

#include "support/golden_fixture.hpp"

namespace {

using jewel::Color;
using jewel::CornerRadii;
using jewel::Rect;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::render::SceneLayer;
using jewel::render::SceneSnapshot;

constexpr std::uint32_t kWidth = 3840;
constexpr std::uint32_t kHeight = 2160;

// 一整屏普通内容：铺底 + `count` 个圆角方块，模拟真实界面里的卡片与图标。
void addContent(SceneSnapshot& scene, int count) {
    scene.items.push_back(jewel::golden::item(
        jewel::golden::box(Rect{0.0f, 0.0f, static_cast<float>(kWidth),
                                static_cast<float>(kHeight)}),
        SolidBrush{Color{0.05f, 0.07f, 0.14f, 1.0f}}));
    const Color palette[3] = {Color::fromHex(0xFF7C5CFF), Color::fromHex(0xFF35C4A0),
                              Color::fromHex(0xFFFFB347)};
    for (int index = 0; index < count; ++index) {
        const float x = 24.0f + static_cast<float>(index % 40) * 95.0f;
        const float y = 24.0f + static_cast<float>(index / 40) * 66.0f;
        scene.items.push_back(jewel::golden::item(jewel::golden::box(Rect{x, y, 72.0f, 44.0f}, 10.0f),
                                                  SolidBrush{palette[index % 3]}));
    }
}

// 在内容最后追加一块玻璃面板：背景模糊组，亚克力额外带一条 tint 与噪点。
void addGlass(SceneSnapshot& scene, const Rect& area, float blurRadius, float noiseOpacity) {
    SceneLayer layer;
    layer.parent = SceneLayer::kRootLayer;
    layer.firstItem = static_cast<std::uint32_t>(scene.items.size());
    layer.backdropBlurRadius = blurRadius;
    layer.noiseOpacity = noiseOpacity;
    layer.clip = area;
    layer.clipShape = jewel::golden::box(area, 28.0f);
    if (noiseOpacity > 0.0f) {
        scene.items.push_back(
            jewel::golden::item(jewel::golden::box(area, 28.0f),
                                SolidBrush{Color{0.92f, 0.95f, 1.0f, 0.22f}}));
        layer.itemCount = 1;
    }
    scene.layers.push_back(layer);
}

SceneSnapshot scene(bool withGlass) {
    SceneSnapshot snapshot;
    snapshot.viewport = {static_cast<float>(kWidth), static_cast<float>(kHeight)};
    snapshot.dpiScale = 1.0f;
    snapshot.clearColor = {0.02f, 0.03f, 0.06f, 1.0f};
    addContent(snapshot, 1600);
    if (withGlass) {
        addGlass(snapshot, Rect{320.0f, 260.0f, 1200.0f, 760.0f}, 30.0f, 0.0f);
        addGlass(snapshot, Rect{2000.0f, 260.0f, 1200.0f, 760.0f}, 40.0f, 0.06f);
    }
    return snapshot;
}

// 只有铺底那一块全屏四边形：用来把"全屏填充/清屏"的固定成本从条目成本里分出来。
SceneSnapshot backgroundOnly() {
    SceneSnapshot snapshot;
    snapshot.viewport = {static_cast<float>(kWidth), static_cast<float>(kHeight)};
    snapshot.dpiScale = 1.0f;
    snapshot.clearColor = {0.02f, 0.03f, 0.06f, 1.0f};
    snapshot.items.push_back(jewel::golden::item(
        jewel::golden::box(Rect{0.0f, 0.0f, static_cast<float>(kWidth),
                                static_cast<float>(kHeight)}),
        SolidBrush{Color{0.05f, 0.07f, 0.14f, 1.0f}}));
    return snapshot;
}

// 连续编码 `frames` 帧并取平均耗时；首帧包含管线与纹理分配，先跑一帧预热。
double frameMilliseconds(jewel::render::IRenderDevice& device,
                        jewel::render::IOffscreenTarget& target,
                        const SceneSnapshot& snapshot) {
    REQUIRE(device.encodeOffscreen(target, snapshot));
    REQUIRE(device.waitIdle());

    constexpr int kFrames = 40;
    const auto start = std::chrono::steady_clock::now();
    for (int frame = 0; frame < kFrames; ++frame) {
        REQUIRE(device.encodeOffscreen(target, snapshot));
    }
    REQUIRE(device.waitIdle());
    const double elapsed =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
            .count();
    return elapsed / static_cast<double>(kFrames);
}

std::unique_ptr<jewel::render::IOffscreenTarget> createTarget(jewel::render::IRenderDevice& device) {
    jewel::render::OffscreenDesc desc;
    desc.width = kWidth;
    desc.height = kHeight;
    auto created = device.createOffscreenTarget(desc);
    REQUIRE(created.hasValue());
    return std::move(created).value();
}

} // namespace

TEST_CASE("A 4K background-only frame sets the fixed cost", "[perf][timing]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }
    auto target = createTarget(*fixture.device);
    const SceneSnapshot snapshot = backgroundOnly();
    const double milliseconds = frameMilliseconds(*fixture.device, *target, snapshot);
    WARN("4K background-only frame: " << milliseconds << " ms");
}

TEST_CASE("A 4K frame of plain content is the reference cost", "[perf][timing]") {    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }
    auto target = createTarget(*fixture.device);
    const SceneSnapshot snapshot = scene(false);
    const double milliseconds = frameMilliseconds(*fixture.device, *target, snapshot);
    WARN("4K plain frame: " << milliseconds << " ms");
#if defined(NDEBUG)
    // 实测约 2.3 ms；留一倍余量吸收机器差异，同时挡住整屏级别的回退。
    CHECK(milliseconds < 6.0);
#endif
}

TEST_CASE("A 4K frame with two glass panels stays inside the blur budget", "[perf][timing]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }
    auto target = createTarget(*fixture.device);
    const SceneSnapshot snapshot = scene(true);
    const double milliseconds = frameMilliseconds(*fixture.device, *target, snapshot);
    WARN("4K glass frame: " << milliseconds << " ms");
#if defined(NDEBUG)
    // 实测 6.0–10.6 ms（两块面板共占全屏 27%，GPU 频率波动带来 ±40% 抖动）。
    // 预算留到 14 ms：挡住"退回整屏全分辨率模糊"这类回退，又不至于因抖动误报。
    CHECK(milliseconds < 14.0);
#endif
}
