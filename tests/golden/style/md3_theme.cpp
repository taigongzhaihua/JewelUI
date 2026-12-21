// MD3 调色板的端到端黄金检查：设计包的令牌变成 `Theme` 画刷，经 paint -> scene
// -> GPU 后以像素形式返回。错误色值、丢失的画刷或错误的色调染色都会表现为颜色
// 不匹配，这正是“MD3 Light/Dark/HighContrast golden”验证的内容（设计 08 §13）。

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/scene_builder.hpp"

#if defined(JEWEL_DESIGN_IS_MD3)

using jewel::Brush;
using jewel::Color;
using jewel::Dispatcher;
using jewel::Rect;
using jewel::rectShape;
using jewel::Ref;
using jewel::Theme;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;
using jewel::render::SceneSnapshot;
using jewel::style::ColorRole;
using jewel::style::ElevationLevel;
using jewel::test::PaintProbe;
using jewel::test::StackPanel;

namespace {

// 页面、抬升卡片与主色小块：控件实际填充的三种表面，因此一帧即可覆盖
// surface 角色、色调高度与强调色。
struct Md3Frame {
    Ref<StackPanel> root;
    Color surface;
    Color card;
    Color primary;
};

Md3Frame buildFrame(Dispatcher& dispatcher, const Theme& theme) {
    Md3Frame frame;
    frame.root = Ref<StackPanel>(new StackPanel(dispatcher));
    frame.surface = theme.color(ColorRole::Surface);
    frame.primary = theme.color(ColorRole::Primary);
    const Brush cardBrush = theme.elevation(ElevationLevel::Level3).surface;
    REQUIRE(cardBrush.asSolid() != nullptr);
    frame.card = cardBrush.asSolid()->color;

    frame.root->add(Ref<PaintProbe>(new PaintProbe(dispatcher,
                                                   rectShape(Rect{0.0f, 0.0f, 128.0f, 128.0f}),
                                                   theme.surfaceBrush(ColorRole::Surface))));
    frame.root->add(Ref<PaintProbe>(
        new PaintProbe(dispatcher, rectShape(Rect{16.0f, 16.0f, 64.0f, 64.0f}), cardBrush)));
    frame.root->add(Ref<PaintProbe>(new PaintProbe(
        dispatcher, rectShape(Rect{80.0f, 80.0f, 32.0f, 32.0f}), theme.brush(ColorRole::Primary))));
    jewel::detail::arrangeWidget(*frame.root, Rect{0.0f, 0.0f, 128.0f, 128.0f});
    return frame;
}

SceneSnapshot paint(Widget& root) {
    SceneBuildOptions options;
    options.viewport = {static_cast<float>(jewel::golden::kTargetSize),
                        static_cast<float>(jewel::golden::kTargetSize)};
    SceneComposer composer;
    return composer.build(root, options);
}

// 三个探针在每种配色方案下覆盖相同位置，因此方案之间只改变期望颜色。
void checkFrame(const jewel::golden::Image& image, const Md3Frame& frame) {
    jewel::golden::checkChannel(image.channel(8, 8, 0), frame.surface.r);
    jewel::golden::checkChannel(image.channel(8, 8, 1), frame.surface.g);
    jewel::golden::checkChannel(image.channel(8, 8, 2), frame.surface.b);

    jewel::golden::checkChannel(image.channel(40, 40, 0), frame.card.r);
    jewel::golden::checkChannel(image.channel(40, 40, 1), frame.card.g);
    jewel::golden::checkChannel(image.channel(40, 40, 2), frame.card.b);

    jewel::golden::checkChannel(image.channel(96, 96, 0), frame.primary.r);
    jewel::golden::checkChannel(image.channel(96, 96, 1), frame.primary.g);
    jewel::golden::checkChannel(image.channel(96, 96, 2), frame.primary.b);
}

} // namespace

TEST_CASE("MD3 light renders the baseline palette", "[golden][style]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    const Theme theme = Theme::light();
    const Md3Frame frame = buildFrame(dispatcher, theme);
    const jewel::golden::Image image = fixture.render(paint(*frame.root));
    jewel::golden::dump(image, "md3_light");

    checkFrame(image, frame);
    // 浅色方案让页面接近白色，强调色为紫色。
    CHECK(image.channel(8, 8, 0) > 240);
    CHECK(image.channel(96, 96, 2) > image.channel(96, 96, 0));
    CHECK(image.channel(96, 96, 0) > image.channel(96, 96, 1));
    // 抬升卡片向主色染色，绝不与页面完全相同。
    CHECK(frame.card.b != frame.surface.b);
}

TEST_CASE("MD3 dark renders the inverted ramp", "[golden][style]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    const Theme dark = Theme::dark();
    const Md3Frame darkFrame = buildFrame(dispatcher, dark);
    const jewel::golden::Image darkImage = fixture.render(paint(*darkFrame.root));
    jewel::golden::dump(darkImage, "md3_dark");
    checkFrame(darkImage, darkFrame);

    // 同样的角色在浅色方案中解析为不同颜色：这能发现深色方案静默复用浅色色表。
    const Theme light = Theme::light();
    CHECK(dark.color(ColorRole::Surface).r != light.color(ColorRole::Surface).r);
    CHECK(dark.color(ColorRole::Primary).r != light.color(ColorRole::Primary).r);
    CHECK(darkImage.channel(8, 8, 0) < 40);
    // 深色方案的强调色是浅薰衣草色，蓝色仍然高于红色与绿色。
    CHECK(darkImage.channel(96, 96, 2) > darkImage.channel(96, 96, 1));
}

TEST_CASE("MD3 high contrast flattens the page and darkens the accent", "[golden][style]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    const Theme theme = Theme::light().withContrast(jewel::style::ContrastLevel::High);
    const Md3Frame frame = buildFrame(dispatcher, theme);
    const jewel::golden::Image image = fixture.render(paint(*frame.root));
    jewel::golden::dump(image, "md3_high_contrast");

    checkFrame(image, frame);
    // 高对比度把页面涂成纯白，强调色深到足以承载白色文字：与标准方案的页面和
    // 强调色相距甚远。
    CHECK(image.channel(8, 8, 0) == 255);
    CHECK(image.channel(8, 8, 1) == 255);
    CHECK(image.channel(8, 8, 2) == 255);
    CHECK(image.channel(96, 96, 0) < 120);
}

#else

// MD3 调色板黄金图只在 MD3 构建里运行；其他构建的默认包不是 MD3（设计 10 §9）。
TEST_CASE("MD3 palette golden is skipped outside MD3 builds", "[golden][style]") {
    SUCCEED("active design is not md3");
}

#endif
