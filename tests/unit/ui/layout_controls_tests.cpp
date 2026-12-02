#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/panel.hpp>

#include <catch_amalgamated.hpp>
#include <limits>
#include <vector>

#include "support/ui_probes.hpp"
#include "ui/input_internal.hpp"

using jewel::Canvas;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Dock;
using jewel::DockSide;
using jewel::Grid;
using jewel::GridLength;
using jewel::LayoutEngine;
using jewel::LayoutStats;
using jewel::Panel;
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
using jewel::test::FixedSizeWidget;

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

Ref<FixedSizeWidget> leaf(Dispatcher& dispatcher, Size size) {
    return Ref<FixedSizeWidget>(new FixedSizeWidget(dispatcher, size));
}

/// Runs the two pass protocol over `root` for a box of `available`.
void layout(Widget& root, Size available) {
    jewel::detail::measureWidget(root, available);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, available.width, available.height});
}

/// Delivers one pointer event straight to `widget` at `phase`.
void sendWheel(Widget& widget,
               float notches,
               jewel::RoutingPhase phase = jewel::RoutingPhase::Target) {
    jewel::PointerEventArgs args;
    args.action = jewel::PointerAction::Wheel;
    args.phase = phase;
    args.target = &widget;
    args.wheelDelta = notches;
    jewel::detail::InputAccess::dispatchPointer(widget, args);
}

void sendKey(Widget& widget, jewel::KeyCode code) {
    jewel::KeyEventArgs args;
    args.action = jewel::KeyAction::Down;
    args.phase = jewel::RoutingPhase::Target;
    args.target = &widget;
    args.code = code;
    jewel::detail::InputAccess::dispatchKey(widget, args);
}

} // namespace

TEST_CASE("Column stacks children along the main axis", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Column column(dispatcher);
    column.spacing(4.0f);
    Ref<FixedSizeWidget> first = leaf(dispatcher, Size{10.0f, 20.0f});
    Ref<FixedSizeWidget> second = leaf(dispatcher, Size{30.0f, 30.0f});
    Ref<FixedSizeWidget> third = leaf(dispatcher, Size{20.0f, 10.0f});
    column.add(first).add(second).add(third);

    layout(column, Size{100.0f, 100.0f});

    // Height is the sum plus the two gaps; width is the widest child.
    CHECK(column.desiredSize() == (Size{30.0f, 20.0f + 30.0f + 10.0f + 8.0f}));
    // The cross axis is the whole content box, so stretched children fill it.
    CHECK(first->layoutBounds() == (Rect{0.0f, 0.0f, 100.0f, 20.0f}));
    CHECK(second->layoutBounds() == (Rect{0.0f, 24.0f, 100.0f, 30.0f}));
    CHECK(third->layoutBounds() == (Rect{0.0f, 58.0f, 100.0f, 10.0f}));
}

TEST_CASE("Row keeps natural widths along the main axis", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Row row(dispatcher);
    row.spacing(10.0f);
    Ref<FixedSizeWidget> first = leaf(dispatcher, Size{40.0f, 10.0f});
    Ref<FixedSizeWidget> second = leaf(dispatcher, Size{20.0f, 30.0f});
    row.add(first).add(second);

    layout(row, Size{200.0f, 60.0f});

    CHECK(row.desiredSize() == (Size{70.0f, 30.0f}));
    CHECK(first->layoutBounds() == (Rect{0.0f, 0.0f, 40.0f, 60.0f}));
    CHECK(second->layoutBounds() == (Rect{50.0f, 0.0f, 20.0f, 60.0f}));
}

TEST_CASE("Linear panels never squeeze children along their axis", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Row row(dispatcher);
    row.add(leaf(dispatcher, Size{40.0f, 10.0f})).add(leaf(dispatcher, Size{40.0f, 10.0f}));

    // A zero or infinite constraint changes nothing: the main axis is unbounded, so
    // the panel always reports the sum and lets the parent clip or scroll.
    layout(row, Size{0.0f, 0.0f});
    CHECK(row.desiredSize() == (Size{80.0f, 10.0f}));

    layout(row, Size{kUnbounded, kUnbounded});
    CHECK(row.desiredSize() == (Size{80.0f, 10.0f}));

    Column column(dispatcher);
    column.add(leaf(dispatcher, Size{10.0f, 30.0f})).add(leaf(dispatcher, Size{10.0f, 20.0f}));
    layout(column, Size{0.0f, 0.0f});
    CHECK(column.desiredSize() == (Size{10.0f, 50.0f}));

    // Invisible children take no space and no gap.
    column.childAt(1)->visible(false);
    layout(column, Size{0.0f, 0.0f});
    CHECK(column.desiredSize() == (Size{10.0f, 30.0f}));
}

