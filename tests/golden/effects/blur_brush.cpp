// 模糊画刷与亚克力的端到端检查（设计 02 §2.1、03 §7.3，M5-S6.4）：控件用
// `BlurBrush`/`AcrylicBrush` 画一个形状，整条链路（UI 场景 → 背景捕获 → 模糊 →
// 形状遮罩 → 合成）都会经过，断言只看像素。

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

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

// 深色底 + 三条彩色竖条：用来验证亚克力的去饱和与明度修正。
void addColoredStripes(StackPanel& root, Dispatcher& dispatcher) {
    Ref<PaintProbe> background(new PaintProbe(
        dispatcher, Size{128.0f, 128.0f}, SolidBrush{Color{0.02f, 0.03f, 0.06f, 1.0f}}));
    root.add(background);
    const Color colors[3] = {Color{0.9f, 0.1f, 0.1f, 1.0f}, Color{0.1f, 0.8f, 0.2f, 1.0f},
                             Color{0.2f, 0.3f, 1.0f, 1.0f}};
    for (int index = 0; index < 3; ++index) {
        const Rect stripe{16.0f + static_cast<float>(index) * 34.0f, 0.0f, 30.0f, 128.0f};
        Ref<PaintProbe> bar(
            new PaintProbe(dispatcher, jewel::rectShape(stripe), SolidBrush{colors[index]}));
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

TEST_CASE("An acrylic brush blurs the backdrop", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;

    StackPanel plain(dispatcher);
    addStripes(plain, dispatcher);
    arrangeOver(plain, Size{128.0f, 128.0f});
    const jewel::golden::Image sharp = fixture.render(paint(plain));

    // 全透明 tint：剩下的只能是"背景被模糊后的样子"，把模糊与混色分开验证。
    StackPanel glass(dispatcher);
    addStripes(glass, dispatcher);
    AcrylicBrush acrylic;
    acrylic.tint = Color{0.0f, 0.0f, 0.0f, 0.0f};
    acrylic.blurRadius = 10.0f;
    acrylic.noiseOpacity = 0.0f;
    Ref<PaintProbe> panel(new PaintProbe(
        dispatcher, jewel::rectShape(Rect{16.0f, 16.0f, 96.0f, 96.0f}, CornerRadii::uniform(24.0f)),
        acrylic));
    glass.add(panel);
    arrangeOver(glass, Size{128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(glass));
    jewel::golden::dump(image, "acrylic_brush");

    // 条心被抹向背景。
    CHECK(image.mask(52, 64) < sharp.mask(52, 64) - 0.1);
    // 白条边缘（x = 36）之外被抹亮：锐利时那里只有背景。
    CHECK(sharp.mask(38, 64) < 0.16);
    CHECK(image.mask(38, 64) > sharp.mask(38, 64) + 0.1);
    // 条心与缝隙的差明显变小。
    const double sharpContrast = sharp.mask(52, 64) - sharp.mask(41, 64);
    const double blurredContrast = image.mask(52, 64) - image.mask(41, 64);
    CHECK(blurredContrast < sharpContrast * 0.5);
    // 面板外（下缘以外）保持锐利。
    CHECK(image.mask(52, 120) == Catch::Approx(sharp.mask(52, 120)).margin(0.02));
}

TEST_CASE("Two brush layers in one frame both blur", "[golden][effects]") {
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
    // 左边模糊画刷，右边亚克力（透明 tint，只看模糊），与示例页同构。
    Ref<PaintProbe> blurPanel(new PaintProbe(
        dispatcher, jewel::rectShape(Rect{8.0f, 16.0f, 48.0f, 96.0f}, CornerRadii::uniform(12.0f)),
        BlurBrush{10.0f}));
    AcrylicBrush acrylic;
    acrylic.tint = Color{0.0f, 0.0f, 0.0f, 0.0f};
    acrylic.blurRadius = 10.0f;
    acrylic.noiseOpacity = 0.0f;
    Ref<PaintProbe> acrylicPanel(new PaintProbe(
        dispatcher,
        jewel::rectShape(Rect{72.0f, 16.0f, 48.0f, 96.0f}, CornerRadii::uniform(12.0f)), acrylic));
    glass.add(blurPanel);
    glass.add(acrylicPanel);
    arrangeOver(glass, Size{128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(glass));
    jewel::golden::dump(image, "brush_pair");

    // 左边（模糊画刷）与右边（亚克力）的条心都应该被抹向背景。
    CHECK(image.mask(30, 64) < sharp.mask(30, 64) - 0.1);
    CHECK(image.mask(95, 64) < sharp.mask(95, 64) - 0.1);
    // 两个面板之间的条纹仍然锐利。
    CHECK(image.mask(64, 64) == Catch::Approx(sharp.mask(64, 64)).margin(0.03));
}

TEST_CASE("An acrylic brush tints the blurred backdrop", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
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
    jewel::golden::dump(image, "acrylic_tint");

    // tint 是红色：面板内部的红通道明显高于绿/蓝通道。
    CHECK(image.channel(52, 64, 0) > image.channel(52, 64, 1) + 40);
    CHECK(image.channel(52, 64, 0) > image.channel(52, 64, 2) + 40);
    // 面板外的条纹仍是白色（三通道接近）。
    CHECK(image.channel(52, 120, 1) > 200);
}

namespace {

// 一块矩形区域里的颗粒统计，单位是 sRGB 0..1。
struct GrainStats {
    double mean = 0.0;
    double neighbourDelta = 0.0;
    double maxDeviation = 0.0;
};

GrainStats grainIn(const jewel::golden::Image& image, int x0, int y0, int x1, int y1) {
    const auto value = [&image](int x, int y) {
        return static_cast<double>(image.channel(x, y, 1)) / 255.0;
    };
    GrainStats stats;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            stats.mean += value(x, y);
        }
    }
    stats.mean /= static_cast<double>((x1 - x0) * (y1 - y0));

    int pairs = 0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            stats.maxDeviation = std::max(stats.maxDeviation, std::abs(value(x, y) - stats.mean));
            if (x + 1 < x1) {
                stats.neighbourDelta += std::abs(value(x, y) - value(x + 1, y));
                ++pairs;
            }
        }
    }
    stats.neighbourDelta /= static_cast<double>(pairs);
    return stats;
}

// 块均值之后残留的最大起伏：大颗粒（云纹）会留在这里，细颗粒会被抹平。
double worstBlotch(const jewel::golden::Image& image, int x0, int y0, int x1, int y1,
                   double mean) {
    const int block = 8;
    double worst = 0.0;
    for (int y = y0; y + block <= y1; y += block) {
        for (int x = x0; x + block <= x1; x += block) {
            double sum = 0.0;
            for (int dy = 0; dy < block; ++dy) {
                for (int dx = 0; dx < block; ++dx) {
                    sum += static_cast<double>(image.channel(x + dx, y + dy, 1)) / 255.0;
                }
            }
            worst = std::max(worst, std::abs(sum / (block * block) - mean));
        }
    }
    return worst;
}

} // namespace

