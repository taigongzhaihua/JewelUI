// 增量重绘的像素级预言机：同一份内容，一次只重画脏区、一次整屏重绘，两次的
// 目标必须逐像素相同。少了这条检查，"只重画脏区"很容易留下残影而无人察觉。

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/render_service.hpp"
#include "ui/scene_builder.hpp"

#include <cstddef>
#include <vector>

namespace {

using namespace jewel::golden;

using jewel::Rect;

const Color kBlack = Color::fromHex(0x000000);
const Color kWhite = Color::fromHex(0xFFFFFF);
const Color kAccent = Color::fromHex(0x3366CC);

// 与 `Fixture::render()` 相同的目标参数，但由调用方保留目标，好在两帧之间增量更新。
jewel::render::SceneSnapshot snapshot(const std::vector<ShapeItem>& items, bool entireTarget,
                               const std::vector<Rect>& damage) {
    jewel::render::SceneSnapshot scene;
    scene.viewport = {static_cast<float>(kTargetSize), static_cast<float>(kTargetSize)};
    scene.dpiScale = 1.0f;
    scene.clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
    for (const ShapeItem& shape : items) {
        scene.items.push_back(shape);
    }
    scene.damage.entireTarget = entireTarget;
    if (!entireTarget) {
        for (const Rect& rect : damage) {
            scene.damage.add(rect);
        }
    }
    return scene;
}

Image readTarget(jewel::render::IOffscreenTarget& target) {
    Image image;
    image.width = target.width();
    image.height = target.height();
    image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4u);
    REQUIRE(target.readPixels(image.pixels));
    return image;
}

// 逐像素统计差异，失败时只报数量，避免把两整幅像素打进日志。
std::size_t countDifferingPixels(const Image& lhs, const Image& rhs) {
    REQUIRE(lhs.pixels.size() == rhs.pixels.size());
    std::size_t differing = 0;
    for (std::size_t index = 0; index + 3 < lhs.pixels.size(); index += 4u) {
        if (lhs.pixels[index] != rhs.pixels[index] ||
            lhs.pixels[index + 1] != rhs.pixels[index + 1] ||
            lhs.pixels[index + 2] != rhs.pixels[index + 2] ||
            lhs.pixels[index + 3] != rhs.pixels[index + 3]) {
            ++differing;
        }
    }
    return differing;
}

} // namespace

TEST_CASE("Moving a child repaints only its two footprints over a full background",
          "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        SKIP("Vulkan device unavailable");
    }
    jewel::Dispatcher dispatcher;
    jewel::test::StackPanel root(dispatcher);
    jewel::detail::SceneBuildOptions options;
    options.viewport = {128.0f, 128.0f};
    options.incrementalDamage = true;
    using jewel::test::PaintProbe;
    jewel::Ref<PaintProbe> child(new PaintProbe(dispatcher, jewel::Size{16.0f, 16.0f},
                                                SolidBrush{kAccent}));
    root.add(jewel::Ref<PaintProbe>(new PaintProbe(dispatcher, options.viewport)));
    root.add(child);
    jewel::detail::arrangeWidget(root, {0.0f, 0.0f, 128.0f, 128.0f});
    jewel::detail::arrangeWidget(*child, {8.0f, 8.0f, 16.0f, 16.0f});
    jewel::detail::SceneComposer composer;
    jewel::detail::SurfaceFrame frame;
    auto target = g.device->createOffscreenTarget({kTargetSize, kTargetSize});
    REQUIRE(target);
    frame.accept(composer.build(root, options));
    REQUIRE(g.device->encodeOffscreen(**target, frame.prepare({}, options.viewport, 1.0f)));
    frame.finish(true);
    jewel::detail::arrangeWidget(*child, {98.0f, 98.0f, 16.0f, 16.0f});
    frame.accept(composer.build(root, options));
    const auto moved = frame.prepare({}, options.viewport, 1.0f);
    REQUIRE(g.device->encodeOffscreen(**target, moved));
    REQUIRE(g.device->lastPass().partial);
    CHECK(g.device->lastPass().passes == 2);
    const Image actual = readTarget(**target);
    options.incrementalDamage = false;
    jewel::detail::SceneComposer fresh;
    REQUIRE(g.device->encodeOffscreen(**target, fresh.build(root, options)));
    CHECK(countDifferingPixels(actual, readTarget(**target)) == 0);
}

