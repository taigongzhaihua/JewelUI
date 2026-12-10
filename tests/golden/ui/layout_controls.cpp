// 内置布局容器的黄金检查：场景由真实控件树构建，因此验证的是每个控件在屏幕上的
// 位置，而不只是布局产出的数字。

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

using jewel::Brush;
using jewel::Color;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Element;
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

// 读取渲染像素的某个通道值，取值 0..255。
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

    // 第一个子控件覆盖 0..15 行，16..23 的间隔保持空白，绿色从 24 开始。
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
    // 模板化控件要先挂载（并进入「已加载」状态），正文容器与滚动条才会展开。
    jewel::detail::Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(Element(ScrollViewer()), dispatcher);
    REQUIRE(mounted);
    jewel::detail::WidgetAccess::setLoaded(*mounted, true);
    auto* viewer = dynamic_cast<ScrollViewer*>(mounted.get());
    REQUIRE(viewer != nullptr);
    viewer->templateOverride(jewel::ControlTemplate{});

    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    // 设为隐藏：内容照常滚动，但不占用视口空间显示滚动条。
    viewer->verticalScrollBarVisibility(ScrollBarVisibility::Hidden);

    Ref<Column> content(new Column(dispatcher));
    Ref<PaintProbe> top(
        new PaintProbe(dispatcher, Size{128.0f, 64.0f}, opaque(Color::fromArgb(0xFFFF0000))));
    Ref<PaintProbe> middle(
        new PaintProbe(dispatcher, Size{128.0f, 64.0f}, opaque(Color::fromArgb(0xFF00FF00))));
    Ref<PaintProbe> bottom(
        new PaintProbe(dispatcher, Size{128.0f, 64.0f}, opaque(Color::fromArgb(0xFF0000FF))));
    content->add(top).add(middle).add(bottom);
    viewer->content(content);
    jewel::LayoutEngine engine;
    REQUIRE(engine.layout(*mounted, Size{128.0f, 128.0f}).isValid());

    // 未滚动时视口显示的是最上面的子控件。
    const jewel::golden::Image before = fixture.render(build(*mounted));
    jewel::golden::dump(before, "layout_scroll_before");
    CHECK(pixel(before, 32, 8, 0) > 200);
    CHECK(pixel(before, 32, 8, 1) < 60);

    // 滚动一个子控件的高度即可让第二个进入视野。
    viewer->scrollTo(jewel::Point{0.0f, 64.0f});
    REQUIRE(engine.layout(*mounted, Size{128.0f, 128.0f}).isValid());
    const jewel::golden::Image middleImage = fixture.render(build(*mounted));
    jewel::golden::dump(middleImage, "layout_scroll_middle");
    CHECK(pixel(middleImage, 32, 8, 1) > 200);
    CHECK(pixel(middleImage, 32, 8, 0) < 60);

    // 偏移量被夹到 extent - viewport，画面最终停在最后一个子控件上。
    viewer->scrollTo(jewel::Point{0.0f, 1000.0f});
    REQUIRE(engine.layout(*mounted, Size{128.0f, 128.0f}).isValid());
    const jewel::golden::Image after = fixture.render(build(*mounted));
    jewel::golden::dump(after, "layout_scroll_after");
    CHECK(pixel(after, 32, 120, 2) > 200);
    CHECK(pixel(after, 32, 120, 0) < 60);
}
