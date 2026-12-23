// 标签项 TabItem 与标签控件 TabControl（设计 05 §7.4.2）：选中、焦点漫游、
// 指针切换与页面保活。

#include <catch_amalgamated.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/tab_control.hpp>
#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

#include <string>
#include <utility>
#include <vector>

#include <render/api/scene.hpp>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"
#include "support/design_guard.hpp"

using jewel::Button;
using jewel::Control;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Page;
using jewel::Point;
using jewel::Rect;
using jewel::Ref;
using jewel::TabControl;
using jewel::TabItem;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

constexpr float kWidth = 400.0f;
constexpr float kHeight = 240.0f;

Element pageElement(const char* title, const char* body) {
    Page page;
    page.title(title);
    page.children({Element(Button(body))});
    return Element(page);
}

Element textPageElement(const char* title) {
    Page page;
    page.title(title);
    page.children({Element(TextBox())});
    return Element(page);
}

Element tabElement(const char* header, Element page, bool enabled = true) {
    TabItem item;
    item.header(header);
    item.page(std::move(page));
    if (!enabled) {
        item.enabled(false);
    }
    return Element(item);
}

Element tabsElement(std::vector<Element> items) {
    TabControl prototype;
    prototype.children(std::move(items));
    return Element(prototype);
}

struct TabsPage {
    Ref<Widget> root;
    TabControl* tabs = nullptr;
};

void reflow(Widget& root) {
    jewel::detail::measureWidget(root, jewel::Size{kWidth, kHeight});
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, kWidth, kHeight});
}

TabsPage mountTabs(Dispatcher& dispatcher, Reconciler& reconciler, Element element) {
    TabsPage page;
    page.root = reconciler.mount(element, dispatcher);
    REQUIRE(page.root);
    page.tabs = dynamic_cast<TabControl*>(page.root.get());
    REQUIRE(page.tabs != nullptr);
    reflow(*page.root);
    return page;
}

bool effectivelyVisible(const Widget& widget) {
    for (const Widget* node = &widget; node != nullptr; node = node->parent()) {
        if (!node->isVisible()) {
            return false;
        }
    }
    return true;
}

void collectPages(Widget& root, std::vector<Page*>& pages) {
    if (auto* page = dynamic_cast<Page*>(&root); page != nullptr) {
        pages.push_back(page);
    }
    for (const Ref<Widget>& child : root.children()) {
        collectPages(*child, pages);
    }
}

Page* visiblePage(TabControl& tabs) {
    std::vector<Page*> pages;
    collectPages(tabs, pages);
    for (Page* page : pages) {
        if (effectivelyVisible(*page)) {
            return page;
        }
    }
    return nullptr;
}

TextBox* visibleTextBox(TabControl& tabs) {
    std::vector<Page*> pages;
    collectPages(tabs, pages);
    for (Page* page : pages) {
        if (!effectivelyVisible(*page)) {
            continue;
        }
        for (const Ref<Widget>& child : page->children()) {
            if (auto* box = dynamic_cast<TextBox*>(child.get()); box != nullptr) {
                return box;
            }
        }
    }
    return nullptr;
}

Button* visibleButton(TabControl& tabs) {
    std::vector<Page*> pages;
    collectPages(tabs, pages);
    for (Page* page : pages) {
        if (!effectivelyVisible(*page)) {
            continue;
        }
        for (const Ref<Widget>& child : page->children()) {
            if (auto* button = dynamic_cast<Button*>(child.get()); button != nullptr) {
                return button;
            }
        }
    }
    return nullptr;
}

Point centreOf(Widget& widget) {
    const Rect bounds = widget.boundsInRoot();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

std::vector<Rect> fills(Widget& root) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {kWidth, kHeight};
    jewel::detail::SceneComposer composer;
    std::vector<Rect> rects;
    for (const jewel::render::ShapeItem& item : composer.build(root, options).items) {
        if (item.paint == jewel::render::ShapePaint::Fill) {
            rects.push_back(item.shape.bounds());
        }
    }
    return rects;
}