TEST_CASE("Coalesced window damage clears a skipped frame without losing the latest edit",
          "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        SKIP("Vulkan device unavailable");
    }
    const Rect left{8.0f, 8.0f, 16.0f, 16.0f};
    const Rect right{98.0f, 98.0f, 16.0f, 16.0f};
    const auto a = snapshot({item(box(left), SolidBrush{kWhite}),
                             item(box(right), SolidBrush{kWhite})}, true, {});
    auto b = snapshot({item(box(right), SolidBrush{kWhite})}, false, {left});
    const auto c = snapshot({item(box(right), SolidBrush{kAccent})}, false, {right});
    jewel::render::OffscreenDesc desc{kTargetSize, kTargetSize};
    auto target = g.device->createOffscreenTarget(desc);
    REQUIRE(target);
    jewel::detail::SurfaceFrame frame;
    frame.accept(a);
    REQUIRE(g.device->encodeOffscreen(**target, frame.prepare(a.clearColor, a.viewport, 1.0f)));
    frame.finish(true);
    jewel::detail::coalesceScene(b, c);
    frame.accept(std::move(b));
    const auto merged = frame.prepare(c.clearColor, c.viewport, 1.0f);
    REQUIRE(g.device->encodeOffscreen(**target, merged));
    REQUIRE(g.device->lastPass().partial);
    CHECK(g.device->lastPass().passes == 2);
    const Image actual = readTarget(**target);
    auto reference = c;
    reference.damage.clear();
    REQUIRE(g.device->encodeOffscreen(**target, reference));
    CHECK(countDifferingPixels(actual, readTarget(**target)) == 0);
}

TEST_CASE("An incremental repaint matches a full repaint", "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 整屏背景 + 两个方块：改其中一个时，脏区只覆盖它，背景的其余部分必须原样保留。
    const std::vector<ShapeItem> base{
        item(box({0.0f, 0.0f, 128.0f, 128.0f}), SolidBrush{kBlack}),
        item(box({8.0f, 8.0f, 40.0f, 40.0f}), SolidBrush{kWhite}),
        item(box({64.0f, 64.0f, 40.0f, 40.0f}), SolidBrush{kWhite}),
    };
    std::vector<ShapeItem> changed(base.begin(), base.end());
    changed[2].brush = SolidBrush{kAccent};
    const Rect damage{64.0f, 64.0f, 40.0f, 40.0f};

    jewel::render::OffscreenDesc desc;
    desc.width = kTargetSize;
    desc.height = kTargetSize;
    auto created = g.device->createOffscreenTarget(desc);
    REQUIRE(created.hasValue());
    auto target = std::move(created).value();

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(base, true, {})));
    const Image first = readTarget(*target);
    REQUIRE(first.coverage(20, 20) > 0.9);

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(changed, false, {damage})));
    const Image patched = readTarget(*target);
    // 这一帧必须真的只画了脏区，否则下面的一致性检查什么都证明不了。
    CHECK(g.device->lastPass().partial);
    CHECK(g.device->lastPass().damage.x == Catch::Approx(damage.x));
    CHECK(g.device->lastPass().damage.y == Catch::Approx(damage.y));
    CHECK(g.device->lastPass().damage.width == Catch::Approx(damage.width));
    CHECK(g.device->lastPass().damage.height == Catch::Approx(damage.height));

    // 参照：同样的内容整屏重绘到一个新目标。
    auto fresh = g.device->createOffscreenTarget(desc);
    REQUIRE(fresh.hasValue());
    auto reference = std::move(fresh).value();
    REQUIRE(g.device->encodeOffscreen(*reference, snapshot(changed, true, {})));
    const Image expected = readTarget(*reference);

    CHECK(countDifferingPixels(patched, expected) == 0);
    REQUIRE(g.device->waitIdle());
    CHECK(g.device->validationErrorCount() == 0);
}

TEST_CASE("An incremental repaint clears what was removed", "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 先画一个方块，再把它删掉：脏区覆盖它原来的位置，重绘后必须回到清屏色。
    const std::vector<ShapeItem> base{
        item(box({0.0f, 0.0f, 128.0f, 128.0f}), SolidBrush{kBlack}),
        item(box({32.0f, 32.0f, 64.0f, 64.0f}), SolidBrush{kWhite}),
    };
    const std::vector<ShapeItem> without{base.front()};
    const Rect damage{32.0f, 32.0f, 64.0f, 64.0f};

    jewel::render::OffscreenDesc desc;
    desc.width = kTargetSize;
    desc.height = kTargetSize;
    auto created = g.device->createOffscreenTarget(desc);
    REQUIRE(created.hasValue());
    auto target = std::move(created).value();

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(base, true, {})));
    const Image first = readTarget(*target);
    REQUIRE(first.coverage(64, 64) > 0.9);

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(without, false, {damage})));
    const Image patched = readTarget(*target);

    auto fresh = g.device->createOffscreenTarget(desc);
    REQUIRE(fresh.hasValue());
    auto reference = std::move(fresh).value();
    REQUIRE(g.device->encodeOffscreen(*reference, snapshot(without, true, {})));
    const Image expected = readTarget(*reference);

    CHECK(countDifferingPixels(patched, expected) == 0);
    CHECK(patched.coverage(64, 64) < 0.05);
    REQUIRE(g.device->waitIdle());
    CHECK(g.device->validationErrorCount() == 0);
}

