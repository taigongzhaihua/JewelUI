// 模糊画刷与亚克力的端到端检查（设计 02 §2.1、03 §7.3，M5-S6.4）：控件用
// `BlurBrush`/`AcrylicBrush` 画一个形状，整条链路（UI 场景 → 背景捕获 → 模糊 →
// 形状遮罩 → 合成）都会经过，断言只看像素。

#include <catch_amalgamated.hpp>

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/widget.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/scene_builder.hpp"

using jewel::AcrylicBrush;
using jewel::BlurBrush;
using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::SolidBrush;
using jewel::Widget;
using jewel::test::arrangeOver;
using jewel::test::PaintProbe;
using jewel::test::StackPanel;

namespace {

jewel::render::SceneSnapshot paint(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {static_cast<float>(jewel::golden::kTargetSize),
                        static_cast<float>(jewel::golden::kTargetSize)};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

// 深色底 + 四条竖向白条；缝隙在 x ∈ [36, 46)，条心在 x = 52。
void addStripes(StackPanel& root, Dispatcher& dispatcher) {
    Ref<PaintProbe> background(new PaintProbe(
        dispatcher, Size{128.0f, 128.0f}, SolidBrush{Color{0.05f, 0.07f, 0.14f, 1.0f}}));
    root.add(background);
    for (int index = 0; index < 4; ++index) {
        const Rect stripe{24.0f + static_cast<float>(index) * 22.0f, 0.0f, 12.0f, 128.0f};
        Ref<PaintProbe> bar(new PaintProbe(dispatcher, jewel::rectShape(stripe),
                                          SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}}));
        root.add(bar);
    }
}

} // namespace

TEST_CASE("A blur brush blurs the stripes behind its shape", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;

    StackPanel plain(dispatcher);
    addStripes(plain, dispatcher);
    arrangeOver(plain, Size{128.0f, 128.0f});
    const jewel::golden::Image sharp = fixture.render(paint(plain));

    StackPanel glass(dispatcher);
    addStripes(glass, dispatcher);
    Ref<PaintProbe> panel(new PaintProbe(
        dispatcher, jewel::rectShape(Rect{16.0f, 16.0f, 96.0f, 96.0f}, CornerRadii::uniform(24.0f)),
        BlurBrush{10.0f}));
    glass.add(panel);
    arrangeOver(glass, Size{128.0f, 128.0f});
    const jewel::golden::Image blurred = fixture.render(paint(glass));
    jewel::golden::dump(blurred, "blur_brush");

    // 锐利版本在条心与缝隙之间的对比很强。
    const double sharpContrast = sharp.mask(52, 64) - sharp.mask(41, 64);
    CHECK(sharpContrast > 0.6);
    // 模糊版本把条心抹向背景：条心变暗，对比明显减小。
    const double blurredContrast = blurred.mask(52, 64) - blurred.mask(41, 64);
    CHECK(blurred.mask(52, 64) < sharp.mask(52, 64) - 0.1);
    CHECK(std::abs(blurredContrast) < sharpContrast * 0.5);
    // 面板外（下缘以外）保持锐利。
    CHECK(blurred.mask(52, 120) == Catch::Approx(sharp.mask(52, 120)).margin(0.02));
    // 圆角之外、包围盒之内（左上角）不被模糊：遮罩按形状的圆角裁，而不是矩形。
    CHECK(std::abs(blurred.mask(18, 18) - sharp.mask(18, 18)) < 0.03);
}

TEST_CASE("An acrylic brush blurs and tints the backdrop", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;

    StackPanel plain(dispatcher);
    addStripes(plain, dispatcher);
    arrangeOver(plain, Size{128.0f, 128.0f});
    const jewel::golden::Image sharp = fixture.render(paint(plain));

    StackPanel glass(dispatcher);
    addStripes(glass, dispatcher);
    AcrylicBrush acrylic;
    acrylic.tint = Color{0.8f, 0.2f, 0.1f, 0.5f};
    acrylic.blurRadius = 10.0f;
    acrylic.noiseOpacity = 0.0f;
    Ref<PaintProbe> panel(new PaintProbe(
        dispatcher, jewel::rectShape(Rect{16.0f, 16.0f, 96.0f, 96.0f}, CornerRadii::uniform(24.0f)),
        acrylic));
    glass.add(panel);
    arrangeOver(glass, Size{128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(glass));
    jewel::golden::dump(image, "acrylic_brush");

    // tint 是红色：面板内部的红通道明显高于绿/蓝通道。
    CHECK(image.channel(52, 64, 0) > image.channel(52, 64, 1) + 40);
    CHECK(image.channel(52, 64, 0) > image.channel(52, 64, 2) + 40);
    // 背景被模糊过：条心不再像锐利版本那样亮，条心与缝隙的差也明显缩小。
    const double sharpContrast = sharp.mask(52, 64) - sharp.mask(41, 64);
    const double tintedContrast = image.mask(52, 64) - image.mask(41, 64);
    CHECK(image.mask(52, 64) < sharp.mask(52, 64) * 0.9);
    CHECK(std::abs(tintedContrast) < sharpContrast * 0.5);
    // 面板外的条纹仍是白色（三通道接近）。
    CHECK(image.channel(52, 120, 1) > 200);
}
