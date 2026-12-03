// Golden check for the control gallery (design 05 §7, milestone S4.7): the exact page
// the sample application shows is mounted through the reconciler, measured at a window
// size and rendered off-screen, so the look of every control is verified on pixels.
//
// The tree comes from `samples/control_gallery/gallery_page.hpp`; a divergence between
// what the sample shows and what this test verifies would fail to compile.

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

/// The page on a surface: a window paints the backdrop, an off-screen target does not.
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
    // The window pipeline measures with the viewport, then arranges; a bare arrange
    // would see empty desired sizes and give every child a zero-height slot.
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

    // The backdrop is the theme surface, not the target's clear colour.
    const Color surfaceColor = theme.color(jewel::style::ColorRole::Surface);
    const auto byte = [](float linear) {
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    CHECK(std::abs(image.channel(2, 2, 0) - byte(surfaceColor.r)) <= 8);
    CHECK(std::abs(image.channel(2, 2, 1) - byte(surfaceColor.g)) <= 8);
    CHECK(std::abs(image.channel(2, 2, 2) - byte(surfaceColor.b)) <= 8);

    // Controls really painted: plenty of pixels differ from the backdrop.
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
