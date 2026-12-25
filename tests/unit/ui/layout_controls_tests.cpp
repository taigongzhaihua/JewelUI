#include <jewel/animation/scheduler.hpp>
#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_bar.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/panel.hpp>

#include <catch_amalgamated.hpp>
#include <chrono>
#include <limits>
#include <utility>
#include <vector>

#include "support/ui_probes.hpp"
#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

using jewel::Canvas;
using jewel::Column;
using jewel::Dispatcher;
using jewel::Dock;
using jewel::DockSide;
using jewel::Element;
using jewel::Grid;
using jewel::GridLength;
using jewel::LayoutEngine;
using jewel::LayoutStats;
using jewel::Panel;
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
using jewel::test::FixedSizeWidget;

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

Ref<FixedSizeWidget> leaf(Dispatcher& dispatcher, Size size) {
    return Ref<FixedSizeWidget>(new FixedSizeWidget(dispatcher, size));
}

// 针对 `available` 大小的盒子，对 `root` 运行两趟协议。
void layout(Widget& root, Size available) {
    jewel::detail::measureWidget(root, available);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, available.width, available.height});
}

// Auto 的滚动条要量过一趟才知道内容溢出，第二趟才扣掉它占的位置：跑到稳定为止。
void settle(Widget& root, Size available) {
    for (int pass = 0; pass < 4; ++pass) {
        layout(root, available);
        if (!jewel::detail::WidgetAccess::layoutRequested(root)) {
            return;
        }
    }
}

// 在 `phase` 阶段把一个指针事件直接投递给 `widget`。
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

