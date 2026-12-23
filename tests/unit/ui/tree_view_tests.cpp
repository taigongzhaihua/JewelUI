// TreeView（设计 05 §7.1.26）：层级布局、展开收起、指针/键盘选择、动画保活、
// 声明式绑定/命令/载荷，以及 MD3 条目/箭头/选中容器渲染。

#include <catch_amalgamated.hpp>

#include <jewel/animation/scheduler.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/tree_view.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>
#include <render/api/scene.hpp>

#include <chrono>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "support/design_guard.hpp"

using jewel::Color;
using jewel::Column;
using jewel::Command;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::Property;
using jewel::Rect;
using jewel::Ref;
using jewel::SelectionMode;
using jewel::Size;
using jewel::TreeView;
using jewel::TreeViewItem;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::style::ColorRole;

namespace {

constexpr float kWidth = 320.0f;
constexpr float kHeight = 400.0f;

void relayout(Widget& root, Size size) {
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, size.width, size.height});
}

bool approx(float lhs, float rhs, float tolerance = 0.6f) {
    return std::abs(lhs - rhs) <= tolerance;
}

bool approxRect(const Rect& lhs, const Rect& rhs, float tolerance = 0.6f) {
    return approx(lhs.x, rhs.x, tolerance) && approx(lhs.y, rhs.y, tolerance) &&
           approx(lhs.width, rhs.width, tolerance) &&
           approx(lhs.height, rhs.height, tolerance);
}

bool approxColor(const Color& lhs, const Color& rhs, float tolerance = 0.002f) {
    return std::abs(lhs.r - rhs.r) <= tolerance && std::abs(lhs.g - rhs.g) <= tolerance &&
           std::abs(lhs.b - rhs.b) <= tolerance && std::abs(lhs.a - rhs.a) <= tolerance;
}

jewel::render::SceneSnapshot buildScene(Widget& root, Size viewport) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {viewport.width, viewport.height};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

std::optional<jewel::render::ShapeItem> findFill(const jewel::render::SceneSnapshot& scene,
                                                 const Rect& bounds, const Color& color) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Fill) {
            continue;
        }
        if (!approxRect(item.shape.transformed(item.transform).bounds(), bounds)) {
            continue;
        }
        const std::optional<Color> flat = item.brush.flatColor();
        if (flat.has_value() && approxColor(*flat, color)) {
            return item;
        }
    }
    return std::nullopt;
}

bool hasGlyphColor(const jewel::render::SceneSnapshot& scene, const Color& color) {
    for (const jewel::render::GlyphItem& run : scene.glyphs) {
        for (const jewel::render::GlyphQuad& glyph : run.glyphs) {
            if (approxColor(glyph.color, color)) {
                return true;
            }
        }
    }
    return false;
}

bool hasShapeColorIn(const jewel::render::SceneSnapshot& scene, const Rect& region,
                     const Color& color) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Fill) {
            continue;
        }
        const std::optional<Color> flat = item.brush.flatColor();
        if (!flat.has_value() || !approxColor(*flat, color)) {
            continue;
        }
        const Rect bounds = item.shape.transformed(item.transform).bounds();
        const Point centre{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
        if (region.contains(centre)) {
            return true;
        }
    }
    return false;
}

bool hasChevron(const jewel::render::SceneSnapshot& scene, Point centre, const Color& color,
                const std::function<bool(const Rect&)>& predicate) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Fill) {
            continue;
        }
        const std::optional<Color> flat = item.brush.flatColor();
        if (!flat.has_value() || !approxColor(*flat, color)) {
            continue;
        }
        const Rect bounds = item.shape.transformed(item.transform).bounds();
        const Point middle{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
        if (approx(middle.x, centre.x, 1.0f) && approx(middle.y, centre.y, 1.0f) &&
            predicate(bounds)) {
            return true;
        }
    }
    return false;
}

jewel::anim::AnimationScheduler* gTreeScheduler = nullptr;

class ClockedTreeView final : public TreeView {
public:
    ClockedTreeView() = default;
    explicit ClockedTreeView(Dispatcher& dispatcher) : TreeView(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClockedTreeView>(); }
    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gTreeScheduler; }
};