TEST_CASE("Stack overlaps every child in the content box", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Stack stack(dispatcher);
    Ref<FixedSizeWidget> small = leaf(dispatcher, Size{20.0f, 10.0f});
    Ref<FixedSizeWidget> large = leaf(dispatcher, Size{30.0f, 40.0f});
    stack.add(small).add(large);

    layout(stack, Size{100.0f, 100.0f});

    CHECK(stack.desiredSize() == (Size{30.0f, 40.0f}));
    CHECK(small->layoutBounds() == (Rect{0.0f, 0.0f, 100.0f, 100.0f}));
    CHECK(large->layoutBounds() == (Rect{0.0f, 0.0f, 100.0f, 100.0f}));
}

TEST_CASE("Canvas places children at their attached offsets", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Canvas canvas(dispatcher);
    Ref<FixedSizeWidget> first = leaf(dispatcher, Size{20.0f, 20.0f});
    Ref<FixedSizeWidget> second = leaf(dispatcher, Size{10.0f, 10.0f});
    canvas.add(first).add(second);

    // Unset offsets are 0.
    CHECK(Canvas::left(*first) == 0.0f);
    CHECK(Canvas::top(*first) == 0.0f);

    Canvas::left(*first, 10.0f);
    Canvas::top(*first, 5.0f);
    Canvas::left(*second, 40.0f);
    Canvas::top(*second, 30.0f);
    CHECK(Canvas::left(*first) == 10.0f);
    CHECK(Canvas::top(*second) == 30.0f);

    layout(canvas, Size{200.0f, 200.0f});

    CHECK(canvas.desiredSize() == (Size{50.0f, 40.0f}));
    CHECK(first->layoutBounds() == (Rect{10.0f, 5.0f, 20.0f, 20.0f}));
    CHECK(second->layoutBounds() == (Rect{40.0f, 30.0f, 10.0f, 10.0f}));
}

TEST_CASE("Dock hands out strips in child order", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Dock dock(dispatcher);
    Ref<FixedSizeWidget> left = leaf(dispatcher, Size{20.0f, 100.0f});
    Ref<FixedSizeWidget> top = leaf(dispatcher, Size{100.0f, 10.0f});
    Ref<FixedSizeWidget> fill = leaf(dispatcher, Size{10.0f, 10.0f});
    dock.add(left).add(top).add(fill);
    Dock::side(*left, DockSide::Left);
    Dock::side(*top, DockSide::Top);
    Dock::side(*fill, DockSide::Fill);

    layout(dock, Size{100.0f, 100.0f});

    CHECK(left->layoutBounds() == (Rect{0.0f, 0.0f, 20.0f, 100.0f}));
    // The top strip only spans what the left strip left over.
    CHECK(top->layoutBounds() == (Rect{20.0f, 0.0f, 80.0f, 10.0f}));
    CHECK(fill->layoutBounds() == (Rect{20.0f, 10.0f, 80.0f, 90.0f}));
}

TEST_CASE("Wrap breaks lines at the content width", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Wrap wrap(dispatcher);
    wrap.spacing(10.0f);
    wrap.lineSpacing(4.0f);
    Ref<FixedSizeWidget> first = leaf(dispatcher, Size{40.0f, 10.0f});
    Ref<FixedSizeWidget> second = leaf(dispatcher, Size{40.0f, 20.0f});
    Ref<FixedSizeWidget> third = leaf(dispatcher, Size{40.0f, 10.0f});
    wrap.add(first).add(second).add(third);

    layout(wrap, Size{100.0f, 100.0f});

    // 40 + 10 + 40 = 90 fits, adding the third would need 140.
    CHECK(first->layoutBounds() == (Rect{0.0f, 0.0f, 40.0f, 10.0f}));
    CHECK(second->layoutBounds() == (Rect{50.0f, 0.0f, 40.0f, 20.0f}));
    CHECK(third->layoutBounds() == (Rect{0.0f, 24.0f, 40.0f, 10.0f}));
    CHECK(wrap.desiredSize() == (Size{90.0f, 20.0f + 4.0f + 10.0f}));

    // Unbounded width keeps everything on one line.
    layout(wrap, Size{kUnbounded, kUnbounded});
    CHECK(wrap.desiredSize() == (Size{140.0f, 20.0f}));
}

