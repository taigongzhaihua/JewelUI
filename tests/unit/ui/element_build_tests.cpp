// 声明式构建入口：用构建器表达式搭建的树，必须与命令式路径协调成相同的
// 保留控件、得到相同的几何结果，这正是 `Row().spacing(8).children({...})`
// 成为主要 API 的原因。

#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_bar.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/panel.hpp>

#include <catch_amalgamated.hpp>

#include "ui/element_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_factory.hpp"

using jewel::Canvas;
using jewel::Column;
using jewel::Dock;
using jewel::DockSide;
using jewel::Element;
using jewel::Grid;
using jewel::GridLength;
using jewel::LayoutEngine;
using jewel::Rect;
using jewel::Ref;
using jewel::Row;
using jewel::ScrollBar;
using jewel::ScrollBarVisibility;
using jewel::ScrollViewer;
using jewel::Size;
using jewel::Stack;
using jewel::Thickness;
using jewel::Widget;
using jewel::Wrap;
using jewel::detail::Reconciler;
using jewel::detail::ReconcileStats;
using jewel::detail::WidgetFactoryRegistry;

namespace {

// 断言两棵子树最终落在完全相同的位置。
void expectSameGeometry(const Widget& lhs, const Widget& rhs) {
    CHECK(lhs.layoutBounds() == rhs.layoutBounds());
    REQUIRE(lhs.children().size() == rhs.children().size());
    for (std::size_t index = 0; index < lhs.children().size(); ++index) {
        expectSameGeometry(*lhs.children()[index], *rhs.children()[index]);
    }
}

Ref<Widget> mount(const Element& element, jewel::Dispatcher& dispatcher) {
    Reconciler reconciler;
    Ref<Widget> widget = reconciler.mount(element, dispatcher);
    REQUIRE(widget);
    return widget;
}

} // namespace

TEST_CASE("A declarative Row reconciles into the retained tree it describes", "[elementbuild]") {
    jewel::Dispatcher dispatcher;

    // 声明式：使用构建器表达式，不涉及调度器，再转换为 `Element`。
    const Element tree = Row()
                             .spacing(8.0f)
                             .padding(Thickness::all(4.0f))
                             .children({
                                 Column().minWidth(10.0f).minHeight(20.0f),
                                 Column().minWidth(30.0f).minHeight(5.0f),
                             });
    REQUIRE(tree.isValid());
    CHECK(tree.type() == Row::typeTag());
    CHECK(tree.children().size() == 2);

    // 保留式：手工搭建同样的内容。
    Ref<Row> retained(new Row(dispatcher));
    retained->spacing(8.0f).padding(Thickness::all(4.0f));
    Ref<Column> first(new Column(dispatcher));
    Ref<Column> second(new Column(dispatcher));
    first->minWidth(10.0f).minHeight(20.0f);
    second->minWidth(30.0f).minHeight(5.0f);
    retained->add(first).add(second);

    Ref<Widget> mounted = mount(tree, dispatcher);
    auto* row = dynamic_cast<Row*>(mounted.get());
    REQUIRE(row != nullptr);
    CHECK(row->spacing() == 8.0f);
    CHECK(row->childCount() == 2);
    CHECK(row->padding() == Thickness::all(4.0f));

    LayoutEngine engine;
    engine.layout(*retained, Size{100.0f, 100.0f});
    engine.layout(*mounted, Size{100.0f, 100.0f});
    expectSameGeometry(*retained, *mounted);

    // 该行确实完成了布局：4 内边距 + 10 + 8 间距 + 30。
    CHECK(mounted->children()[1]->layoutBounds().x == 22.0f);
}