TEST_CASE("Acrylic noise is a fine grain, not a dark-area blowout", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    // 深色纯色底：平色背景上噪点是唯一的高频信号，暗部又最能暴露线性空间叠加问题。
    const auto render = [&dispatcher, &fixture](float noise) {
        StackPanel glass(dispatcher);
        Ref<PaintProbe> background(new PaintProbe(
            dispatcher, Size{128.0f, 128.0f}, SolidBrush{Color{0.01f, 0.012f, 0.02f, 1.0f}}));
        glass.add(background);
        AcrylicBrush acrylic;
        acrylic.tint = Color{0.0f, 0.0f, 0.0f, 0.0f};
        acrylic.blurRadius = 8.0f;
        acrylic.noiseOpacity = noise;
        Ref<PaintProbe> panel(new PaintProbe(
            dispatcher,
            jewel::rectShape(Rect{16.0f, 16.0f, 96.0f, 96.0f}, CornerRadii::uniform(24.0f)),
            acrylic));
        glass.add(panel);
        arrangeOver(glass, Size{128.0f, 128.0f});
        return fixture.render(paint(glass));
    };

    const jewel::golden::Image flat = render(0.0f);
    const jewel::golden::Image noisy = render(0.2f);
    jewel::golden::dump(noisy, "acrylic_noise");

    const GrainStats clean = grainIn(flat, 40, 40, 88, 88);
    const GrainStats grain = grainIn(noisy, 40, 40, 88, 88);
    // 关掉噪点时面板内部是平色。
    CHECK(clean.neighbourDelta < 0.005);
    // 打开噪点后出现细颗粒。
    CHECK(grain.neighbourDelta > 0.005);
    // 颗粒幅度跟着 noiseOpacity 走，但被压到很低：0.2 时峰值约 ±3.5% 灰阶。
    // 线性空间直接相加时同样的强度在暗部会放大到 0.3 以上，这条会红。
    CHECK(grain.maxDeviation > 0.015);
    CHECK(grain.maxDeviation < 0.15);

    // 噪点是灰度的：逐像素相对关掉噪点时的偏差在三通道上一致。
    double channelSkew = 0.0;
    int count = 0;
    for (int y = 40; y < 88; ++y) {
        for (int x = 40; x < 88; ++x) {
            const double red = static_cast<double>(noisy.channel(x, y, 0)) - flat.channel(x, y, 0);
            const double green = static_cast<double>(noisy.channel(x, y, 1)) - flat.channel(x, y, 1);
            const double blue = static_cast<double>(noisy.channel(x, y, 2)) - flat.channel(x, y, 2);
            channelSkew += (std::abs(red - green) + std::abs(green - blue)) * 0.5;
            ++count;
        }
    }
    CHECK(channelSkew / static_cast<double>(count) < 1.0);

    // 颗粒必须均匀：按 8×8 分块平均后不应该再有明显起伏，否则就是一层粗颗粒叠在上面，
    // 看起来像脏抹布而不是磨砂玻璃。
    CHECK(worstBlotch(noisy, 40, 40, 88, 88, grain.mean) < 0.03);
}

