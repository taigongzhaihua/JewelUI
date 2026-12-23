// 内置布局容器的黄金检查：场景由真实控件树构建，因此验证的是每个控件在屏幕上的
// 位置，而不只是布局产出的数字。

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/divider.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

#include <catch_amalgamated.hpp>

#include "support/design_guard.hpp"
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

TEST_CASE("A divider draws one hairline and honours its insets", "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    jewel::Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    // 表面打底，三段内容纵向排开：通栏横线、缩进横线、夹在文字之间的竖线。
    Ref<Widget> root = reconciler.mount(
        jewel::Border()
            .background(theme.brush(jewel::style::ColorRole::Surface))
            .children({Column().spacing(8.0f).padding(jewel::Thickness::all(8.0f)).children({
                Element(jewel::Divider()),
                Element(jewel::Divider().variant("inset")),
                jewel::Row().spacing(8.0f).children({
                    Element(jewel::TextBlock("左")),
                    Element(jewel::Divider().vertical(true)),
                    Element(jewel::TextBlock("右")),
                }),
            })}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{120.0f, 120.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 120.0f, 120.0f});

    const std::span<const Ref<Widget>> columns = root->children();
    REQUIRE(columns.size() == 1);
    const std::span<const Ref<Widget>> lines = columns[0]->children();
    REQUIRE(lines.size() == 3);
    REQUIRE(lines[2]->children().size() == 3);
    // `layoutBounds()` 是相对父控件的，因此把祖先的偏移累加起来才是屏幕坐标。
    const jewel::Rect columnBox = columns[0]->layoutBounds();
    const jewel::Rect rowBox = lines[2]->layoutBounds();
    const jewel::Rect verticalBox = lines[2]->children()[1]->layoutBounds();
    const auto world = [&columnBox](const jewel::Rect& box, const jewel::Rect& parent = {}) {
        return jewel::Rect{columnBox.x + parent.x + box.x, columnBox.y + parent.y + box.y,
                           box.width, box.height};
    };
    const jewel::Rect full = world(lines[0]->layoutBounds());
    const jewel::Rect inset = world(lines[1]->layoutBounds());
    const jewel::Rect vertical = world(verticalBox, rowBox);

    const jewel::golden::Image image = fixture.render(build(*root));
    jewel::golden::dump(image, "ui_divider");

    const Color surface = theme.color(jewel::style::ColorRole::Surface);
    const Color line = theme.color(jewel::style::ColorRole::OutlineVariant);
    const auto channel = [](const Color& color, int component) {
        const float linear = component == 0 ? color.r : (component == 1 ? color.g : color.b);
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    const auto closeTo = [&image, &channel](int x, int y, const Color& expected) {
        for (int component = 0; component < 3; ++component) {
            if (std::abs(pixel(image, x, y, component) - channel(expected, component)) > 6) {
                return false;
            }
        }
        return true;
    };

    // 通栏：越过父控件的内边距，一直画到父控件的两边（这里父控件就是整块 120 DIP 宽）。
    for (const int x : {1, 118}) {
        CHECK(closeTo(x, static_cast<int>(full.y), line));
    }
    // 缩进：落在父控件的内容区里，两端各留出父控件那 8 DIP 内边距的表面色。
    CHECK(closeTo(static_cast<int>(inset.x) - 2, static_cast<int>(inset.y), surface));
    CHECK(closeTo(static_cast<int>(inset.right()) + 1, static_cast<int>(inset.y), surface));
    CHECK(closeTo(static_cast<int>(inset.x) + 2, static_cast<int>(inset.y), line));
    // 竖线：只有 1 DIP 宽、落在那一列上，左右两侧还是表面色。列的位置可能带小数，
    // 因此这里比"明显比表面暗"，而不是比到令牌色的精确值。
    const int axis = static_cast<int>(vertical.x + vertical.width * 0.5f);
    const int middle = static_cast<int>(vertical.y + vertical.height * 0.5f);
    INFO("full=" << full.x << "," << full.y << " " << full.width << "x" << full.height
                 << " inset=" << inset.x << "," << inset.y << " vertical=" << vertical.x << ","
                 << vertical.y << " " << vertical.width << "x" << vertical.height);
    CHECK(pixel(image, axis, middle, 0) < 240);
    CHECK(closeTo(axis - 2, middle, surface));
    CHECK(closeTo(axis + 2, middle, surface));
}

TEST_CASE("A list item is a full-bleed row and only a selected item has a container",
          "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    jewel::Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    // 两行叠在表面上：未选中的单行项、选中的两行项。128 DIP 正好装下 56 + 72。
    Ref<Widget> root = reconciler.mount(
        jewel::Border()
            .background(theme.brush(jewel::style::ColorRole::Surface))
            .children({Column().children({
                Element(jewel::ListItem("收件箱").trailingText("24")),
                Element(jewel::ListItem("Wi-Fi").supportingText("已连接").selected(true)),
            })}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{128.0f, 128.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});

    REQUIRE(root->children().size() == 1);
    const Ref<Widget>& rows = root->children().front();
    REQUIRE(rows->children().size() == 2);
    const jewel::Rect plain = rows->children()[0]->layoutBounds();
    const jewel::Rect chosen = rows->children()[1]->layoutBounds();
    INFO("plain=" << plain.x << "," << plain.y << " " << plain.width << "x" << plain.height
                  << " chosen=" << chosen.x << "," << chosen.y << " " << chosen.width << "x"
                  << chosen.height);
    CHECK(plain.height == 56.0f);
    CHECK(chosen.height == 72.0f);

    const jewel::golden::Image image = fixture.render(build(*root));
    jewel::golden::dump(image, "ui_list_item");

    const Color surface = theme.color(jewel::style::ColorRole::Surface);
    const Color container = theme.color(jewel::style::ColorRole::SecondaryContainer);
    const auto channel = [](const Color& color, int component) {
        const float linear = component == 0 ? color.r : (component == 1 ? color.g : color.b);
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    const auto closeTo = [&image, &channel](int x, int y, const Color& expected) {
        for (int component = 0; component < 3; ++component) {
            if (std::abs(pixel(image, x, y, component) - channel(expected, component)) > 6) {
                return false;
            }
        }
        return true;
    };
    // 文字是有墨的：在文字区域里找至少一个与底色不同的像素。
    const auto hasInk = [&image, &closeTo, &surface](const jewel::Rect& box) {
        for (int y = static_cast<int>(box.y); y < static_cast<int>(box.bottom()); y += 2) {
            for (int x = static_cast<int>(box.x); x < static_cast<int>(box.right()); x += 2) {
                if (!closeTo(x, y, surface)) {
                    return true;
                }
            }
        }
        return false;
    };

    // 未选中：整行就是表面色，只有文字有墨。左侧 16 DIP 的内边距是量容器最稳的地方——
    // 那里既没有前置内容也没有文字。
    CHECK(closeTo(static_cast<int>(plain.x) + 8, static_cast<int>(plain.y + 28.0f), surface));
    CHECK(closeTo(static_cast<int>(plain.right()) - 8, static_cast<int>(plain.y + 28.0f),
                  surface));
    CHECK(hasInk(jewel::Rect{plain.x + 16.0f, plain.y + 16.0f, plain.width - 32.0f, 24.0f}));
    // 选中：容器是 `secondary-container`，从行首通栏画到行尾。
    CHECK(closeTo(static_cast<int>(chosen.x) + 8, static_cast<int>(chosen.y + 36.0f),
                  container));
    CHECK(closeTo(static_cast<int>(chosen.right()) - 8, static_cast<int>(chosen.y + 36.0f),
                  container));
    CHECK(hasInk(jewel::Rect{chosen.x + 16.0f, chosen.y + 12.0f, chosen.width - 32.0f, 48.0f}));
}

TEST_CASE("A list draws one inset hairline between its rows", "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    jewel::Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    // 两行叠在表面上：一条 1 DIP 的分隔线夹在中间，两端各内缩 16 DIP；最后一行没有线。
    // 只有两行（112 DIP）才整段落在 128×128 的渲染目标里，像素才探得到。
    Ref<Widget> root = reconciler.mount(
        jewel::Border()
            .background(theme.brush(jewel::style::ColorRole::Surface))
            .children({Element(jewel::List().source(jewel::rowsSource({
                Element(jewel::ListItem("收件箱").trailingText("24")),
                Element(jewel::ListItem("已加星标")),
            })))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{128.0f, 128.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});

    REQUIRE(root->children().size() == 1);
    const Ref<Widget>& list = root->children().front();
    // 列表是组件：它的产出是一个装着两行的 `Column`。
    REQUIRE(list->children().size() == 1);
    const Ref<Widget>& strip = list->children().front();
    REQUIRE(strip->children().size() == 2);
    const jewel::Rect first = strip->children()[0]->layoutBounds();
    const jewel::Rect last = strip->children()[1]->layoutBounds();
    INFO("first=" << first.y << " " << first.height << " last=" << last.y);
    // 56 DIP 的行紧贴着下一行：分隔线画在行**内部**，不占高度。
    CHECK(first.height == 56.0f);
    CHECK(last.y == 56.0f);

    const jewel::golden::Image image = fixture.render(build(*root));
    jewel::golden::dump(image, "ui_list");

    const Color surface = theme.color(jewel::style::ColorRole::Surface);
    const Color line = theme.color(jewel::style::ColorRole::OutlineVariant);
    const auto channel = [](const Color& color, int component) {
        const float linear = component == 0 ? color.r : (component == 1 ? color.g : color.b);
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    // 分隔线贴着行底（最后 1 DIP）：像素行的下标因此是 `bottom - 1`。
    const int y = static_cast<int>(first.bottom()) - 1;
    CHECK(pixel(image, 64, y, 0) < channel(surface, 0) - 8);
    // 两端各 16 DIP 以内还是表面色：线是内缩的。
    CHECK(std::abs(pixel(image, 8, y, 0) - channel(surface, 0)) <= 4);
    CHECK(std::abs(pixel(image, 120, y, 0) - channel(surface, 0)) <= 4);
    // 线的颜色是 `outline-variant`（灰调、比表面暗）。
    CHECK(pixel(image, 64, y, 0) > channel(line, 0) - 40);
    // 最后一行底下不该有线。
    CHECK(std::abs(pixel(image, 64, static_cast<int>(last.bottom()) - 1, 0) -
                   channel(surface, 0)) <= 4);
}

TEST_CASE("A virtualizing repeat paints only the window and shifts it with the scroll offset",
          "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    // 1000 行、行距 32、视口 128×128：一屏 4 行 + 半行，其余行从未实例化。
    // 行色按下标循环三种，因此"屏幕最上面那一行是谁"可以直接从颜色读出来。
    const Color palette[3] = {Color::fromArgb(0xFFFF0000), Color::fromArgb(0xFF00FF00),
                              Color::fromArgb(0xFF0000FF)};
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 1000; ++index) {
        items.add(index);
    }
    jewel::Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(
            jewel::Repeat()
                .source(jewel::itemsSource(items, [&palette](int value, std::size_t) {
                    jewel::Border row;
                    // 只给高度：宽度由重复器按视口给它（行必须撑满视口），这也正是
                    // 这里要验的那件事。
                    row.minHeight(32.0f);
                    row.background(SolidBrush{palette[static_cast<std::size_t>(value) % 3u]});
                    return std::move(row) | jewel::properties::Key << std::to_string(value);
                }))
                .itemExtent(32.0f)
                .overscan(1)))),
        dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    const auto relayout = [&root, &reconciler] {
        jewel::detail::measureWidget(*root, jewel::Size{128.0f, 128.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});
        reconciler.pumpRebuilds(*root);
        jewel::detail::measureWidget(*root, jewel::Size{128.0f, 128.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 128.0f, 128.0f});
    };
    relayout();
    // 滚动范围仍是全量高度：虚拟化不改可见几何。
    CHECK(viewer->scrollExtent().height == Catch::Approx(1000.0f * 32.0f));

    const jewel::golden::Image top = fixture.render(build(*root));
    jewel::golden::dump(top, "ui_virtual_list");
    const auto channel = [](const Color& color, int component) {
        const float linear = component == 0 ? color.r : (component == 1 ? color.g : color.b);
        return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
    };
    const auto closeTo = [&top, &channel](int x, int y, const Color& expected) {
        for (int component = 0; component < 3; ++component) {
            if (std::abs(pixel(top, x, y, component) - channel(expected, component)) > 6) {
                return false;
            }
        }
        return true;
    };
    // 第 0..3 行各占 32 DIP，颜色分别是调色板的第 0..2、0 项。
    CHECK(closeTo(64, 8, palette[0]));
    CHECK(closeTo(64, 40, palette[1]));
    CHECK(closeTo(64, 72, palette[2]));
    CHECK(closeTo(64, 104, palette[0]));

    // 滚到第 500 行：屏幕上最上面那一行换成它，说明行是按偏移摆放的、不是堆在顶上。
    viewer->scrollTo(jewel::Point{0.0f, 500.0f * 32.0f});
    relayout();
    const jewel::golden::Image scrolled = fixture.render(build(*root));
    jewel::golden::dump(scrolled, "ui_virtual_list_scrolled");
    const auto closeToAt = [&scrolled, &channel](int x, int y, const Color& expected) {
        for (int component = 0; component < 3; ++component) {
            if (std::abs(pixel(scrolled, x, y, component) - channel(expected, component)) > 6) {
                return false;
            }
        }
        return true;
    };
    // 500 % 3 = 2：视口顶端是调色板第 2 项，再往下循环。
    CHECK(closeToAt(64, 8, palette[2]));
    CHECK(closeToAt(64, 40, palette[0]));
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