void registerClockedTreeView() {
    static const bool registered = [] {
        jewel::detail::defaultWidgetRegistry().add<ClockedTreeView>(
            ClockedTreeView::typeTag(), "ClockedTreeView");
        return true;
    }();
    (void)registered;
}

} // namespace

TEST_CASE("TreeView keeps its realized host across a declaration rebuild", "[treeview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<TreeViewItem> branch(new TreeViewItem("Branch"));
    branch->items({Ref<TreeViewItem>(new TreeViewItem("Leaf"))});
    const Element declaration = TreeView().roots({branch});
    Ref<Widget> root = reconciler.mount(declaration, dispatcher);
    REQUIRE(root);
    relayout(*root, Size{kWidth, kHeight});
    REQUIRE(root->children().size() == 1);
    const auto host = root->children().front();
    CHECK(Element(*root).children().empty());
    CHECK(Element(*branch).children().empty());
    const auto stats = reconciler.reconcile(declaration, *root);
    CHECK(stats.unmounted == 0);
    REQUIRE(root->children().size() == 1);
    CHECK(root->children().front().get() == host.get());
    CHECK(host->parent() == root.get());
    CHECK(branch->parent() == host.get());
}

TEST_CASE("TreeView leaves allocate a host only after gaining items", "[treeview]") {
    TreeViewItem leaf("Leaf");
    const Size size{kWidth, kHeight};
    relayout(leaf, size);
    CHECK(leaf.children().empty());
    Ref<TreeViewItem> child(new TreeViewItem("Child"));
    leaf.items({child});
    relayout(leaf, size);
    REQUIRE(leaf.children().size() == 1);
    CHECK(child->parentItem() == &leaf);
}