// 在 Target 阶段把一个指针事件直接投递给 `widget`。
void sendPointer(Widget& widget,
                 jewel::PointerAction action,
                 jewel::Point position,
                 jewel::PointerButton button = jewel::PointerButton::Left) {
    jewel::PointerEventArgs args;
    args.action = action;
    args.phase = jewel::RoutingPhase::Target;
    args.target = &widget;
    args.position = position;
    args.button = button;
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

// 模板化控件只有在「已加载」状态才展开模板；测试里没有窗口，用同一个入口进到那个状态，
// 再让控件重新解析一次模板。
Ref<Widget> mountLoaded(const Element& element, Dispatcher& dispatcher) {
    jewel::detail::Reconciler reconciler;
    Ref<Widget> widget = reconciler.mount(element, dispatcher);
    if (!widget) {
        return widget;
    }
    jewel::detail::WidgetAccess::setLoaded(*widget, true);
    if (auto* control = dynamic_cast<jewel::Control*>(widget.get()); control != nullptr) {
        control->templateOverride(jewel::ControlTemplate{});
    }
    return widget;
}

// 让滚动视口在窗口之外也能找到动画时钟：与文本框用例同一个替身。
jewel::anim::AnimationScheduler* gScheduler = nullptr;

class ClockedScrollViewer final : public ScrollViewer {
public:
    ClockedScrollViewer() = default;

    explicit ClockedScrollViewer(Dispatcher& dispatcher) : ScrollViewer(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClockedScrollViewer>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gScheduler; }
};

// 替身要经 `Element` 挂载就必须有工厂：注册进进程级注册表，与内建控件走同一条路。
void registerClockedScrollViewer() {
    static const bool registered = [] {
        jewel::detail::defaultWidgetRegistry().add<ClockedScrollViewer>(
            ClockedScrollViewer::typeTag(), "ClockedScrollViewer");
        return true;
    }();
    (void)registered;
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

    // 高度是子高之和加两个间隙；宽度取最宽的子控件。
    CHECK(column.desiredSize() == (Size{30.0f, 20.0f + 30.0f + 10.0f + 8.0f}));
    // 交叉轴方向就是整个内容框，因此被拉伸的子控件会填满它。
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

    // 零或无穷大的约束都不改变结果：主轴不受限，因此面板总是报告总和，
    // 由父级去裁剪或滚动。
    layout(row, Size{0.0f, 0.0f});
    CHECK(row.desiredSize() == (Size{80.0f, 10.0f}));

    layout(row, Size{kUnbounded, kUnbounded});
    CHECK(row.desiredSize() == (Size{80.0f, 10.0f}));

    Column column(dispatcher);
    column.add(leaf(dispatcher, Size{10.0f, 30.0f})).add(leaf(dispatcher, Size{10.0f, 20.0f}));
    layout(column, Size{0.0f, 0.0f});
    CHECK(column.desiredSize() == (Size{10.0f, 50.0f}));

    // 不可见的子控件不占空间，也不占间隙。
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

    // 未设置的偏移为 0。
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
    // 顶部条带只占据左侧条带剩下的范围。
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

    // 40 + 10 + 40 = 90 放得下，再加第三个则需要 140。
    CHECK(first->layoutBounds() == (Rect{0.0f, 0.0f, 40.0f, 10.0f}));
    CHECK(second->layoutBounds() == (Rect{50.0f, 0.0f, 40.0f, 20.0f}));
    CHECK(third->layoutBounds() == (Rect{0.0f, 24.0f, 40.0f, 10.0f}));
    CHECK(wrap.desiredSize() == (Size{90.0f, 20.0f + 4.0f + 10.0f}));

    // 宽度不受限时所有子控件排在同一行。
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

    // 20 固定 + 15 自动，剩下的 65 归星号列。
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

    // 两个自动列各看到跨列子控件的一半，因此各宽 50。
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

TEST_CASE("Grid star columns re-measure wrapping children at their final width", "[layoutcontrols]") {
    Dispatcher dispatcher;
    const std::string text =
        "一段足够长的说明文字，用来确认星号列确定最终宽度之后，自动换行产生的高度会参与行高测量。";
    Ref<jewel::TextBlock> wrapped(new jewel::TextBlock(text));
    jewel::TextBlock single(text);
    jewel::detail::measureWidget(single, Size{kUnbounded, kUnbounded});

    Grid grid(dispatcher);
    grid.columns({GridLength::star(), GridLength::pixels(100.0f)});
    grid.add(wrapped);
    layout(grid, Size{200.0f, 1000.0f});

    CHECK(wrapped->layoutBounds().width == 100.0f);
    CHECK(wrapped->layoutBounds().height > single.desiredSize().height);
    CHECK(grid.desiredSize().height == wrapped->layoutBounds().height);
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
    // 结构变化总是安排一次布局。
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

    layout(column, Size{100.0f, 100.0f});
    REQUIRE_FALSE(column.isMeasureDirty());
    const auto version = child->measureVersion();
    const auto paint = child->paintVersion();
    const auto property = child->propertyVersion();
    Grid::row(*child, 2);
    CHECK(Grid::row(*child) == 2);
    CHECK(child->measureVersion() == version + 1);
    CHECK(column.isMeasureDirty());
    CHECK(child->paintVersion() == paint);
    CHECK(child->propertyVersion() == property + 1);
    Grid::row(*child, 2);
    CHECK(child->propertyVersion() == property + 1);

    // 负值会被规范化：轨道索引不能为负，跨度至少为一个轨道。
    Grid::column(*child, -3);
    Grid::rowSpan(*child, 0);
    CHECK(Grid::column(*child) == 0);
    CHECK(Grid::rowSpan(*child) == 1);

    Dock::side(*child, DockSide::Bottom);
    CHECK(Dock::side(*child) == DockSide::Bottom);
}

TEST_CASE("ScrollViewer clips and scrolls its content", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    // 模板化控件要先挂载，模板（正文容器 + 两根条）才会展开。
    Ref<Widget> root = mountLoaded(Element(ScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 200.0f});
    viewer->content(content);

    // Auto 的条要量过一趟才知道内容溢出，第二趟才把它占的 8 DIP 扣掉。
    settle(*root, Size{100.0f, 100.0f});

    // 垂直滚动条从视口中扣除自身厚度，内容则保持原有尺寸，这样才能滚动。
    CHECK(viewer->scrollExtent() == (Size{100.0f, 200.0f}));
    CHECK(viewer->viewport() == (Size{92.0f, 100.0f}));
    CHECK(content->layoutBounds() == (Rect{0.0f, 0.0f, 100.0f, 200.0f}));
    CHECK(viewer->scrollOffset() == (jewel::Point{0.0f, 0.0f}));

    // 一格滚轮滚动三行并把内容上移。从内容冒泡出来的滚轮同样滚动查看器。
    sendWheel(*viewer, -1.0f);
    CHECK(viewer->scrollOffset().y == 48.0f);
    sendWheel(*viewer, -1.0f, jewel::RoutingPhase::Bubble);
    CHECK(viewer->scrollOffset().y == 96.0f);

    // 偏移被钳制在可滚动范围之内。
    viewer->scrollTo(jewel::Point{0.0f, 1000.0f});
    CHECK(viewer->scrollOffset().y == 100.0f);

    // 键盘导航使用同一范围。
    sendKey(*viewer, jewel::KeyCode::Home);
    CHECK(viewer->scrollOffset().y == 0.0f);
    sendKey(*viewer, jewel::KeyCode::PageDown);
    CHECK(viewer->scrollOffset().y == 100.0f);
    sendKey(*viewer, jewel::KeyCode::End);
    CHECK(viewer->scrollOffset().y == 100.0f);
    sendKey(*viewer, jewel::KeyCode::Down);
    CHECK(viewer->scrollOffset().y == 100.0f);
}

TEST_CASE("Clicking and dragging the scroll bar moves the view", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = mountLoaded(Element(ScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 200.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});

    // 视口 100 高、内容 200：可滚范围 100，垂直条是右缘 8 DIP 的那一格。
    REQUIRE(viewer->viewport() == (jewel::Size{92.0f, 100.0f}));
    auto* bar = viewer->part<ScrollBar>(ScrollViewer::kVerticalBarPart);
    REQUIRE(bar != nullptr);
    REQUIRE(bar->maximum() == 100.0f);
    REQUIRE(bar->viewportSize() == 100.0f);

    // 点滑轨空白处（滑块下方）：朝那一侧翻一屏，夹取到最大偏移。
    sendPointer(*bar, jewel::PointerAction::Down, jewel::Point{4.0f, 80.0f});
    sendPointer(*bar, jewel::PointerAction::Up, jewel::Point{4.0f, 80.0f});
    CHECK(viewer->scrollOffset().y == 100.0f);
    CHECK(bar->value() == 100.0f);

    viewer->scrollTo(jewel::Point{0.0f, 0.0f});

    // 抓滑块往下拖 25 DIP：滑块行程 50 DIP 对应内容 100 DIP，因此内容走 50 DIP。
    sendPointer(*bar, jewel::PointerAction::Down, jewel::Point{4.0f, 10.0f});
    sendPointer(*bar, jewel::PointerAction::Move, jewel::Point{4.0f, 35.0f});
    CHECK(viewer->scrollOffset().y == Catch::Approx(50.0f));
    sendPointer(*bar, jewel::PointerAction::Up, jewel::Point{4.0f, 35.0f});

    // 松开之后移动不再影响滚动。
    sendPointer(*bar, jewel::PointerAction::Move, jewel::Point{4.0f, 90.0f});
    CHECK(viewer->scrollOffset().y == Catch::Approx(50.0f));
}

TEST_CASE("Smooth scrolling eases the wheel towards its target", "[layoutcontrols]") {
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    registerClockedScrollViewer();
    Ref<Widget> root = mountLoaded(Element(ClockedScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    // 平滑滚动默认开着，而且是框架能力：控件自己没挂时钟时才会退化成即时滚动。
    CHECK(viewer->smoothScrolling());
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 300.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});

    // 一格滚轮的目标是 48 DIP，但按下瞬间还不该到位。
    sendWheel(*viewer, -1.0f);
    CHECK(viewer->scrollOffset().y == 0.0f);
    scheduler.advance(std::chrono::milliseconds(16));
    const float eased = viewer->scrollOffset().y;
    CHECK(eased > 0.0f);
    CHECK(eased < 48.0f);

    // 滑块靠一次布局跟上：动画每帧失效排列，窗口随后排版并把新偏移写回条上。
    auto* bar = viewer->part<ScrollBar>(ScrollViewer::kVerticalBarPart);
    REQUIRE(bar != nullptr);
    layout(*root, Size{100.0f, 100.0f});
    CHECK(bar->value() == Catch::Approx(eased));

    // 给足时间就停到目标上：缓动只插值，不过冲。
    scheduler.advance(std::chrono::seconds(1));
    CHECK(viewer->scrollOffset().y == Catch::Approx(48.0f));
    scheduler.advance(std::chrono::seconds(1));
    CHECK(viewer->scrollOffset().y == Catch::Approx(48.0f));
    layout(*root, Size{100.0f, 100.0f});
    CHECK(bar->value() == Catch::Approx(48.0f));
    gScheduler = nullptr;
}

TEST_CASE("Continuous wheel input keeps the scroll moving", "[layoutcontrols]") {
    // 连续滚动的目标要累加，而且不能每来一格就把速度打回零：第二段的位移应该比第一段大，
    // 因为剩余距离变长了；若每次重起步，第二段只会更慢。
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    registerClockedScrollViewer();
    Ref<Widget> root = mountLoaded(Element(ClockedScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 300.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});

    sendWheel(*viewer, -1.0f);
    scheduler.advance(std::chrono::milliseconds(16));
    const float first = viewer->scrollOffset().y;
    REQUIRE(first > 0.0f);

    sendWheel(*viewer, -1.0f);
    scheduler.advance(std::chrono::milliseconds(16));
    const float second = viewer->scrollOffset().y;
    CHECK(second - first > first);

    // 两格滚轮的目标是 96 DIP：动画停下来时正好在这里。
    scheduler.advance(std::chrono::seconds(1));
    CHECK(viewer->scrollOffset().y == Catch::Approx(96.0f));
    gScheduler = nullptr;
}

TEST_CASE("Paging with the scroll bar animates in both directions", "[layoutcontrols]") {
    // 点滑轨空白处翻一屏：向下与向上都要走平滑滚动，不能有一个方向是跳变。
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    registerClockedScrollViewer();
    Ref<Widget> root = mountLoaded(Element(ClockedScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 300.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});
    auto* bar = viewer->part<ScrollBar>(ScrollViewer::kVerticalBarPart);
    REQUIRE(bar != nullptr);
    REQUIRE(bar->maximum() == 200.0f);
    REQUIRE(bar->viewportSize() == 100.0f);

    // 向下一页：滑块在顶部，点它下方。
    sendPointer(*bar, jewel::PointerAction::Down, jewel::Point{4.0f, 80.0f});
    sendPointer(*bar, jewel::PointerAction::Up, jewel::Point{4.0f, 80.0f});
    CHECK(viewer->scrollOffset().y == 0.0f);
    scheduler.advance(std::chrono::milliseconds(16));
    CHECK(viewer->scrollOffset().y > 0.0f);
    scheduler.advance(std::chrono::seconds(1));
    CHECK(viewer->scrollOffset().y == Catch::Approx(100.0f));
    layout(*root, Size{100.0f, 100.0f});

    // 向上一页：滑块已经下移，点它上方。
    sendPointer(*bar, jewel::PointerAction::Down, jewel::Point{4.0f, 10.0f});
    sendPointer(*bar, jewel::PointerAction::Up, jewel::Point{4.0f, 10.0f});
    CHECK(viewer->scrollOffset().y == Catch::Approx(100.0f));
    scheduler.advance(std::chrono::milliseconds(16));
    const float back = viewer->scrollOffset().y;
    CHECK(back < 100.0f);
    CHECK(back > 0.0f);
    scheduler.advance(std::chrono::seconds(1));
    CHECK(viewer->scrollOffset().y == Catch::Approx(0.0f));
    gScheduler = nullptr;
}

TEST_CASE("Turning smooth scrolling off applies the wheel immediately", "[layoutcontrols]") {
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    registerClockedScrollViewer();
    Ref<Widget> root = mountLoaded(Element(ClockedScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    viewer->smoothScrolling(false);
    CHECK_FALSE(viewer->smoothScrolling());
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 300.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});

    // 关了开关就不该有动画：指针一滚，偏移立刻到位，之后时钟再走也不动。
    sendWheel(*viewer, -1.0f);
    CHECK(viewer->scrollOffset().y == 48.0f);
    scheduler.advance(std::chrono::milliseconds(16));
    CHECK(viewer->scrollOffset().y == 48.0f);
    gScheduler = nullptr;
}

TEST_CASE("Turning smooth scrolling off stops a running scroll in place", "[layoutcontrols]") {
    Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    registerClockedScrollViewer();
    Ref<Widget> root = mountLoaded(Element(ClockedScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    viewer->scrollBarThickness(8.0f);
    viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 300.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});

    sendWheel(*viewer, -1.0f);
    scheduler.advance(std::chrono::milliseconds(16));
    const float mid = viewer->scrollOffset().y;
    REQUIRE(mid > 0.0f);
    REQUIRE(mid < 48.0f);

    // 中途关掉开关：停在当下，不回弹也不补完。
    viewer->smoothScrolling(false);
    scheduler.advance(std::chrono::seconds(1));
    CHECK(viewer->scrollOffset().y == mid);
    gScheduler = nullptr;
}

TEST_CASE("Changing the scroll offset asks for a layout pass", "[layoutcontrols]") {
    // 窗口只在 `layoutRequested(根)` 为真时才跑布局。偏移变化如果送不到根，滚动条会
    // 按新偏移画、内容却停在原地——滚动容器最核心的那条链路。
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = mountLoaded(Element(ScrollViewer()), dispatcher);
    auto* viewer = dynamic_cast<ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    Ref<FixedSizeWidget> content = leaf(dispatcher, Size{100.0f, 400.0f});
    viewer->content(content);
    settle(*root, Size{100.0f, 100.0f});
    REQUIRE_FALSE(jewel::detail::WidgetAccess::layoutRequested(*root));
    REQUIRE(content->layoutBounds().y == 0.0f);

    viewer->scrollTo(jewel::Point{0.0f, 120.0f});
    CHECK(jewel::detail::WidgetAccess::layoutRequested(*root));

    layout(*root, Size{100.0f, 100.0f});
    CHECK(content->layoutBounds().y == -120.0f);
    // 排过一次之后标记要落下去，否则每一帧都白跑布局。
    CHECK_FALSE(jewel::detail::WidgetAccess::layoutRequested(*root));
}

TEST_CASE("ScrollViewer shows a bar only when the content overflows", "[layoutcontrols]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto mountViewer = [&dispatcher, &reconciler]() {
        Ref<Widget> root = mountLoaded(Element(ScrollViewer()), dispatcher);
        return std::pair<Ref<Widget>, ScrollViewer*>{root,
                                                     dynamic_cast<ScrollViewer*>(root.get())};
    };

    // 小内容：没有滚动条，也没有偏移。
    {
        auto [root, viewer] = mountViewer();
        REQUIRE(viewer != nullptr);
        Ref<FixedSizeWidget> content = leaf(dispatcher, Size{50.0f, 40.0f});
        viewer->content(content);
        settle(*root, Size{100.0f, 100.0f});
        CHECK(viewer->viewport() == (Size{100.0f, 100.0f}));
        CHECK(viewer->scrollExtent() == (Size{50.0f, 40.0f}));
        sendWheel(*viewer, -1.0f);
        CHECK(viewer->scrollOffset() == (jewel::Point{0.0f, 0.0f}));
    }

    // Hidden 会滚动，但不为滚动条预留空间。
    {
        auto [root, viewer] = mountViewer();
        REQUIRE(viewer != nullptr);
        viewer->scrollBarThickness(8.0f);
        viewer->verticalScrollBarVisibility(ScrollBarVisibility::Hidden);
        viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        viewer->content(leaf(dispatcher, Size{100.0f, 300.0f}));
        settle(*root, Size{100.0f, 100.0f});
        CHECK(viewer->viewport() == (Size{100.0f, 100.0f}));
        sendWheel(*viewer, -1.0f);
        CHECK(viewer->scrollOffset().y == 48.0f);
    }

    // 禁用的轴完全不滚动。
    {
        auto [root, viewer] = mountViewer();
        REQUIRE(viewer != nullptr);
        viewer->verticalScrollBarVisibility(ScrollBarVisibility::Disabled);
        viewer->horizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        Ref<FixedSizeWidget> content = leaf(dispatcher, Size{50.0f, 300.0f});
        viewer->content(content);
        settle(*root, Size{100.0f, 100.0f});
        CHECK(viewer->scrollExtent() == (Size{50.0f, 300.0f}));
        sendWheel(*viewer, -1.0f);
        CHECK(viewer->scrollOffset().y == 0.0f);
        // 不可滚动的轴不额外要空间：视口就是给它的那块，内容超出部分由正文容器裁掉。
        CHECK(viewer->viewport() == (Size{100.0f, 100.0f}));
        CHECK(content->layoutBounds().height == 300.0f);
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
    // 每个节点都由测量缓存提供：对未变化的树做第二趟布局完全不做测量，
    // 即命中率 100%。
    CHECK(warm.measured == 0);
    CHECK(warm.reused == warm.nodes);
    CHECK(warm.nodes > 0);
    const double hitRate = static_cast<double>(warm.reused) / static_cast<double>(warm.nodes);
    CHECK(hitRate >= 0.95);
}
