// Golden checks for the MD3 palette end to end: the pack's tokens become Theme
// brushes, travel through paint -> scene -> GPU and come back as pixels. A wrong hex,
// a dropped brush or a broken tonal tint shows up as a colour mismatch here, which is
// what "MD3 Light/Dark/HighContrast golden" verifies (design 08 §13).

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/scene_builder.hpp"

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

/// A page, a raised card and a primary chip: the three surfaces a control actually
/// fills, so the surface role, the tonal elevation and an accent colour are all
/// covered by one frame.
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

/// The three probes cover the same points in every scheme, so a scheme only changes
/// the expected colours.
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
    // A light scheme keeps the page near white and the accent violet.
    CHECK(image.channel(8, 8, 0) > 240);
    CHECK(image.channel(96, 96, 2) > image.channel(96, 96, 0));
    CHECK(image.channel(96, 96, 0) > image.channel(96, 96, 1));
    // The raised card is tinted towards the primary, never identical to the page.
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

    // The same roles in the light scheme resolve to different colours: this is what
    // catches a dark scheme that silently reuses the light table.
    const Theme light = Theme::light();
    CHECK(dark.color(ColorRole::Surface).r != light.color(ColorRole::Surface).r);
    CHECK(dark.color(ColorRole::Primary).r != light.color(ColorRole::Primary).r);
    CHECK(darkImage.channel(8, 8, 0) < 40);
    // The dark accent is a light lavender, so blue still wins over red and green.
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
    // High contrast paints the page pure white and the accent dark enough for white
    // text: far from the standard scheme's page and accent.
    CHECK(image.channel(8, 8, 0) == 255);
    CHECK(image.channel(8, 8, 1) == 255);
    CHECK(image.channel(8, 8, 2) == 255);
    CHECK(image.channel(96, 96, 0) < 120);
}