TEST_CASE("A blur brush inside an opacity group still blurs", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;

    StackPanel plain(dispatcher);
    addStripes(plain, dispatcher);
    arrangeOver(plain, Size{128.0f, 128.0f});
    const jewel::golden::Image sharp = fixture.render(paint(plain));

    // 模糊画刷放在一个半透明容器里：嵌套组必须各自离屏合成，否则画刷会被折成普通
    // 绘制、完全没有模糊。
    StackPanel glass(dispatcher);
    Ref<PaintProbe> backdrop(new PaintProbe(
        dispatcher, Size{128.0f, 128.0f}, SolidBrush{Color{0.05f, 0.07f, 0.14f, 1.0f}}));
    glass.add(backdrop);
    Ref<StackPanel> group(new StackPanel(dispatcher));
    group->opacity(0.6f);
    addStripes(*group, dispatcher);
    Ref<PaintProbe> panel(new PaintProbe(
        dispatcher, jewel::rectShape(Rect{16.0f, 16.0f, 96.0f, 96.0f}, CornerRadii::uniform(24.0f)),
        BlurBrush{10.0f}));
    group->add(panel);
    glass.add(group);
    arrangeOver(glass, Size{128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(glass));
    jewel::golden::dump(image, "blur_brush_nested");

    // 面板内部仍然被模糊：条心与缝隙的差远小于锐利版本（对比度比不受整体变暗影响）。
    const double sharpContrast = sharp.mask(52, 64) - sharp.mask(41, 64);
    const double blurredContrast = image.mask(52, 64) - image.mask(41, 64);
    CHECK(sharpContrast > 0.6);
    CHECK(std::abs(blurredContrast) < sharpContrast * 0.3);
    // 组的 0.6 透明度确实生效：面板之外的条纹也变暗了，而不是被当成普通绘制画满。
    CHECK(image.mask(52, 120) < sharp.mask(52, 120) - 0.2);
    CHECK(image.mask(52, 120) > sharp.mask(52, 120) * 0.5);
}

TEST_CASE("Acrylic saturation and luminosity adjust the blurred backdrop", "[golden][effects]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    const auto render = [&dispatcher, &fixture](float luminosity, float saturation) {
        StackPanel glass(dispatcher);
        addColoredStripes(glass, dispatcher);
        AcrylicBrush acrylic;
        acrylic.tint = Color{0.0f, 0.0f, 0.0f, 0.0f};
        acrylic.blurRadius = 6.0f;
        acrylic.noiseOpacity = 0.0f;
        acrylic.luminosity = luminosity;
        acrylic.saturation = saturation;
        Ref<PaintProbe> panel(new PaintProbe(
            dispatcher,
            jewel::rectShape(Rect{16.0f, 16.0f, 96.0f, 96.0f}, CornerRadii::uniform(24.0f)),
            acrylic));
        glass.add(panel);
        arrangeOver(glass, Size{128.0f, 128.0f});
        return fixture.render(paint(glass));
    };

    const jewel::golden::Image colored = render(0.0f, 1.0f);
    const jewel::golden::Image gray = render(0.0f, 0.0f);
    const jewel::golden::Image bright = render(0.4f, 0.0f);
    jewel::golden::dump(gray, "acrylic_desaturated");

    // 红色条纹：饱和度不变时红通道明显占优。
    const int x = 31;
    const int y = 64;
    CHECK(colored.channel(x, y, 0) > colored.channel(x, y, 1) + 30);
    // 完全去饱和：三通道接近相等。
    CHECK(std::abs(gray.channel(x, y, 0) - gray.channel(x, y, 1)) < 12);
    CHECK(std::abs(gray.channel(x, y, 1) - gray.channel(x, y, 2)) < 12);
    // 明度 +0.4：同一位置明显更亮。
    CHECK(bright.channel(x, y, 1) > gray.channel(x, y, 1) + 30);
    // 面板外的条纹不受影响：明度/饱和度只作用在组自己的背景上。
    CHECK(colored.channel(x, 120, 1) == Catch::Approx(gray.channel(x, 120, 1)).margin(2));
}