TEST_CASE("TreeView lays out nested items and expands with depth", "[treeview]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<TreeViewItem> docs = Ref<TreeViewItem>(new TreeViewItem("文档"));
    Ref<TreeViewItem> reports = Ref<TreeViewItem>(new TreeViewItem("报告"));
    Ref<TreeViewItem> first = Ref<TreeViewItem>(new TreeViewItem("一季度"));
    reports->items({first});
    docs->items({reports});
    Ref<TreeViewItem> downloads = Ref<TreeViewItem>(new TreeViewItem("下载"));
    TreeView tree;
    tree.roots({docs, downloads});
    Ref<Widget> root = reconciler.mount(Element(std::move(tree)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<TreeView*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{kWidth, kHeight};
    relayout(*root, size);

    CHECK(view->roots().size() == 2);
    CHECK(docs->hasItems());
    CHECK(docs->itemCount() == 1);
    CHECK(docs->itemAt(0) == reports.get());
    CHECK(docs->itemAt(1) == nullptr);
    CHECK(docs->depth() == 0);
    CHECK(docs->parentItem() == nullptr);
    CHECK(reports->depth() == 1);
    CHECK(reports->parentItem() == docs.get());
    CHECK(view->desiredSize().height == Catch::Approx(112.0f));
    CHECK(docs->layoutBounds().y == Catch::Approx(0.0f));
    CHECK(docs->layoutBounds().height == Catch::Approx(56.0f));
    CHECK(downloads->layoutBounds().y == Catch::Approx(56.0f));
    CHECK(downloads->layoutBounds().height == Catch::Approx(56.0f));

    docs->isExpanded(true);
    relayout(*root, size);
    CHECK(view->desiredSize().height == Catch::Approx(168.0f));
    CHECK(docs->layoutBounds().height == Catch::Approx(112.0f));
    const Rect reportsBounds = reports->boundsInRoot();
    CHECK(reportsBounds.x == Catch::Approx(0.0f));
    CHECK(reportsBounds.y == Catch::Approx(56.0f));
    CHECK(reportsBounds.width == Catch::Approx(kWidth));
    CHECK(reportsBounds.height == Catch::Approx(56.0f));
    CHECK(downloads->boundsInRoot().y == Catch::Approx(112.0f));

    reports->isExpanded(true);
    relayout(*root, size);
    CHECK(view->desiredSize().height == Catch::Approx(224.0f));
    const Rect firstBounds = first->boundsInRoot();
    CHECK(firstBounds.y == Catch::Approx(112.0f));
    CHECK(firstBounds.height == Catch::Approx(56.0f));
    CHECK(downloads->boundsInRoot().y == Catch::Approx(168.0f));
    CHECK(first->depth() == 2);
    CHECK(first->parentItem() == reports.get());

    // 收起只折叠宿主，不卸载子条目，子树的展开状态与身份保留。
    docs->isExpanded(false);
    relayout(*root, size);
    CHECK(view->desiredSize().height == Catch::Approx(112.0f));
    CHECK(downloads->boundsInRoot().y == Catch::Approx(56.0f));
    CHECK(reports->isExpanded());
    CHECK(reports->parentItem() == docs.get());
    CHECK(first->parentItem() == reports.get());

    // 两行条目高 72 DIP。
    downloads->supportingText("3 项");
    relayout(*root, size);
    CHECK(downloads->layoutBounds().height == Catch::Approx(72.0f));
    CHECK(view->desiredSize().height == Catch::Approx(128.0f));

    docs->isExpanded(true);
    relayout(*root, size);
    CHECK(docs->layoutBounds().height == Catch::Approx(168.0f));

    // 清空子条目：回到叶子，旧子条目脱离树。
    docs->items({});
    relayout(*root, size);
    CHECK_FALSE(docs->hasItems());
    CHECK(view->desiredSize().height == Catch::Approx(128.0f));
    CHECK(reports->parentItem() == nullptr);
}

TEST_CASE("TreeView selects, invokes and separates chevron from row input", "[treeview]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<TreeViewItem> docs = Ref<TreeViewItem>(new TreeViewItem("文档"));
    Ref<TreeViewItem> reports = Ref<TreeViewItem>(new TreeViewItem("报告"));
    docs->items({reports});
    Ref<TreeViewItem> downloads = Ref<TreeViewItem>(new TreeViewItem("下载"));
    std::vector<TreeViewItem*> selections;
    std::vector<TreeViewItem*> invokes;
    TreeView tree;
    tree.roots({docs, downloads})
        .onSelectionChanged([&selections](TreeViewItem* item) { selections.push_back(item); })
        .onItemInvoked([&invokes](TreeViewItem* item) { invokes.push_back(item); });
    Ref<Widget> root = reconciler.mount(Element(std::move(tree)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<TreeView*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{kWidth, kHeight};
    relayout(*root, size);
    InputRouter router(*root);

    const Point docsPoint{120.0f, 28.0f};
    const Point docsChevron{28.0f, 28.0f};
    router.pointerMove(docsPoint);
    router.pointerDown(docsPoint);
    router.pointerUp(docsPoint);
    CHECK(view->selectedItem() == docs.get());
    CHECK(view->isSelected(*docs));
    CHECK(docs->isSelected());
    REQUIRE(selections.size() == 1);
    CHECK(selections.back() == docs.get());
    REQUIRE(invokes.size() == 1);
    CHECK(invokes.back() == docs.get());
    CHECK_FALSE(docs->isExpanded());
    CHECK_FALSE(docs->isFocused());

    router.pointerMove(docsChevron);
    router.pointerDown(docsChevron);
    router.pointerUp(docsChevron);
    CHECK(docs->isExpanded());
    CHECK(view->selectedItem() == docs.get());
    CHECK(selections.size() == 1);
    CHECK(invokes.size() == 1);
    relayout(*root, size);

    // 子条目缩进后仍由自己接收点击。
    const Point reportsPoint{120.0f, 56.0f + 28.0f};
    router.pointerMove(reportsPoint);
    router.pointerDown(reportsPoint);
    router.pointerUp(reportsPoint);
    CHECK(view->selectedItem() == reports.get());
    CHECK(docs->isExpanded());
    CHECK_FALSE(docs->isSelected());
    CHECK(reports->isSelected());
    REQUIRE(selections.size() == 2);
    CHECK(selections.back() == reports.get());
    REQUIRE(invokes.size() == 2);
    CHECK(invokes.back() == reports.get());

    // 按下后拖出标题行再松开：不激活，不改选中。
    router.pointerDown(docsPoint);
    router.pointerUp(Point{120.0f, 300.0f});
    CHECK(view->selectedItem() == reports.get());
    CHECK(selections.size() == 2);
    CHECK(invokes.size() == 2);

    // 箭头区域按下后拖到标题行再松开：不切换展开。
    router.pointerDown(docsChevron);
    router.pointerUp(docsPoint);
    CHECK(docs->isExpanded());
    CHECK(selections.size() == 2);
    CHECK(invokes.size() == 2);

    // 点击箭头收起，选中不变。
    router.pointerMove(docsChevron);
    router.pointerDown(docsChevron);
    router.pointerUp(docsChevron);
    CHECK_FALSE(docs->isExpanded());
    CHECK(view->selectedItem() == reports.get());
    CHECK(selections.size() == 2);
    CHECK(invokes.size() == 2);
    relayout(*root, size);

    docs->isExpanded(true);
    relayout(*root, size);

    // 多选：点击另一行加入选中，再点多选的条目切掉。
    view->selectionMode(SelectionMode::Multiple);
    CHECK(selections.size() == 2);
    router.pointerDown(docsPoint);
    router.pointerUp(docsPoint);
    CHECK(view->selectedItems().size() == 2);
    CHECK(view->isSelected(*docs));
    CHECK(view->isSelected(*reports));
    CHECK(selections.size() == 3);
    router.pointerDown(reportsPoint);
    router.pointerUp(reportsPoint);
    CHECK(view->selectedItems().size() == 1);
    CHECK(view->selectedItem() == docs.get());
    CHECK_FALSE(reports->isSelected());
    CHECK(selections.size() == 4);

    // 不可选：点击只激活，不选。
    view->selectionMode(SelectionMode::None);
    CHECK(view->selectedItems().empty());
    CHECK_FALSE(docs->isSelected());
    router.pointerDown(docsPoint);
    router.pointerUp(docsPoint);
    CHECK(view->selectedItems().empty());
    CHECK(invokes.size() == 5);

    // 程序化写入不回调；不在树中的条目被忽略。
    view->selectionMode(SelectionMode::Single);
    view->selectedItem(docs.get());
    CHECK(view->selectedItem() == docs.get());
    CHECK(docs->isSelected());
    CHECK(selections.size() == 4);
    TreeViewItem foreign("外部");
    view->selectedItem(&foreign);
    CHECK(view->selectedItem() == docs.get());

    // 禁用条目与禁用的树不响应输入。
    view->selectedItems({});
    selections.clear();
    invokes.clear();
    downloads->enabled(false);
    const Point downloadsPoint{120.0f, 140.0f};
    router.pointerMove(downloadsPoint);
    router.pointerDown(downloadsPoint);
    router.pointerUp(downloadsPoint);
    CHECK(view->selectedItems().empty());
    CHECK(selections.empty());
    CHECK(invokes.empty());

    downloads->enabled(true);
    view->enabled(false);
    router.pointerMove(docsPoint);
    router.pointerDown(docsPoint);
    router.pointerUp(docsPoint);
    CHECK(view->selectedItems().empty());
    CHECK(selections.empty());
    CHECK(invokes.empty());
    view->enabled(true);
}

TEST_CASE("TreeView keyboard navigation expands, collapses and roves focus", "[treeview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<TreeViewItem> a = Ref<TreeViewItem>(new TreeViewItem("A"));
    Ref<TreeViewItem> a1 = Ref<TreeViewItem>(new TreeViewItem("A1"));
    Ref<TreeViewItem> a1a = Ref<TreeViewItem>(new TreeViewItem("A1a"));
    Ref<TreeViewItem> a2 = Ref<TreeViewItem>(new TreeViewItem("A2"));
    Ref<TreeViewItem> b = Ref<TreeViewItem>(new TreeViewItem("B"));
    Ref<TreeViewItem> c = Ref<TreeViewItem>(new TreeViewItem("C"));
    a1->items({a1a});
    a->items({a1, a2});
    std::vector<TreeViewItem*> selections;
    std::vector<TreeViewItem*> invokes;
    TreeView tree;
    tree.roots({a, b, c})
        .onSelectionChanged([&selections](TreeViewItem* item) { selections.push_back(item); })
        .onItemInvoked([&invokes](TreeViewItem* item) { invokes.push_back(item); });
    Ref<Widget> root = reconciler.mount(Element(std::move(tree)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<TreeView*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{kWidth, kHeight};
    relayout(*root, size);
    InputRouter router(*root);

    REQUIRE(router.focus().focus(*a));
    CHECK(router.keyDown(KeyCode::Down, Modifier::None, false));
    CHECK(router.focus().focused() == b.get());
    CHECK(router.keyDown(KeyCode::Up, Modifier::None, false));
    CHECK(router.focus().focused() == a.get());

    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(a->isExpanded());
    CHECK(router.focus().focused() == a.get());
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == a1.get());
    // 折叠的子条目被跳过。
    CHECK(router.keyDown(KeyCode::Down, Modifier::None, false));
    CHECK(router.focus().focused() == a2.get());
    // 叶子按右不处理，左键回到父条目。
    CHECK_FALSE(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == a2.get());
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK(router.focus().focused() == a.get());
    // 展开的条目按左收起，焦点留在自身。
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK_FALSE(a->isExpanded());
    CHECK(router.focus().focused() == a.get());

    CHECK(router.keyDown(KeyCode::Down, Modifier::None, false));
    CHECK(router.focus().focused() == b.get());
    CHECK(router.keyDown(KeyCode::End, Modifier::None, false));
    CHECK(router.focus().focused() == c.get());
    CHECK(router.keyDown(KeyCode::Home, Modifier::None, false));
    CHECK(router.focus().focused() == a.get());
    // 到边界不处理，让外层滚动容器接手。
    CHECK_FALSE(router.keyDown(KeyCode::Up, Modifier::None, false));
    CHECK(router.focus().focused() == a.get());
    router.keyDown(KeyCode::End, Modifier::None, false);
    CHECK_FALSE(router.keyDown(KeyCode::Down, Modifier::None, false));
    CHECK(router.focus().focused() == c.get());

    // 空格/回车选中并激活条目，不切换展开。
    CHECK(router.keyDown(KeyCode::Space, Modifier::None, false));
    CHECK(view->selectedItem() == c.get());
    REQUIRE(selections.size() == 1);
    CHECK(selections.back() == c.get());
    REQUIRE(invokes.size() == 1);
    CHECK(invokes.back() == c.get());
    CHECK_FALSE(c->isExpanded());
    CHECK(router.keyDown(KeyCode::Enter, Modifier::None, false));
    CHECK(invokes.size() == 2);

    // 多层：右键展开并进入，左键收起或回到父条目。
    REQUIRE(router.focus().focus(*a));
    router.keyDown(KeyCode::Right, Modifier::None, false);
    CHECK(a->isExpanded());
    relayout(*root, size);
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == a1.get());
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(a1->isExpanded());
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == a1a.get());
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK(router.focus().focused() == a1.get());
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK_FALSE(a1->isExpanded());
    CHECK(router.focus().focused() == a1.get());

    // 键盘切换展开会通知条目的 onExpandedChanged。
    std::vector<bool> expandedEvents;
    a->isExpanded(false);
    a->onExpandedChanged([&expandedEvents](bool open) { expandedEvents.push_back(open); });
    REQUIRE(router.focus().focus(*a));
    router.keyDown(KeyCode::Right, Modifier::None, false);
    router.keyDown(KeyCode::Left, Modifier::None, false);
    REQUIRE(expandedEvents.size() == 2);
    CHECK(expandedEvents[0]);
    CHECK_FALSE(expandedEvents[1]);

    // 禁用条目被漫游跳过。
    a->isExpanded(false);
    b->enabled(false);
    REQUIRE(router.focus().focus(*a));
    CHECK(router.keyDown(KeyCode::Down, Modifier::None, false));
    CHECK(router.focus().focused() == c.get());

    // 条目与整树禁用时清掉落在其内的焦点。
    REQUIRE(router.focus().focus(*c));
    a->enabled(false);
    CHECK(router.focus().focused() == c.get());
    a->enabled(true);
    REQUIRE(router.focus().focus(*c));
    view->enabled(false);
    CHECK(router.focus().focused() == nullptr);
    view->enabled(true);
}

TEST_CASE("TreeView animates expansion and keeps items while collapsed", "[treeview]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::anim::AnimationScheduler scheduler;
    gTreeScheduler = &scheduler;
    registerClockedTreeView();
    Ref<TreeViewItem> a = Ref<TreeViewItem>(new TreeViewItem("A"));
    Ref<TreeViewItem> a1 = Ref<TreeViewItem>(new TreeViewItem("A1"));
    a->items({a1});
    Ref<TreeViewItem> b = Ref<TreeViewItem>(new TreeViewItem("B"));
    std::vector<bool> events;
    a->onExpandedChanged([&events](bool open) { events.push_back(open); });
    ClockedTreeView tree;
    tree.roots({a, b});
    Ref<Widget> root = reconciler.mount(Element(std::move(tree)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<ClockedTreeView*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{kWidth, kHeight};
    relayout(*root, size);
    CHECK(view->desiredSize().height == Catch::Approx(112.0f));
    CHECK(a->desiredSize().height == Catch::Approx(56.0f));
    CHECK(events.empty());

    a->isExpanded(true);
    CHECK(events.empty());
    scheduler.advance(std::chrono::milliseconds(16));
    relayout(*root, size);
    CHECK(a->desiredSize().height > 56.0f);
    CHECK(a->desiredSize().height < 112.0f);
    CHECK(view->desiredSize().height > 112.0f);
    CHECK(view->desiredSize().height < 168.0f);

    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK(a->desiredSize().height == Catch::Approx(112.0f));
    CHECK(view->desiredSize().height == Catch::Approx(168.0f));
    CHECK(a1->boundsInRoot().y == Catch::Approx(56.0f));
    CHECK(a1->boundsInRoot().height == Catch::Approx(56.0f));

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*a1));
    a->isExpanded(false);
    scheduler.advance(std::chrono::milliseconds(16));
    relayout(*root, size);
    CHECK(a->desiredSize().height > 56.0f);
    CHECK(a->desiredSize().height < 112.0f);
    CHECK(a1->parentItem() == a.get());

    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK(a->desiredSize().height == Catch::Approx(56.0f));
    CHECK(view->desiredSize().height == Catch::Approx(112.0f));
    CHECK(router.focus().focused() == nullptr);
    CHECK(a1->parentItem() == a.get());

    a->toggle();
    REQUIRE(events.size() == 1);
    CHECK(events.back());
    scheduler.advance(std::chrono::seconds(1));
    relayout(*root, size);
    CHECK(a->desiredSize().height == Catch::Approx(112.0f));
    CHECK(a1->parentItem() == a.get());
    CHECK(a1->boundsInRoot().y == Catch::Approx(56.0f));
    gTreeScheduler = nullptr;
}

TEST_CASE("A tree view element carries bindings, commands and payload callbacks",
          "[treeview]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<TreeViewItem> a = Ref<TreeViewItem>(new TreeViewItem("A"));
    Ref<TreeViewItem> b = Ref<TreeViewItem>(new TreeViewItem("B"));
    Property<std::vector<Ref<TreeViewItem>>> roots{{a, b}};
    Property<Ref<TreeViewItem>> selected;
    Property<SelectionMode> mode{SelectionMode::Single};
    std::vector<TreeViewItem*> selections;
    std::vector<TreeViewItem*> invokes;
    TreeView prototype;
    prototype.onSelectionChanged([&selections](TreeViewItem* item) { selections.push_back(item); })
        .onItemInvoked([&invokes](TreeViewItem* item) { invokes.push_back(item); });
    Ref<Widget> root = reconciler.mount(
        Element(std::move(prototype))
            .withBinding(TreeView::RootsProperty, jewel::bind(roots))
            .withBinding(TreeView::SelectionModeProperty, jewel::bind(mode))
            .withBinding(TreeView::SelectedItemProperty, jewel::bindTwoWay(selected)),
        dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<TreeView*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{kWidth, kHeight};
    relayout(*root, size);
    CHECK(view->roots().size() == 2);
    CHECK(view->selectionMode() == SelectionMode::Single);
    CHECK(view->selectedItem() == nullptr);
    CHECK(selected.get() == nullptr);

    InputRouter router(*root);
    router.pointerDown(Point{120.0f, 28.0f});
    router.pointerUp(Point{120.0f, 28.0f});
    CHECK(view->selectedItem() == a.get());
    CHECK(selected.get() == a);
    REQUIRE(selections.size() == 1);
    CHECK(selections.back() == a.get());
    REQUIRE(invokes.size() == 1);
    CHECK(invokes.back() == a.get());

    selected.set(b);
    relayout(*root, size);
    CHECK(view->selectedItem() == b.get());
    CHECK(b->isSelected());
    CHECK_FALSE(a->isSelected());
    CHECK(selections.size() == 1);

    mode.set(SelectionMode::Multiple);
    relayout(*root, size);
    CHECK(view->selectionMode() == SelectionMode::Multiple);
    router.pointerDown(Point{120.0f, 28.0f});
    router.pointerUp(Point{120.0f, 28.0f});
    CHECK(view->selectedItems().size() == 2);
    CHECK(selections.size() == 2);
    CHECK(selections.back() == a.get());

    int fired = 0;
    Ref<TreeViewItem> c = Ref<TreeViewItem>(new TreeViewItem("C"));
    Ref<TreeViewItem> d = Ref<TreeViewItem>(new TreeViewItem("D"));
    TreeView commandPrototype;
    Ref<Widget> commandRoot = reconciler.mount(
        Element(std::move(commandPrototype))
            .withProperty(TreeView::RootsProperty, std::vector<Ref<TreeViewItem>>{c, d})
            .withCommand(Command([&fired] { ++fired; })),
        dispatcher);
    REQUIRE(commandRoot);
    auto* commandView = dynamic_cast<TreeView*>(commandRoot.get());
    REQUIRE(commandView != nullptr);
    relayout(*commandRoot, size);
    InputRouter commandRouter(*commandRoot);
    commandRouter.pointerDown(Point{120.0f, 28.0f});
    commandRouter.pointerUp(Point{120.0f, 28.0f});
    CHECK(fired == 1);
    CHECK(commandView->selectedItem() == c.get());

    // 集合键双向绑定：多选点击把选中集合写回来源，来源写入同步到条目状态。
    Ref<TreeViewItem> e = Ref<TreeViewItem>(new TreeViewItem("E"));
    Ref<TreeViewItem> f = Ref<TreeViewItem>(new TreeViewItem("F"));
    Property<std::vector<Ref<TreeViewItem>>> multiSelection;
    TreeView multiPrototype;
    multiPrototype.selectionMode(SelectionMode::Multiple);
    Ref<Widget> multiRoot = reconciler.mount(
        Element(std::move(multiPrototype))
            .withProperty(TreeView::RootsProperty, std::vector<Ref<TreeViewItem>>{e, f})
            .withBinding(TreeView::SelectedItemsProperty, jewel::bindTwoWay(multiSelection)),
        dispatcher);
    REQUIRE(multiRoot);
    auto* multiView = dynamic_cast<TreeView*>(multiRoot.get());
    REQUIRE(multiView != nullptr);
    relayout(*multiRoot, size);
    InputRouter multiRouter(*multiRoot);
    multiRouter.pointerDown(Point{120.0f, 28.0f});
    multiRouter.pointerUp(Point{120.0f, 28.0f});
    REQUIRE(multiSelection.get().size() == 1);
    CHECK(multiSelection.get().front() == e);
    multiRouter.pointerDown(Point{120.0f, 56.0f + 28.0f});
    multiRouter.pointerUp(Point{120.0f, 56.0f + 28.0f});
    CHECK(multiSelection.get().size() == 2);
    CHECK(multiSelection.get().front() == e);
    CHECK(multiSelection.get().back() == f);
    multiSelection.set({e});
    relayout(*multiRoot, size);
    CHECK(multiView->selectedItems().size() == 1);
    CHECK(e->isSelected());
    CHECK_FALSE(f->isSelected());

    // 条目自身的展开回调也随元素快照往返。
    int expandEvents = 0;
    Ref<TreeViewItem> leaf = Ref<TreeViewItem>(new TreeViewItem("子节点"));
    TreeViewItem itemPrototype("父节点");
    itemPrototype.items({leaf}).onExpandedChanged([&expandEvents](bool) { ++expandEvents; });
    Ref<Widget> itemRoot = reconciler.mount(Element(itemPrototype), dispatcher);
    REQUIRE(itemRoot);
    auto* mountedItem = dynamic_cast<TreeViewItem*>(itemRoot.get());
    REQUIRE(mountedItem != nullptr);
    relayout(*itemRoot, size);
    CHECK(mountedItem->header() == "父节点");
    CHECK(mountedItem->itemCount() == 1);
    CHECK_FALSE(mountedItem->isExpanded());
    InputRouter itemRouter(*itemRoot);
    itemRouter.pointerMove(Point{28.0f, 28.0f});
    itemRouter.pointerDown(Point{28.0f, 28.0f});
    itemRouter.pointerUp(Point{28.0f, 28.0f});
    CHECK(mountedItem->isExpanded());
    CHECK(expandEvents == 1);
}

TEST_CASE("TreeView paints MD3 rows, chevrons, selection and disabled palette", "[treeview]") {
    JEWEL_SKIP_UNLESS_MD3();
    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<TreeViewItem> docs = Ref<TreeViewItem>(new TreeViewItem("文档"));
    docs->supportingText("最近使用");
    Ref<TreeViewItem> reports = Ref<TreeViewItem>(new TreeViewItem("报告"));
    reports->icon(jewel::style::standardIcon<jewel::style::StandardIcon::Folder>());
    reports->trailingText("3");
    docs->items({reports});
    Ref<TreeViewItem> downloads = Ref<TreeViewItem>(new TreeViewItem("下载"));
    TreeView tree;
    tree.roots({docs, downloads});
    Ref<Widget> root = reconciler.mount(Element(std::move(tree)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<TreeView*>(root.get());
    REQUIRE(view != nullptr);
    const Size size{kWidth, kHeight};
    relayout(*root, size);
    CHECK(view->desiredSize().height == Catch::Approx(128.0f));
    CHECK(docs->layoutBounds().height == Catch::Approx(72.0f));
    CHECK(downloads->layoutBounds().y == Catch::Approx(72.0f));

    const Color onSurface = theme.color(ColorRole::OnSurface);
    const Color onSurfaceVariant = theme.color(ColorRole::OnSurfaceVariant);
    jewel::render::SceneSnapshot scene = buildScene(*root, size);
    CHECK_FALSE(
        findFill(scene, Rect{12.0f, 0.0f, 296.0f, 72.0f}, theme.color(ColorRole::SecondaryContainer))
            .has_value());
    CHECK(hasGlyphColor(scene, onSurface));
    // 文档已折叠：箭头朝右（窄高）；下载是叶子没有箭头。
    CHECK(hasChevron(scene, Point{28.0f, 36.0f}, onSurfaceVariant,
                     [](const Rect& bounds) { return bounds.height > bounds.width; }));
    CHECK_FALSE(hasChevron(scene, Point{28.0f, 100.0f}, onSurfaceVariant,
                           [](const Rect&) { return true; }));

    docs->isExpanded(true);
    view->selectedItem(docs.get());
    relayout(*root, size);
    CHECK(view->desiredSize().height == Catch::Approx(184.0f));
    scene = buildScene(*root, size);
    CHECK(findFill(scene, Rect{12.0f, 0.0f, 296.0f, 72.0f},
                   theme.color(ColorRole::SecondaryContainer))
              .has_value());
    CHECK(hasGlyphColor(scene, theme.color(ColorRole::OnSecondaryContainer)));
    // 展开后箭头朝下（宽高互换），选中行用 OnSecondaryContainer。
    CHECK(hasChevron(scene, Point{28.0f, 36.0f}, theme.color(ColorRole::OnSecondaryContainer),
                     [](const Rect& bounds) { return bounds.width > bounds.height; }));
    // 子条目缩进一级：图标槽 x = 16 + 24 + 24 + 8 = 72..96，行 y = 72..128。
    CHECK(hasShapeColorIn(scene, Rect{72.0f, 88.0f, 24.0f, 24.0f}, onSurfaceVariant));
    // 子条目未选中：标题 OnSurface，尾部文本 OnSurfaceVariant。
    CHECK(hasGlyphColor(scene, onSurface));
    CHECK(hasGlyphColor(scene, onSurfaceVariant));

    // 悬停未选中的子条目：8% OnSurface 状态层沿药丸轮廓。
    InputRouter router(*root);
    router.pointerMove(Point{200.0f, 100.0f});
    scene = buildScene(*root, size);
    CHECK(findFill(scene, Rect{12.0f, 72.0f, 296.0f, 56.0f},
                   onSurface.withAlpha(0.08f))
              .has_value());
    router.pointerLeave();

    // 禁用：文本 OnSurface 38%，不再画状态层。
    reports->enabled(false);
    scene = buildScene(*root, size);
    CHECK(hasGlyphColor(scene, onSurface.withAlpha(0.38f)));
    CHECK_FALSE(findFill(scene, Rect{12.0f, 72.0f, 296.0f, 56.0f},
                         onSurface.withAlpha(0.08f))
                    .has_value());
}