bool hasFill(const std::vector<Rect>& painted, Rect expected) {
    for (const Rect& rect : painted) {
        if (rect == expected) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE("A tab control selects the first enabled tab and lays out tabs and page",
          "[tabcontrol]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    TabsPage page = mountTabs(
        dispatcher, reconciler,
        tabsElement({
            tabElement("一", pageElement("第一页", "甲")),
            tabElement("二", pageElement("第二页", "乙")),
            tabElement("三", pageElement("第三页", "丙")),
        }));
    TabControl& tabs = *page.tabs;

    CHECK(tabs.itemCount() == 3);
    TabItem* first = tabs.itemAt(0);
    TabItem* second = tabs.itemAt(1);
    TabItem* third = tabs.itemAt(2);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(third != nullptr);
    CHECK(tabs.itemAt(3) == nullptr);

    CHECK(tabs.selectedIndex() == 0);
    CHECK(tabs.selectedItem() == first);
    CHECK(first->isSelected());
    CHECK_FALSE(second->isSelected());
    CHECK(first->isFocusable());
    CHECK_FALSE(second->isFocusable());
    CHECK(first->header() == "一");

    // 标签条的几何：每个标签至少 90×48，横向排列；页面在分隔线下方铺满剩余区域。
    CHECK(first->layoutBounds().height == 48.0f);
    CHECK(first->layoutBounds().width >= 90.0f);
    CHECK(second->layoutBounds().x == first->layoutBounds().width);
    CHECK(third->layoutBounds().x ==
          first->layoutBounds().width + second->layoutBounds().width);

    // 选中指示条由 TabControl 单独绘制在第一个标签底部（3 DIP 高）。
    std::vector<Rect> painted = fills(*page.root);
    CHECK(hasFill(painted, Rect{first->layoutBounds().x, 45.0f,
                                first->layoutBounds().width, 3.0f}));

    Page* shown = visiblePage(tabs);
    REQUIRE(shown != nullptr);
    CHECK(shown->title() == "第一页");
    const Rect pageRect = shown->boundsInRoot();
    CHECK(pageRect.x == 0.0f);
    CHECK(pageRect.y == 49.0f);
    CHECK(pageRect.width == kWidth);
    CHECK(pageRect.height == kHeight - 49.0f);
    REQUIRE(visibleButton(tabs) != nullptr);

    // 程序化切换：不回调，标签选中态与页面一起变；未选中的页首次选中时才挂载。
    int changes = 0;
    tabs.onSelectionChanged([&changes](int) { ++changes; });
    tabs.selectedIndex(1);
    reflow(*page.root);
    CHECK(changes == 0);
    CHECK(tabs.selectedIndex() == 1);
    CHECK(tabs.selectedItem() == second);
    CHECK_FALSE(first->isSelected());
    CHECK(second->isSelected());
    CHECK(second->isFocusable());
    CHECK_FALSE(first->isFocusable());
    // 切换后指示条滑到新标签的矩形（测试宿主没有时钟，动画落到终点）。
    painted = fills(*page.root);
    CHECK_FALSE(hasFill(painted, Rect{first->layoutBounds().x, 45.0f,
                                      first->layoutBounds().width, 3.0f}));
    CHECK(hasFill(painted, Rect{second->layoutBounds().x, 45.0f,
                                second->layoutBounds().width, 3.0f}));
    shown = visiblePage(tabs);
    REQUIRE(shown != nullptr);
    CHECK(shown->title() == "第二页");
    std::vector<Page*> mounted;
    collectPages(tabs, mounted);
    CHECK(mounted.size() == 2);

    // 越界或不可用的程序化下标落到最近的可用标签。
    tabs.selectedIndex(99);
    reflow(*page.root);
    CHECK(tabs.selectedIndex() == 2);
    CHECK(visiblePage(tabs)->title() == "第三页");
}

TEST_CASE("Clicking and arrow keys move selection and real focus between tabs",
          "[tabcontrol]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    TabsPage page = mountTabs(
        dispatcher, reconciler,
        tabsElement({
            tabElement("甲", pageElement("甲页", "甲内容")),
            tabElement("乙", pageElement("乙页", "乙内容"), /*enabled=*/false),
            tabElement("丙", pageElement("丙页", "丙内容")),
            tabElement("丁", pageElement("丁页", "丁内容")),
        }));
    TabControl& tabs = *page.tabs;
    TabItem* first = tabs.itemAt(0);
    TabItem* disabled = tabs.itemAt(1);
    TabItem* third = tabs.itemAt(2);
    TabItem* fourth = tabs.itemAt(3);
    REQUIRE(first != nullptr);
    REQUIRE(disabled != nullptr);
    REQUIRE(third != nullptr);
    REQUIRE(fourth != nullptr);

    std::vector<int> changes;
    tabs.onSelectionChanged([&changes](int index) { changes.push_back(index); });

    InputRouter router(*page.root);
    // 指针点第三个标签：按下即选中，但不把键盘焦点交给标签（不出现焦点环）。
    router.pointerDown(centreOf(*third));
    CHECK(tabs.selectedIndex() == 2);
    CHECK(tabs.selectedItem() == third);
    CHECK(router.focus().focused() == nullptr);
    CHECK_FALSE(third->isFocused());
    REQUIRE(changes.size() == 1);
    CHECK(changes[0] == 2);
    router.pointerUp(centreOf(*third));
    reflow(*page.root);
    CHECK(visiblePage(tabs)->title() == "丙页");

    // 点禁用标签没有反应。
    router.pointerDown(centreOf(*disabled));
    router.pointerUp(centreOf(*disabled));
    CHECK(tabs.selectedIndex() == 2);
    CHECK(changes.size() == 1);
    // 键盘进入标签条后才会有焦点；重新聚焦当前标签再测键盘。
    REQUIRE(router.focus().focus(*third));

    // 方向键：跳过禁用项、到头回绕，焦点跟着选中项走。
    router.keyDown(KeyCode::Right, Modifier::None, false);
    CHECK(tabs.selectedIndex() == 3);
    CHECK(router.focus().focused() == fourth);
    CHECK(changes.size() == 2);
    router.keyDown(KeyCode::Right, Modifier::None, false);
    CHECK(tabs.selectedIndex() == 0);
    CHECK(router.focus().focused() == first);
    router.keyDown(KeyCode::Left, Modifier::None, false);
    CHECK(tabs.selectedIndex() == 3);
    CHECK(router.focus().focused() == fourth);
    router.keyDown(KeyCode::Home, Modifier::None, false);
    CHECK(tabs.selectedIndex() == 0);
    CHECK(router.focus().focused() == first);
    router.keyDown(KeyCode::End, Modifier::None, false);
    CHECK(tabs.selectedIndex() == 3);
    CHECK(router.focus().focused() == fourth);
    reflow(*page.root);
    CHECK(visiblePage(tabs)->title() == "丁页");

    // Tab 从选中标签进入页面内容，Shift+Tab 回到选中标签。
    router.keyDown(KeyCode::Tab, Modifier::None, false);
    Widget* focused = router.focus().focused();
    REQUIRE(focused != nullptr);
    CHECK(dynamic_cast<Button*>(focused) != nullptr);
    router.keyDown(KeyCode::Tab, Modifier::Shift, false);
    CHECK(router.focus().focused() == fourth);
}