TEST_CASE("An empty damage region leaves the target untouched", "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    const std::vector<ShapeItem> content{
        item(box({0.0f, 0.0f, 128.0f, 128.0f}), SolidBrush{kBlack}),
        item(box({32.0f, 32.0f, 64.0f, 64.0f}), SolidBrush{kAccent}),
    };

    jewel::render::OffscreenDesc desc;
    desc.width = kTargetSize;
    desc.height = kTargetSize;
    auto created = g.device->createOffscreenTarget(desc);
    REQUIRE(created.hasValue());
    auto target = std::move(created).value();

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(content, true, {})));
    const Image first = readTarget(*target);

    // 脏区为空：后端应当跳过绘制，目标一个像素都不变。
    REQUIRE(g.device->encodeOffscreen(*target, snapshot(content, false, {})));
    const Image second = readTarget(*target);
    CHECK(countDifferingPixels(first, second) == 0);
    CHECK(g.device->lastPass().partial);
    CHECK(g.device->lastPass().passes == 0);
}

TEST_CASE("Scattered damage is repainted in one pass per region", "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 两个改动分别落在左上与右下：用并集剪刀会把中间整条带一起重画，分趟各画各的。
    const std::vector<ShapeItem> base{
        item(box({0.0f, 0.0f, 128.0f, 128.0f}), SolidBrush{kBlack}),
        item(box({8.0f, 8.0f, 24.0f, 24.0f}), SolidBrush{kWhite}),
        item(box({96.0f, 96.0f, 24.0f, 24.0f}), SolidBrush{kWhite}),
    };
    std::vector<ShapeItem> changed(base.begin(), base.end());
    changed[1].brush = SolidBrush{kAccent};
    changed[2].brush = SolidBrush{kAccent};
    const Rect topLeft{8.0f, 8.0f, 24.0f, 24.0f};
    const Rect bottomRight{96.0f, 96.0f, 24.0f, 24.0f};

    jewel::render::OffscreenDesc desc;
    desc.width = kTargetSize;
    desc.height = kTargetSize;
    auto created = g.device->createOffscreenTarget(desc);
    REQUIRE(created.hasValue());
    auto target = std::move(created).value();

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(base, true, {})));
    // 两块互不相邻，并集是几乎整幅目标，分趟才划算。
    REQUIRE(g.device->encodeOffscreen(*target, snapshot(changed, false, {topLeft, bottomRight})));
    const Image patched = readTarget(*target);
    CHECK(g.device->lastPass().partial);
    CHECK(g.device->lastPass().passes == 2);

    auto fresh = g.device->createOffscreenTarget(desc);
    REQUIRE(fresh.hasValue());
    auto reference = std::move(fresh).value();
    REQUIRE(g.device->encodeOffscreen(*reference, snapshot(changed, true, {})));
    const Image expected = readTarget(*reference);

    CHECK(countDifferingPixels(patched, expected) == 0);
    REQUIRE(g.device->waitIdle());
    CHECK(g.device->validationErrorCount() == 0);
}

TEST_CASE("Overlapping damage rects collapse into one pass", "[golden][device]") {
    Fixture& g = fixture();
    if (!g.ready()) {
        return;
    }

    // 两块脏区重叠时分别绘制只会把重叠部分画两遍：并集一趟更省。
    const std::vector<ShapeItem> base{
        item(box({0.0f, 0.0f, 128.0f, 128.0f}), SolidBrush{kBlack}),
        item(box({40.0f, 40.0f, 48.0f, 48.0f}), SolidBrush{kWhite}),
    };
    std::vector<ShapeItem> changed(base.begin(), base.end());
    changed[1].brush = SolidBrush{kAccent};
    const Rect first{40.0f, 40.0f, 40.0f, 40.0f};
    const Rect second{48.0f, 48.0f, 40.0f, 40.0f};

    jewel::render::OffscreenDesc desc;
    desc.width = kTargetSize;
    desc.height = kTargetSize;
    auto created = g.device->createOffscreenTarget(desc);
    REQUIRE(created.hasValue());
    auto target = std::move(created).value();

    REQUIRE(g.device->encodeOffscreen(*target, snapshot(base, true, {})));
    REQUIRE(g.device->encodeOffscreen(*target, snapshot(changed, false, {first, second})));
    CHECK(g.device->lastPass().partial);
    CHECK(g.device->lastPass().passes == 1);

    const Image patched = readTarget(*target);
    auto fresh = g.device->createOffscreenTarget(desc);
    REQUIRE(fresh.hasValue());
    auto reference = std::move(fresh).value();
    REQUIRE(g.device->encodeOffscreen(*reference, snapshot(changed, true, {})));
    const Image expected = readTarget(*reference);
    CHECK(countDifferingPixels(patched, expected) == 0);
}
