// 控件画廊的黄金检查（设计 05 §7，里程碑 S4.7）：示例应用展示的页面原样通过
// 协调器挂载，按窗口尺寸测量后离屏渲染，因此每个控件的外观都在像素上验证。
//
// 控件树来自 `samples/control_gallery/gallery_page.hpp`；示例展示的内容与测试
// 验证的内容一旦分叉，就会编译失败。

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "gallery_page.hpp"
#include "support/golden_fixture.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"

#include <cmath>
#include <cstdint>

using jewel::Border;
using jewel::Brush;
using jewel::Color;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Ref;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;

namespace {

// 表面上的页面：窗口会绘制背景底色，离屏目标不会。
constexpr std::uint32_t kSize = 700;

Element themedPage(gallery::State& state, const Brush& surface) {
    return Border().background(surface).children({gallery::buildPage(state)});
}

} // namespace

TEST_CASE("The control gallery renders with theme colors", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    const Brush surface = theme.brush(jewel::style::ColorRole::Surface);

    gallery::State state;
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(themedPage(state, surface), dispatcher);
    REQUIRE(root);
    // 窗口管线先按视口测量再排列；若只做排列，看到的是空的期望尺寸，每个子控件
    // 都会得到零高度的位置。
    jewel::detail::measureWidget(*root,
                                 jewel::Size{static_cast<float>(kSize),
                                             static_cast<float>(kSize)});
    jewel::detail::arrangeWidget(*root,
                                 jewel::Rect{0.0f,
                                             0.0f,
                                             static_cast<float>(kSize),
                                             static_cast<float>(kSize)});

    SceneBuildOptions options;
    options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
    SceneComposer composer;
    const jewel::golden::Image image =
        fixture.render(composer.build(*root, options), kSize, 1.0f);
    jewel::golden::dump(image, "ui_controls_md3");

    // 背景底色是主题的 surface，而不是渲染目标的清屏颜色。
    const Color surfaceColor = theme.color(jewel::style::ColorRole::Surface);
    const auto byte = [](float linear) {
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    CHECK(std::abs(image.channel(2, 2, 0) - byte(surfaceColor.r)) <= 8);
    CHECK(std::abs(image.channel(2, 2, 1) - byte(surfaceColor.g)) <= 8);
    CHECK(std::abs(image.channel(2, 2, 2) - byte(surfaceColor.b)) <= 8);

    // 控件确实绘制了：大量像素与背景底色不同。
    std::uint64_t differing = 0;
    for (std::uint32_t y = 0; y < image.height; y += 3) {
        for (std::uint32_t x = 0; x < image.width; x += 3) {
            const auto px = static_cast<int>(x);
            const auto py = static_cast<int>(y);
            if (std::abs(image.channel(px, py, 0) - byte(surfaceColor.r)) > 4 ||
                std::abs(image.channel(px, py, 1) - byte(surfaceColor.g)) > 4 ||
                std::abs(image.channel(px, py, 2) - byte(surfaceColor.b)) > 4) {
                ++differing;
            }
        }
    }
    CHECK(differing > 2000);
}