TEST_CASE("Tab pages stay alive across switches and update in place", "[tabcontrol]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    TabsPage page = mountTabs(
        dispatcher, reconciler,
        tabsElement({
            tabElement("表单", textPageElement("表单页")),
            tabElement("其它", textPageElement("其它页")),
        }));
    TabControl& tabs = *page.tabs;
    TabItem* first = tabs.itemAt(0);
    TabItem* second = tabs.itemAt(1);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);

    TextBox* field = visibleTextBox(tabs);
    REQUIRE(field != nullptr);
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(*field));
    router.textInput("abc");
    CHECK(field->text() == "abc");

    // 切到第二页：旧页隐藏、焦点清掉，但页面控件与文本都还在。
    router.pointerDown(centreOf(*second));
    router.pointerUp(centreOf(*second));
    reflow(*page.root);
    CHECK(tabs.selectedIndex() == 1);
    CHECK(visiblePage(tabs)->title() == "其它页");
    CHECK(router.focus().focused() == nullptr);
    CHECK_FALSE(effectivelyVisible(*field));
    CHECK(field->text() == "abc");

    // 切回第一页：还是同一个文本框和同一段文本。
    router.pointerDown(centreOf(*first));
    router.pointerUp(centreOf(*first));
    reflow(*page.root);
    CHECK(visiblePage(tabs)->title() == "表单页");
    CHECK(visibleTextBox(tabs) == field);
    CHECK(effectivelyVisible(*field));
    CHECK(field->text() == "abc");

    // 页面里有焦点时程序化切换：焦点被清掉。
    REQUIRE(router.focus().focus(*field));
    tabs.selectedIndex(1);
    reflow(*page.root);
    CHECK(router.focus().focused() == nullptr);
    CHECK(visiblePage(tabs)->title() == "其它页");

    // 更新 TabItem 的页面元素：页面根类型不变时就地协调，不额外挂一份。
    Page replacement;
    replacement.title("新表单页");
    replacement.children({Element(Button("新内容"))});
    first->page(Element(replacement));
    reflow(*page.root);
    tabs.selectedIndex(0);
    reflow(*page.root);
    CHECK(visiblePage(tabs)->title() == "新表单页");
    REQUIRE(visibleButton(tabs) != nullptr);
    std::vector<Page*> mounted;
    collectPages(tabs, mounted);
    CHECK(mounted.size() == 2);

    // 选中的标签被禁用后，选中落到下一个可用标签（不回调）。
    int changes = 0;
    tabs.onSelectionChanged([&changes](int) { ++changes; });
    first->enabled(false);
    reflow(*page.root);
    CHECK(tabs.selectedIndex() == 1);
    CHECK(changes == 0);
    CHECK(second->isSelected());
}

