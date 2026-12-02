// The declarative build surface: a tree built with builder expressions must
// reconcile into the same retained widgets and the same geometry as the imperative
// path, which is what makes `Row().spacing(8).children({...})` the primary API.

#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/panel.hpp>

#include <catch_amalgamated.hpp>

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

/// Asserts that two subtrees ended up in exactly the same place.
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

    // Declarative: builder expressions, no dispatcher, converted to Element.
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

    // Retained: the same thing built by hand.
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

    // The row really did lay out: 4 padding + 10 + 8 spacing + 30.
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

    // The attachments reached the mounted children, not the element only.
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
    // 20 fixed + 4 gap + two star columns sharing the remaining 76 as 2:1.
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
    // Centred at its 40 DIP minimum instead of stretched across the 100.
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

    // The same declaration again: nothing is mounted, unmounted or moved.
    const ReconcileStats same = reconciler.reconcile(build(8.0f), *row);
    CHECK(same.mounted == 0);
    CHECK(same.unmounted == 0);
    CHECK(same.moved == 0);
    CHECK(row->children().size() == 1);
    CHECK(row->children()[0] == child);
    CHECK(row->spacing() == 8.0f);

    // A changed property patches the retained widget in place.
    const ReconcileStats changed = reconciler.reconcile(build(12.0f), *row);
    CHECK(changed.mounted == 0);
    CHECK(row->children()[0] == child);
    CHECK(row->spacing() == 12.0f);
}

TEST_CASE("ScrollViewer and Wrap expose their properties declaratively", "[elementbuild]") {
    jewel::Dispatcher dispatcher;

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

TEST_CASE("Built-in containers are mountable without registering them", "[elementbuild]") {
    jewel::Dispatcher dispatcher;
    WidgetFactoryRegistry registry;

    // An empty registry still knows the built-in controls.
    CHECK(registry.contains(Grid::typeTag()));
    CHECK(registry.nameOf(Stack::typeTag()) == "Stack");
    CHECK(registry.nameOf(Canvas::typeTag()) == "Canvas");

    Ref<Widget> created = registry.create(Grid::typeTag(), dispatcher);
    REQUIRE(created);
    CHECK(created->typeId() == Grid::typeTag());
    CHECK(created->isAttached());
    CHECK(created->checkAccess());
}
