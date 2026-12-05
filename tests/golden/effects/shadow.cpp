// 阴影效果（设计 03 §7.3、§8，M5-S6.4 第一步）：阴影由 SDF 直接生成软边，不做位图模糊。
//
// 断言只看像素：形状内部实心、边缘外单调衰减、超出过渡半径后完全消失，以及偏移确实
// 把阴影搬到了形状外。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include "support/golden_fixture.hpp"

using jewel::Color;
using jewel::Point;
using jewel::Rect;
using jewel::ShadowStyle;
using jewel::SolidBrush;
using jewel::render::ShapeItem;
using jewel::render::ShapePaint;

namespace {

ShadowStyle whiteShadow(float blur, Point offset = Point{0.0f, 0.0f}) {
    ShadowStyle shadow;
    shadow.color = Color{1.0f, 1.0f, 1.0f, 1.0f};
    shadow.blurRadius = blur;
    shadow.offset = offset;
    return shadow;
}

ShapeItem shadowItem(Rect bounds, float cornerRadius, ShadowStyle shadow) {
    ShapeItem item = jewel::golden::item(jewel::golden::box(bounds, cornerRadius),
                                        SolidBrush{shadow.color});
    item.paint = ShapePaint::Shadow;
    item.shadow = shadow;
    return item;
}

} // namespace

TEST_CASE("A shadow only covers the area outside its shape", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot scene;
    scene.items.push_back(shadowItem(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 8.0f, whiteShadow(16.0f)));

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "shadow_falloff");

    // 形状内部没有阴影：阴影落在形状背后，控件自己的填充负责那一片。
    CHECK(image.mask(64, 64) < 0.02);
    CHECK(image.mask(40, 40) < 0.02);

    // 右侧边缘之外按二次曲线衰减，并且单调。
    const double near = image.mask(100, 64);
    const double middle = image.mask(104, 64);
    const double far = image.mask(112, 64);
    CHECK(near < 0.95);
    CHECK(near > middle);
    CHECK(middle > far);
    // t = 0.5 处约为 0.25，t = 1 处归零。
    CHECK(middle == Catch::Approx(0.25).margin(0.08));
    CHECK(far < 0.02);

    // 顶部对称，说明过渡与方向无关。
    CHECK(image.mask(64, 24) == Catch::Approx(middle).margin(0.08));
}

TEST_CASE("The shadow offset moves the whole falloff", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot centered;
    centered.items.push_back(
        shadowItem(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 0.0f, whiteShadow(24.0f)));

    jewel::render::SceneSnapshot lowered;
    lowered.items.push_back(shadowItem(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 0.0f,
                                       whiteShadow(24.0f, Point{0.0f, 16.0f})));

    const jewel::golden::Image before = fixture.render(centered);
    const jewel::golden::Image after = fixture.render(lowered);
    jewel::golden::dump(before, "shadow_centered");
    jewel::golden::dump(after, "shadow_offset");

    // 形状上方 20 像素处：平移前仍在衰减范围内，平移后已经离开。
    CHECK(before.mask(64, 20) > 0.1);
    CHECK(after.mask(64, 20) < 0.02);
    // 偏移后的剪影是实心落影：控件下缘到剪影下缘之间满覆盖，而不是随偏移挪走的空心环。
    CHECK(before.mask(64, 104) < 0.95);
    CHECK(after.mask(64, 104) > 0.95);
    // 形状下方多出来的区域相反。
    CHECK(before.mask(64, 116) < 0.02);
    CHECK(after.mask(64, 116) > 0.1);

    // 偏移不改变形状内部的裁剪：轮廓以内始终没有阴影。
    CHECK(after.mask(64, 64) < 0.02);
    CHECK(before.mask(64, 64) < 0.02);
}

TEST_CASE("A shadow never shows through a translucent fill", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const auto build = [](bool withShadow) {
        jewel::render::SceneSnapshot scene;
        if (withShadow) {
            scene.items.push_back(
                shadowItem(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 0.0f, whiteShadow(16.0f)));
        }
        // 同样的 20% 白色填充：背景清零为黑色，内部应当只剩这一层。
        scene.items.push_back(jewel::golden::item(
            jewel::golden::box(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 0.0f),
            SolidBrush{Color{1.0f, 1.0f, 1.0f, 0.2f}}));
        return scene;
    };

    const jewel::golden::Image withShadow = fixture.render(build(true));
    const jewel::golden::Image plain = fixture.render(build(false));
    jewel::golden::dump(withShadow, "shadow_translucent_fill");

    // 填充没有被阴影垫底：内部与"只有填充"的帧一致（线性 0.2），不会因为底下有阴影
    // 而变亮或变暗。
    CHECK(withShadow.mask(64, 64) == Catch::Approx(plain.mask(64, 64)).margin(0.01));
    CHECK(withShadow.mask(64, 64) == Catch::Approx(0.2).margin(0.02));
    // 轮廓外仍然有阴影。
    CHECK(withShadow.mask(104, 64) > 0.1);
    CHECK(plain.mask(104, 64) < 0.02);
}

TEST_CASE("A shadow behind a fill leaves the fill untouched", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    jewel::render::SceneSnapshot scene;
    scene.items.push_back(shadowItem(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 0.0f, whiteShadow(16.0f)));

    // 红色填充盖住阴影的核心区域，只有外圈还能看到阴影。
    ShapeItem fill = jewel::golden::item(
        jewel::golden::box(Rect{32.0f, 32.0f, 64.0f, 64.0f}, 0.0f),
        SolidBrush{Color{1.0f, 0.0f, 0.0f, 1.0f}});
    scene.items.push_back(fill);

    const jewel::golden::Image image = fixture.render(scene);
    jewel::golden::dump(image, "shadow_under_fill");

    // 内部是红色而不是白色。
    CHECK(image.channel(64, 64, 0) > 200);
    CHECK(image.channel(64, 64, 1) < 40);
    // 外圈仍然是白色阴影。
    CHECK(image.channel(104, 64, 0) > 20);
    CHECK(image.channel(104, 64, 1) > 20);
}
