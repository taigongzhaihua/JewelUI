// 图层合成（设计 03 §7.2，M5-S6.4 第二步）：合成组先渲染到离屏纹理，再按整组
// 不透明度盖回父目标。断言只看像素：组内内容被整体淡化、组外内容不受影响、绘制顺序
// 仍然是画家顺序。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/solid_brush.hpp>

#include "support/golden_fixture.hpp"

using jewel::Color;
using jewel::Rect;
using jewel::SolidBrush;
using jewel::render::SceneLayer;
using jewel::render::ShapeItem;

namespace {

ShapeItem boxItem(Rect bounds, Color color) {
    return jewel::golden::item(jewel::golden::box(bounds, 0.0f), SolidBrush{color});
}

} // namespace

TEST_CASE("A layer fades its contents as a group", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot scene;
    // 组内：白色方块；组外：右侧红色方块。
    scene.items.push_back(boxItem(Rect{0.0f, 0.0f, 64.0f, 128.0f}, Color{1.0f, 1.0f, 1.0f, 1.0f}));
    scene.items.push_back(boxItem(Rect{64.0f, 0.0f, 64.0f, 128.0f}, Color{1.0f, 0.0f, 0.0f, 1.0f}));

    SceneLayer layer;
    layer.firstItem = 0;
    layer.itemCount = 1;
    layer.opacity = 0.5f;
    scene.layers.push_back(layer);

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "layer_opacity_half");

    // 组内 50% 白：线性亮度约 0.5。
    CHECK(image.coverage(32, 64) == Catch::Approx(0.5).margin(0.03));
    // 组外保持不透明红色。
    CHECK(image.channel(96, 64, 0) > 200);
    CHECK(image.channel(96, 64, 1) < 40);
}

TEST_CASE("A layer composites over what was already drawn", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot scene;
    // 先铺红底，再在一个 50% 的组里画白色方块：结果是两者的中间色。
    scene.items.push_back(boxItem(Rect{0.0f, 0.0f, 128.0f, 128.0f}, Color{1.0f, 0.0f, 0.0f, 1.0f}));
    scene.items.push_back(boxItem(Rect{0.0f, 0.0f, 64.0f, 128.0f}, Color{1.0f, 1.0f, 1.0f, 1.0f}));

    SceneLayer layer;
    layer.firstItem = 1;
    layer.itemCount = 1;
    layer.opacity = 0.5f;
    scene.layers.push_back(layer);

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "layer_over_backdrop");

    // 红 + 50% 白：红通道保持满值，绿通道约为一半。
    CHECK(image.channel(32, 64, 0) > 200);
    CHECK(image.channel(32, 64, 1) == Catch::Approx(188).margin(8));
    // 组外仍然是纯红。
    CHECK(image.channel(96, 64, 1) < 40);
}

TEST_CASE("A translucent item inside a layer keeps its alpha", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot scene;
    scene.items.push_back(
        boxItem(Rect{0.0f, 0.0f, 128.0f, 128.0f}, Color{1.0f, 0.0f, 0.0f, 1.0f}));
    // 组内一个 50% 的白色方块：合成后应得到红色与白色的中间色。
    scene.items.push_back(
        boxItem(Rect{0.0f, 0.0f, 64.0f, 128.0f}, Color{1.0f, 1.0f, 1.0f, 0.5f}));
    SceneLayer layer;
    layer.firstItem = 1;
    layer.itemCount = 1;
    scene.layers.push_back(layer);

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "layer_translucent_item");

    CHECK(image.channel(32, 64, 0) > 200);
    CHECK(image.channel(32, 64, 1) == Catch::Approx(188).margin(10));
    CHECK(image.channel(96, 64, 1) < 40);
}

TEST_CASE("An opaque layer matches drawing its items directly", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot layered;
    layered.items.push_back(boxItem(Rect{0.0f, 0.0f, 64.0f, 64.0f}, Color{0.2f, 0.6f, 1.0f, 1.0f}));
    SceneLayer layer;
    layer.firstItem = 0;
    layer.itemCount = 1;
    layered.layers.push_back(layer);

    jewel::render::SceneSnapshot direct;
    direct.items.push_back(boxItem(Rect{0.0f, 0.0f, 64.0f, 64.0f}, Color{0.2f, 0.6f, 1.0f, 1.0f}));

    const jewel::golden::Image composed = fixture.render(layered);
    const jewel::golden::Image reference = fixture.render(direct);
    jewel::golden::dump(composed, "layer_opaque");

    for (int component = 0; component < 3; ++component) {
        CHECK(std::abs(static_cast<int>(composed.channel(32, 32, component)) -
                       static_cast<int>(reference.channel(32, 32, component))) <= 2);
    }
    // 组外的透明区域仍然是清屏色。
    CHECK(composed.mask(96, 96) < 0.02);
}
