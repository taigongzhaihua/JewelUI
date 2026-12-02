// Golden checks for the built-in layout containers: the scene is built from a real
// widget tree, so what is verified is where each control ends up on screen, not just
// the numbers the layout produced.

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/scene_builder.hpp"

using jewel::Brush;
using jewel::Color;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Grid;
using jewel::GridLength;
using jewel::Ref;
using jewel::ScrollBarVisibility;
using jewel::ScrollViewer;
using jewel::Size;
using jewel::SolidBrush;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;
using jewel::test::PaintProbe;

namespace {

Brush opaque(Color color) {
    return SolidBrush{color};
}

jewel::render::SceneSnapshot build(Widget& root) {
    SceneBuildOptions options;
    options.viewport = {static_cast<float>(jewel::golden::kTargetSize),
                        static_cast<float>(jewel::golden::kTargetSize)};
    SceneComposer composer;
    return composer.build(root, options);
}

/// Channel of a rendered pixel, in 0..255.
int pixel(const jewel::golden::Image& image, int x, int y, int component) {
    return image.channel(x, y, component);
}

} // namespace

TEST_CASE("A Column leaves the spacing gap empty", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Column root(dispatcher);
    root.spacing(8.0f);
    Ref<PaintProbe> red(
        new PaintProbe(dispatcher, Size{64.0f, 16.0f}, opaque(Color::fromArgb(0xFFFF0000))));
    Ref<PaintProbe> green(
        new PaintProbe(dispatcher, Size{64.0f, 16.0f}, opaque(Color::fromArgb(0xFF00FF00))));
    root.add(red).add(green);
    jewel::LayoutEngine engine;
    REQUIRE(engine.layout(root, Size{128.0f, 128.0f}).isValid());

    const jewel::golden::Image image = fixture.render(build(root));
    jewel::golden::dump(image, "layout_column");

    // The first child covers rows 0..15, the gap 16..23 stays clear, green starts at 24.
    CHECK(pixel(image, 8, 8, 0) > 200);
    CHECK(pixel(image, 8, 8, 1) < 60);
    CHECK(image.mask(8, 20) < 0.05f);
    CHECK(pixel(image, 8, 32, 1) > 200);
    CHECK(pixel(image, 8, 32, 0) < 60);
}

TEST_CASE("Grid star columns split the width evenly", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Grid grid(dispatcher);
    grid.columns({GridLength::star(), GridLength::star()});
    grid.rows({GridLength::pixels(32.0f)});

    Ref<PaintProbe> red(
        new PaintProbe(dispatcher, Size{64.0f, 32.0f}, opaque(Color::fromArgb(0xFFFF0000))));
    Ref<PaintProbe> blue(
        new PaintProbe(dispatcher, Size{64.0f, 32.0f}, opaque(Color::fromArgb(0xFF0000FF))));
    grid.add(red).add(blue);
    Grid::column(*blue, 1);
    jewel::LayoutEngine engine;
    REQUIRE(engine.layout(grid, Size{128.0f, 128.0f}).isValid());

    const jewel::golden::Image image = fixture.render(build(grid));
    jewel::golden::dump(image, "layout_grid_star");

    CHECK(pixel(image, 16, 8, 0) > 200);
    CHECK(pixel(image, 16, 8, 2) < 60);
    CHECK(pixel(image, 96, 8, 2) > 200);
    CHECK(pixel(image, 96, 8, 0) < 60);
}

TEST_CASE("A scrolled ScrollViewer shows the content it was scrolled to", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    ScrollViewer viewer(dispatcher);
    viewer.horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    // Hidden: the content scrolls, no bar consumes viewport space.
    viewer.verticalScrollBarVisibility(ScrollBarVisibility::Hidden);

    Ref<Column> content(new Column(dispatcher));
    Ref<PaintProbe> top(
        new PaintProbe(dispatcher, Size{128.0f, 64.0f}, opaque(Color::fromArgb(0xFFFF0000))));
    Ref<PaintProbe> middle(
        new PaintProbe(dispatcher, Size{128.0f, 64.0f}, opaque(Color::fromArgb(0xFF00FF00))));
    Ref<PaintProbe> bottom(
        new PaintProbe(dispatcher, Size{128.0f, 64.0f}, opaque(Color::fromArgb(0xFF0000FF))));
    content->add(top).add(middle).add(bottom);
    viewer.content(content);
    jewel::LayoutEngine engine;
    REQUIRE(engine.layout(viewer, Size{128.0f, 128.0f}).isValid());

    // Without scrolling the top child is what the viewport shows.
    const jewel::golden::Image before = fixture.render(build(viewer));
    jewel::golden::dump(before, "layout_scroll_before");
    CHECK(pixel(before, 32, 8, 0) > 200);
    CHECK(pixel(before, 32, 8, 1) < 60);

    // Scrolling by one child height brings the second one into view.
    viewer.scrollTo(jewel::Point{0.0f, 64.0f});
    REQUIRE(engine.layout(viewer, Size{128.0f, 128.0f}).isValid());
    const jewel::golden::Image middleImage = fixture.render(build(viewer));
    jewel::golden::dump(middleImage, "layout_scroll_middle");
    CHECK(pixel(middleImage, 32, 8, 1) > 200);
    CHECK(pixel(middleImage, 32, 8, 0) < 60);

    // The offset is clamped to extent - viewport, so the last child ends the view.
    viewer.scrollTo(jewel::Point{0.0f, 1000.0f});
    REQUIRE(engine.layout(viewer, Size{128.0f, 128.0f}).isValid());
    const jewel::golden::Image after = fixture.render(build(viewer));
    jewel::golden::dump(after, "layout_scroll_after");
    CHECK(pixel(after, 32, 120, 2) > 200);
    CHECK(pixel(after, 32, 120, 0) < 60);
}