TEST_CASE("Grid::cell carries the attached placement through the element", "[elementbuild]") {
    jewel::Dispatcher dispatcher;

    const Element tree =
        Grid()
            .columns({GridLength::pixels(20.0f), GridLength::star(2.0f), GridLength::star()})
            .rows({GridLength::pixels(10.0f), GridLength::star()})
            .columnSpacing(4.0f)
            .children({
                Grid::cell(Column().minWidth(5.0f).minHeight(5.0f), 0, 0, 1, 3),
                Grid::cell(Column().minWidth(5.0f).minHeight(5.0f), 1, 1, 1, 2),
            });

    Ref<Widget> mounted = mount(tree, dispatcher);
    auto* grid = dynamic_cast<Grid*>(mounted.get());
    REQUIRE(grid != nullptr);
    REQUIRE(grid->children().size() == 2);

    // 附加属性传到了挂载后的子控件，而不只停留在元素上。
    const Ref<Widget>& header = grid->children()[0];
    const Ref<Widget>& body = grid->children()[1];
    CHECK(Grid::row(*header) == 0);
    CHECK(Grid::column(*header) == 0);
    CHECK(Grid::columnSpan(*header) == 3);
    CHECK(Grid::row(*body) == 1);
    CHECK(Grid::column(*body) == 1);
    CHECK(Grid::columnSpan(*body) == 2);

    LayoutEngine engine;
    engine.layout(*grid, Size{100.0f, 60.0f});
    // 20 固定 + 4 间隔，其余 76 由两个星号列按 2:1 分配。
    CHECK(header->layoutBounds() == (Rect{0.0f, 0.0f, 100.0f, 10.0f}));
    CHECK(body->layoutBounds().width == Catch::Approx(76.0f));
    CHECK(body->layoutBounds().y == 10.0f);
}

TEST_CASE("Dock and Canvas declarative placement matches the attached properties",
          "[elementbuild]") {
    jewel::Dispatcher dispatcher;

    const Element dockTree = Dock().children({Dock::dock(Column().minHeight(10.0f), DockSide::Top),
                                              Dock::dock(Column(), DockSide::Fill)});
    Ref<Widget> docked = mount(dockTree, dispatcher);
    REQUIRE(docked->children().size() == 2);
    CHECK(Dock::side(*docked->children()[0]) == DockSide::Top);
    CHECK(Dock::side(*docked->children()[1]) == DockSide::Fill);

    const Element canvasTree =
        Canvas().children({Canvas::place(Column().minWidth(20.0f).minHeight(10.0f), 12.0f, 6.0f)});
    Ref<Widget> canvas = mount(canvasTree, dispatcher);
    REQUIRE(canvas->children().size() == 1);
    CHECK(Canvas::left(*canvas->children()[0]) == 12.0f);
    CHECK(Canvas::top(*canvas->children()[0]) == 6.0f);

    LayoutEngine engine;
    engine.layout(*canvas, Size{100.0f, 100.0f});
    CHECK(canvas->children()[0]->layoutBounds() == (Rect{12.0f, 6.0f, 20.0f, 10.0f}));
}

TEST_CASE("Visual properties travel with the element", "[elementbuild]") {
    jewel::Dispatcher dispatcher;

    const Element tree = Column()
                             .spacing(4.0f)
                             .margin(Thickness::all(2.0f))
                             .padding(Thickness::all(3.0f))
                             .minWidth(40.0f)
                             .horizontalAlignment(jewel::HorizontalAlignment::Center)
                             .opacity(0.5f)
                             .children({
                                 Column().minHeight(10.0f),
                             });

    Ref<Widget> mounted = mount(tree, dispatcher);
    CHECK(mounted->margin() == Thickness::all(2.0f));
    CHECK(mounted->padding() == Thickness::all(3.0f));
    CHECK(mounted->minWidth() == 40.0f);
    CHECK(mounted->horizontalAlignment() == jewel::HorizontalAlignment::Center);
    CHECK(mounted->opacity() == 0.5f);

    LayoutEngine engine;
    engine.layout(*mounted, Size{100.0f, 100.0f});
    // 以 40 DIP 的最小宽度居中，而不是拉伸到 100。
    CHECK(mounted->layoutBounds().width == Catch::Approx(40.0f));
}

TEST_CASE("Reconciling a rebuilt declaration patches instead of remounting", "[elementbuild]") {
    jewel::Dispatcher dispatcher;
    Reconciler reconciler;

    const auto build = [](float spacing) -> Element {
        return Row().spacing(spacing).children({Column().minWidth(10.0f)});
    };

    Ref<Widget> mounted = reconciler.mount(build(8.0f), dispatcher);
    REQUIRE(mounted);
    auto* row = dynamic_cast<Row*>(mounted.get());
    REQUIRE(row != nullptr);
    CHECK(row->spacing() == 8.0f);
    const Ref<Widget> child = row->children()[0];

    // 再次应用相同的声明：没有挂载、卸载或移动。
    const ReconcileStats same = reconciler.reconcile(build(8.0f), *row);
    CHECK(same.mounted == 0);
    CHECK(same.unmounted == 0);
    CHECK(same.moved == 0);
    CHECK(row->children().size() == 1);
    CHECK(row->children()[0] == child);
    CHECK(row->spacing() == 8.0f);

    // 属性变化时原地修补保留控件。
    const ReconcileStats changed = reconciler.reconcile(build(12.0f), *row);
    CHECK(changed.mounted == 0);
    CHECK(row->children()[0] == child);
    CHECK(row->spacing() == 12.0f);
}

