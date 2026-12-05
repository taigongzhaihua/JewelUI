// 图层模糊（设计 03 §7.2、§7.3，M5-S6.4 第二步）：离屏组先渲染，再做两遍可分离
// 高斯模糊，最后按预乘 alpha 合成回父目标。断言只看像素：边缘被抹开、向外单调衰减、
// 模糊量随半径增大、组外内容不受影响。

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

jewel::render::SceneSnapshot blurredBox(float radius) {
    jewel::render::SceneSnapshot scene;
    scene.items.push_back(boxItem(Rect{48.0f, 48.0f, 32.0f, 32.0f}, Color{1.0f, 1.0f, 1.0f, 1.0f}));
    SceneLayer layer;
    layer.firstItem = 0;
    layer.itemCount = 1;
    layer.blurRadius = radius;
    scene.layers.push_back(layer);
    return scene;
}

} // namespace

TEST_CASE("A blurred layer spreads its content outwards", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::golden::Image image = fixture.render(blurredBox(16.0f));
    jewel::golden::dump(image, "layer_blur");

    // 中心仍然接近实心（模糊会略微降低中心亮度）。
    CHECK(image.mask(64, 64) > 0.4);
    // 边缘之外被抹开：紧贴边缘、半程、远端单调递减。
    const double near = image.mask(84, 64);
    const double middle = image.mask(92, 64);
    const double far = image.mask(104, 64);
    CHECK(near > 0.1);
    CHECK(near > middle);
    CHECK(middle > far);
    CHECK(far < 0.05);
    // 四个方向都抹开了，量级相近（半个像素的采样相位差会带来百分之几的偏差）。
    CHECK(image.mask(44, 64) == Catch::Approx(near).margin(0.12));
    CHECK(image.mask(64, 44) == Catch::Approx(near).margin(0.12));
    CHECK(image.mask(64, 84) == Catch::Approx(near).margin(0.12));
}

TEST_CASE("A larger radius blurs more", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::golden::Image small = fixture.render(blurredBox(8.0f));
    const jewel::golden::Image large = fixture.render(blurredBox(24.0f));
    jewel::golden::dump(small, "layer_blur_small");
    jewel::golden::dump(large, "layer_blur_large");

    // 边缘外固定一点：半径越大，残留亮度越高。
    CHECK(large.mask(90, 64) > small.mask(90, 64));
    // 中心：半径越大，峰值越低。
    CHECK(large.mask(64, 64) < small.mask(64, 64));
}

TEST_CASE("A blurred layer only touches its own group", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot scene;
    scene.items.push_back(boxItem(Rect{48.0f, 48.0f, 32.0f, 32.0f}, Color{1.0f, 1.0f, 1.0f, 1.0f}));
    // 组外的红色条带不应被模糊，也不应被图层覆盖。
    scene.items.push_back(boxItem(Rect{0.0f, 120.0f, 128.0f, 8.0f}, Color{1.0f, 0.0f, 0.0f, 1.0f}));
    SceneLayer layer;
    layer.firstItem = 0;
    layer.itemCount = 1;
    layer.blurRadius = 16.0f;
    scene.layers.push_back(layer);

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "layer_blur_with_outside");

    // 红色条带的边缘保持锐利。
    CHECK(image.channel(64, 121, 0) > 200);
    CHECK(image.channel(64, 121, 1) < 40);
    CHECK(image.channel(64, 117, 1) < 40);
    // 组内内容仍然存在。
    CHECK(image.mask(64, 64) > 0.4);
}