TEST_CASE("A tab control element carries selected index, binding and command",
          "[tabcontrol]") {
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 声明式的 SelectedIndexProperty 在子项协调之前到达：记住请求，子项挂好后选中。
    TabsPage declared = mountTabs(
        dispatcher, reconciler,
        tabsElement({
            tabElement("一", pageElement("页一", "1")),
            tabElement("二", pageElement("页二", "2")),
        }) | jewel::as<TabControl> | jewel::properties::SelectedIndex << 1);
    CHECK(declared.tabs->selectedIndex() == 1);
    CHECK(declared.tabs->selectedItem() == declared.tabs->itemAt(1));
    CHECK(visiblePage(*declared.tabs)->title() == "页二");

    // 双向绑定与命令：用户切换写回模型并触发命令；程序化写入只写回模型。
    jewel::Property<int> bound{0};
    int fired = 0;
    TabsPage page = mountTabs(
        dispatcher, reconciler,
        tabsElement({
            tabElement("一", pageElement("页一", "1")),
            tabElement("二", pageElement("页二", "2")),
        })
            | jewel::as<TabControl>
            | jewel::properties::SelectedIndex << jewel::bindTwoWay(bound)
            | jewel::properties::OnCommand << [&fired] { ++fired; });
    TabControl& tabs = *page.tabs;
    CHECK(tabs.selectedIndex() == 0);
    CHECK(bound.get() == 0);

    InputRouter router(*page.root);
    TabItem* second = tabs.itemAt(1);
    REQUIRE(second != nullptr);
    router.pointerDown(centreOf(*second));
    router.pointerUp(centreOf(*second));
    CHECK(tabs.selectedIndex() == 1);
    CHECK(bound.get() == 1);
    CHECK(fired == 1);

    tabs.selectedIndex(0);
    CHECK(tabs.selectedIndex() == 0);
    CHECK(bound.get() == 0);
    CHECK(fired == 1);
}

TEST_CASE("A tab command can be removed without losing the selection handler", "[tabcontrol]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int result = 0;
    TabControl prototype;
    prototype.children({tabElement("A", pageElement("A", "1")),
                        tabElement("B", pageElement("B", "2"))});
    prototype.onSelectionChanged([&](int index) { result = index + 1; });
    const Element plain = prototype;
    auto page = mountTabs(dispatcher, reconciler, plain | jewel::properties::OnCommand << [&] { result = 3; });
    InputRouter router(*page.root);
    const auto click = [&](int index) {
        auto* item = page.tabs->itemAt(index);
        REQUIRE(item);
        router.pointerDown(centreOf(*item));
        router.pointerUp(centreOf(*item));
        CHECK(page.tabs->selectedIndex() == index);
    };
    click(1);
    CHECK(result == 3);
    reconciler.reconcile(plain, *page.root);
    reflow(*page.root);
    click(0);
    CHECK(result == 1);
}

TEST_CASE("A tab item measures its label and paints its hover state",
          "[tabitem]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    TabItem prototype;
    prototype.header("标签");
    prototype.selected(true);
    Ref<Widget> root = reconciler.mount(Element(prototype), dispatcher);
    REQUIRE(root);
    auto* item = dynamic_cast<TabItem*>(root.get());
    REQUIRE(item != nullptr);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, kHeight});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 200.0f, 48.0f});
    CHECK(item->layoutBounds().width == 200.0f);
    CHECK(item->layoutBounds().height == 48.0f);

    // 悬停状态层盖住标签本体。
    InputRouter router(*root);
    router.pointerMove(Point{100.0f, 24.0f});
    std::vector<Rect> painted = fills(*root);
    CHECK(hasFill(painted, Rect{0.0f, 0.0f, 200.0f, 48.0f}));
    router.pointerLeave();
    CHECK_FALSE(hasFill(fills(*root), Rect{0.0f, 0.0f, 200.0f, 48.0f}));

    // TabItem 本身不画选中指示条：那由 TabControl 的指示条层统一绘制。
    CHECK_FALSE(hasFill(fills(*root), Rect{0.0f, 45.0f, 200.0f, 3.0f}));
}