TEST_CASE("Grid resolves pixel, auto and star tracks", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Grid grid(dispatcher);
    grid.columns({GridLength::pixels(20.0f), GridLength::automatic(), GridLength::star()});
    grid.rows({GridLength::pixels(10.0f)});

    Ref<FixedSizeWidget> pixel = leaf(dispatcher, Size{5.0f, 5.0f});
    Ref<FixedSizeWidget> automatic = leaf(dispatcher, Size{15.0f, 6.0f});
    Ref<FixedSizeWidget> star = leaf(dispatcher, Size{5.0f, 5.0f});
    grid.add(pixel).add(automatic).add(star);
    Grid::column(*automatic, 1);
    Grid::column(*star, 2);

    layout(grid, Size{100.0f, 100.0f});

    // 20 fixed + 15 auto + the leftover 65 in the star column.
    CHECK(grid.desiredSize() == (Size{100.0f, 10.0f}));
    CHECK(pixel->layoutBounds() == (Rect{0.0f, 0.0f, 20.0f, 10.0f}));
    CHECK(automatic->layoutBounds() == (Rect{20.0f, 0.0f, 15.0f, 10.0f}));
    CHECK(star->layoutBounds() == (Rect{35.0f, 0.0f, 65.0f, 10.0f}));
}

TEST_CASE("Grid splits a spanning child over the tracks it covers", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Grid grid(dispatcher);
    grid.columns({GridLength::automatic(), GridLength::automatic()});
    grid.rows({GridLength::automatic()});
    grid.columnSpacing(5.0f);

    Ref<FixedSizeWidget> spanning = leaf(dispatcher, Size{100.0f, 10.0f});
    Ref<FixedSizeWidget> narrow = leaf(dispatcher, Size{30.0f, 10.0f});
    grid.add(spanning).add(narrow);
    Grid::columnSpan(*spanning, 2);
    Grid::column(*narrow, 0);
    Grid::row(*narrow, 0);

    layout(grid, Size{500.0f, 100.0f});

    // Both auto columns see half of the spanning child, so each is 50 wide.
    CHECK(Grid::columnSpan(*spanning) == 2);
    CHECK(grid.desiredSize() == (Size{105.0f, 10.0f}));
    CHECK(spanning->layoutBounds() == (Rect{0.0f, 0.0f, 105.0f, 10.0f}));
    CHECK(narrow->layoutBounds() == (Rect{0.0f, 0.0f, 50.0f, 10.0f}));
}

TEST_CASE("Grid star tracks fall back to content when unbounded", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Grid grid(dispatcher);
    grid.columns({GridLength::star()});
    grid.rows({GridLength::star()});
    grid.add(leaf(dispatcher, Size{40.0f, 20.0f}));

    layout(grid, Size{kUnbounded, kUnbounded});

    CHECK(grid.desiredSize() == (Size{40.0f, 20.0f}));
}

TEST_CASE("Panels own their children", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Column column(dispatcher);
    Ref<FixedSizeWidget> first = leaf(dispatcher, Size{10.0f, 10.0f});
    Ref<FixedSizeWidget> second = leaf(dispatcher, Size{10.0f, 10.0f});

    const auto version = column.measureVersion();
    column.add(first);
    CHECK(column.childCount() == 1);
    CHECK(column.childAt(0) == first);
    CHECK_FALSE(column.childAt(5));
    // Structural changes always schedule a layout pass.
    CHECK(column.measureVersion() > version);

    column.addAll({second});
    CHECK(column.childCount() == 2);

    column.removeAll();
    CHECK(column.childCount() == 0);
    CHECK(first->parent() == nullptr);
}

TEST_CASE("Attached layout properties survive and invalidate", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Column column(dispatcher);
    Ref<FixedSizeWidget> child = leaf(dispatcher, Size{10.0f, 10.0f});
    column.add(child);

    CHECK(Dock::side(*child) == DockSide::Left);
    CHECK(Grid::row(*child) == 0);
    CHECK(Grid::column(*child) == 0);
    CHECK(Grid::rowSpan(*child) == 1);
    CHECK(Grid::columnSpan(*child) == 1);

    const auto version = child->measureVersion();
    Grid::row(*child, 2);
    CHECK(Grid::row(*child) == 2);
    CHECK(child->measureVersion() > version);

    // Negative values are normalised: a track index cannot be negative and a span
    // is at least one track.
    Grid::column(*child, -3);
    Grid::rowSpan(*child, 0);
    CHECK(Grid::column(*child) == 0);
    CHECK(Grid::rowSpan(*child) == 1);

    Dock::side(*child, DockSide::Bottom);
    CHECK(Dock::side(*child) == DockSide::Bottom);
}