TEST_CASE("ScrollViewer and Wrap expose their properties declaratively", "[elementbuild]") {    jewel::Dispatcher dispatcher;

    const Element viewerTree = ScrollViewer()
                                   .verticalScrollBarVisibility(ScrollBarVisibility::Hidden)
                                   .horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
                                   .scrollBarThickness(6.0f)
                                   .content(Column().minHeight(300.0f));
    Ref<Widget> viewer = mount(viewerTree, dispatcher);
    auto* scroller = dynamic_cast<ScrollViewer*>(viewer.get());
    REQUIRE(scroller != nullptr);
    CHECK(scroller->verticalScrollBarVisibility() == ScrollBarVisibility::Hidden);
    CHECK(scroller->horizontalScrollBarVisibility() == ScrollBarVisibility::Disabled);
    CHECK(scroller->scrollBarThickness() == 6.0f);

    const Element wrapTree = Wrap().spacing(5.0f).lineSpacing(2.0f).children({});
    Ref<Widget> wrap = mount(wrapTree, dispatcher);
    auto* panel = dynamic_cast<Wrap*>(wrap.get());
    REQUIRE(panel != nullptr);
    CHECK(panel->spacing() == 5.0f);
    CHECK(panel->lineSpacing() == 2.0f);
}

TEST_CASE("ScrollBar thickness comes from the design pack until it is set", "[elementbuild]") {
    jewel::Dispatcher dispatcher;
    // 厚度是滚动条自己的属性：包给默认值，显式设置后以设置为准。
    ScrollBar bar(dispatcher);
    const float fromPack = bar.thickness();
    CHECK(fromPack > 0.0f);
    bar.thickness(6.0f);
    CHECK(bar.thickness() == 6.0f);
}

TEST_CASE("Built-in controls describe their own factory", "[elementbuild]") {
    jewel::Dispatcher dispatcher;
    WidgetFactoryRegistry registry;

    // 内建控件不再进"所有控件"的中央注册表：它们各自声明怎么再建一个，元素快照时带上。
    // 这样只有被代码写到的类型才会被链接进来，没被命名的控件可以被链接器裁掉。
    CHECK(registry.size() == 0);
    CHECK_FALSE(registry.contains(Grid::typeTag()));

    const Element element = Element(Grid());
    const jewel::detail::ElementData::Factory factory =
        jewel::detail::ElementAccess::factory(element);
    REQUIRE(factory.create != nullptr);
    CHECK(factory.type == Grid::typeTag());

    Ref<Widget> created = factory.create(dispatcher);
    REQUIRE(created);
    CHECK(created->typeId() == Grid::typeTag());
    CHECK(created->isAttached());
    CHECK(created->checkAccess());
}

TEST_CASE("An inherited factory is dropped when it builds the wrong type", "[elementbuild]") {
    // 子类会继承基类的 `instanceFactory()` 覆盖，可它造出来的是基类（测试替身、需要
    // 构造参数的子类都会踩到）。快照时比对类型并丢掉这种工厂，否则会静默挂上错误类型。
    struct FakeColumn final : public Column {
        explicit FakeColumn(int value) : value_(value) {}
        static jewel::TypeId typeTag() noexcept { return typeIdOf<FakeColumn>(); }
        jewel::TypeId typeId() const noexcept override { return typeTag(); }

    private:
        int value_ = 0;
    };

    const Element inherited = Element(FakeColumn(7));
    CHECK(jewel::detail::ElementAccess::factory(inherited).create == nullptr);
    CHECK(inherited.type() == FakeColumn::typeTag());

    // 自己声明了工厂的类型，元素带的就是它自己的工厂，而且类型必须对得上。
    const Element check = Element(Grid());
    const jewel::detail::ElementData::Factory factory =
        jewel::detail::ElementAccess::factory(check);
    REQUIRE(factory.create != nullptr);
    CHECK(factory.type == Grid::typeTag());
}