TEST_CASE("ScrollViewer clips and scrolls its content", "[layoutcontrols]") {
    Dispatcher dispatcher;
    ScrollViewer viewer(dispatcher);
    viewer.scrollBarThickness(8.0f);
    viewer.horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 200.0f});
    viewer.content(content);

    layout(viewer, Size{100.0f, 100.0f});

    // The vertical bar takes its thickness out of the viewport, and the content keeps
    // its own size so it can scroll.
    CHECK(viewer.scrollExtent() == (Size{100.0f, 200.0f}));
    CHECK(viewer.viewport() == (Size{92.0f, 100.0f}));
    // The bar is added on top of the viewport, so the viewer asks for what it needs
    // to show the content and its bar.
    CHECK(viewer.desiredSize() == (Size{108.0f, 100.0f}));
    CHECK(content->layoutBounds() == (Rect{0.0f, 0.0f, 100.0f, 200.0f}));
    CHECK(viewer.scrollOffset() == (jewel::Point{0.0f, 0.0f}));

    // One wheel notch scrolls three lines and moves the content up. A wheel that
    // bubbles out of the content scrolls the viewer too.
    sendWheel(viewer, -1.0f);
    CHECK(viewer.scrollOffset().y == 48.0f);
    sendWheel(viewer, -1.0f, jewel::RoutingPhase::Bubble);
    CHECK(viewer.scrollOffset().y == 96.0f);

    // The offset is clamped to the scrollable range.
    viewer.scrollTo(jewel::Point{0.0f, 1000.0f});
    CHECK(viewer.scrollOffset().y == 100.0f);

    // Keyboard navigation uses the same range.
    sendKey(viewer, jewel::KeyCode::Home);
    CHECK(viewer.scrollOffset().y == 0.0f);
    sendKey(viewer, jewel::KeyCode::PageDown);
    CHECK(viewer.scrollOffset().y == Catch::Approx(84.0f));
    sendKey(viewer, jewel::KeyCode::End);
    CHECK(viewer.scrollOffset().y == 100.0f);
    sendKey(viewer, jewel::KeyCode::Down);
    CHECK(viewer.scrollOffset().y == 100.0f);
}

TEST_CASE("ScrollViewer shows a bar only when the content overflows", "[layoutcontrols]") {
    Dispatcher dispatcher;

    // Small content: no bar, no offset.
    {
        ScrollViewer viewer(dispatcher);
        Ref<FixedSizeWidget> content = leaf(dispatcher, Size{50.0f, 40.0f});
        viewer.content(content);
        layout(viewer, Size{100.0f, 100.0f});
        CHECK(viewer.viewport() == (Size{100.0f, 100.0f}));
        CHECK(viewer.scrollExtent() == (Size{50.0f, 40.0f}));
        sendWheel(viewer, -1.0f);
        CHECK(viewer.scrollOffset() == (jewel::Point{0.0f, 0.0f}));
    }

    // Hidden scrolls without reserving space for a bar.
    {
        ScrollViewer viewer(dispatcher);
        viewer.scrollBarThickness(8.0f);
        viewer.verticalScrollBarVisibility(ScrollBarVisibility::Hidden);
        viewer.horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        viewer.content(leaf(dispatcher, Size{100.0f, 300.0f}));
        layout(viewer, Size{100.0f, 100.0f});
        CHECK(viewer.viewport() == (Size{100.0f, 100.0f}));
        sendWheel(viewer, -1.0f);
        CHECK(viewer.scrollOffset().y == 48.0f);
    }

    // A disabled axis does not scroll at all.
    {
        ScrollViewer viewer(dispatcher);
        viewer.verticalScrollBarVisibility(ScrollBarVisibility::Disabled);
        viewer.horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        Ref<FixedSizeWidget> content = leaf(dispatcher, Size{50.0f, 300.0f});
        viewer.content(content);
        layout(viewer, Size{100.0f, 100.0f});
        CHECK(viewer.scrollExtent() == (Size{50.0f, 300.0f}));
        sendWheel(viewer, -1.0f);
        CHECK(viewer.scrollOffset().y == 0.0f);
        // A non-scrollable axis asks for the size of its content.
        CHECK(viewer.desiredSize().height == 300.0f);
    }
}

TEST_CASE("A nested panel tree reuses its measurements", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Ref<Row> root(new Row(dispatcher));
    root->spacing(4.0f);
    for (int index = 0; index < 4; ++index) {
        Ref<Column> column(new Column(dispatcher));
        column->spacing(2.0f);
        for (int row = 0; row < 3; ++row) {
            column->add(leaf(dispatcher, Size{10.0f + static_cast<float>(row), 8.0f}));
        }
        root->add(column);
    }

    LayoutEngine engine;
    const Size viewport{400.0f, 200.0f};
    const jewel::LayoutResult first = engine.layout(*root, viewport);
    REQUIRE(first.isValid());
    const LayoutStats cold = engine.stats();
    REQUIRE(cold.measured == cold.nodes);

    const jewel::LayoutResult second = engine.layout(*root, viewport);
    REQUIRE(second.isValid());
    const LayoutStats warm = engine.stats();
    // Every node was served from the measurement cache: a second pass over an
    // unchanged tree does no measuring at all, i.e. a 100% hit rate.
    CHECK(warm.measured == 0);
    CHECK(warm.reused == warm.nodes);
    CHECK(warm.nodes > 0);
    const double hitRate = static_cast<double>(warm.reused) / static_cast<double>(warm.nodes);
    CHECK(hitRate >= 0.95);
}
