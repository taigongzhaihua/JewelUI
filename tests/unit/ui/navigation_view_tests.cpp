// 导航视图（设计 05 §7.1.24）：自适应显示方式、面板开合与遮罩、条目选中/漫游、
// 搜索框集成、元素槽保活、声明式绑定与回调载荷，以及 MD3 面板/导航项渲染。

#include <catch_amalgamated.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include <render/api/scene.hpp>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"

#include "support/design_guard.hpp"

using jewel::Color;
using jewel::Command;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::ListItem;
using jewel::Modifier;
using jewel::NavigationItem;
using jewel::NavigationItemKind;
using jewel::NavigationView;
using jewel::NavigationViewPaneDisplayMode;
using jewel::Point;
using jewel::PopupPlacement;
using jewel::Property;
using jewel::Rect;
using jewel::Ref;
using jewel::SearchBox;
using jewel::Size;
using jewel::TextBlock;
using jewel::TextBox;
using jewel::TooltipService;
using jewel::VectorImage;
using jewel::Widget;
using jewel::detail::Reconciler;
using jewel::style::ColorRole;
using jewel::style::StandardIcon;

namespace {

constexpr float kWidth = 900.0f;
constexpr float kHeight = 600.0f;

template <StandardIcon Icon>
Ref<NavigationItem> makeItem(std::string text) {
    Ref<NavigationItem> item(new NavigationItem(std::move(text)));
    item->content(
        Ref<Widget>(new VectorImage(jewel::style::standardIcon<Icon>())));
    return item;
}

void relayout(Widget& root, Size size) {
    jewel::detail::measureWidget(root, size);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, size.width, size.height});
}

template <class T>
void collectAll(Widget& widget, std::vector<T*>& out) {
    for (const Ref<Widget>& child : widget.children()) {
        if (child == nullptr) {
            continue;
        }
        if (auto* match = dynamic_cast<T*>(child.get()); match != nullptr) {
            out.push_back(match);
        }
        collectAll(*child, out);
    }
}

template <class T>
T* findFirst(Widget& root) {
    std::vector<T*> found;
    collectAll(root, found);
    return found.empty() ? nullptr : found.front();
}

TextBlock* findText(Widget& root, std::string_view text) {
    std::vector<TextBlock*> blocks;
    collectAll(root, blocks);
    for (TextBlock* block : blocks) {
        if (block->text() == text) {
            return block;
        }
    }
    return nullptr;
}

bool approx(float lhs, float rhs, float tolerance = 0.6f) {
    return std::abs(lhs - rhs) <= tolerance;
}

bool approxRect(const Rect& lhs, const Rect& rhs, float tolerance = 0.6f) {
    return approx(lhs.x, rhs.x, tolerance) && approx(lhs.y, rhs.y, tolerance) &&
           approx(lhs.width, rhs.width, tolerance) && approx(lhs.height, rhs.height, tolerance);
}

bool approxColor(const Color& lhs, const Color& rhs, float tolerance = 0.002f) {
    return std::abs(lhs.r - rhs.r) <= tolerance && std::abs(lhs.g - rhs.g) <= tolerance &&
           std::abs(lhs.b - rhs.b) <= tolerance && std::abs(lhs.a - rhs.a) <= tolerance;
}

jewel::render::SceneSnapshot renderScene(Widget& root, Size viewport) {
    jewel::detail::SceneBuildOptions options;
    options.viewport = {viewport.width, viewport.height};
    jewel::detail::SceneComposer composer;
    return composer.build(root, options);
}

bool hasFill(const jewel::render::SceneSnapshot& scene, const Rect& bounds, const Color& color) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint != jewel::render::ShapePaint::Fill) {
            continue;
        }
        const Rect shapeBounds = item.shape.transformed(item.transform).bounds();
        if (!approxRect(shapeBounds, bounds)) {
            continue;
        }
        const std::optional<Color> flat = item.brush.flatColor();
        if (flat.has_value() && approxColor(*flat, color)) {
            return true;
        }
    }
    return false;
}

bool hasShadow(const jewel::render::SceneSnapshot& scene) {
    for (const jewel::render::ShapeItem& item : scene.items) {
        if (item.paint == jewel::render::ShapePaint::Shadow) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE("A navigation item mounts as its own control with explicit forms", "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(Element(NavigationItem("Home").compact(true)), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, Size{200.0f, 100.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 200.0f, 100.0f});
    auto* item = dynamic_cast<NavigationItem*>(root.get());
    REQUIRE(item != nullptr);
    CHECK(item->text() == "Home");
    CHECK(item->compact());
    CHECK(item->getProperty(NavigationItem::CompactProperty));
    item->compact(false);
    CHECK_FALSE(item->compact());
    CHECK_FALSE(item->getProperty(NavigationItem::CompactProperty));
}

TEST_CASE("A navigation view mounts its pane, header, content and item rows",
          "[navigationview]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
    Ref<NavigationItem> settings = makeItem<StandardIcon::Settings>("设置");

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .paneHeader(Element(TextBlock("JewelUI")))
        .paneFooter(Element(TextBlock("v0.1")))
        .header(Element(TextBlock("主页标题")))
        .content(Element(TextBlock("页面内容")))
        .items({home, files})
        .footerItems({settings})
        .selectedIndex(0);

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{kWidth, kHeight});

    CHECK(view->paneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(view->isPaneOpen());
    CHECK(view->itemCount() == 3);
    CHECK(view->items().size() == 2);
    CHECK(view->footerItems().size() == 1);
    CHECK(view->itemAt(0) == home.get());
    CHECK(view->itemAt(2) == settings.get());
    CHECK(view->itemAt(3) == nullptr);
    CHECK(view->selectedIndex() == 0);
    CHECK(view->selectedItem() == home.get());
    CHECK(home->isSelected());
    CHECK_FALSE(files->isSelected());
    CHECK(!home->compact());
    CHECK_FALSE(files->compact());
    CHECK_FALSE(home->showsDivider());

    // 面板宽 320：开合按钮在顶部 56 的行里，主条目紧随其后；页脚条目贴底，
    // 内容区从 x = 320 开始。
    const Rect homeRect = home->boundsInRoot();
    CHECK(approx(homeRect.x, 0.0f));
    CHECK(approx(homeRect.y, 56.0f));
    CHECK(approx(homeRect.width, 320.0f));
    CHECK(approx(homeRect.height, 56.0f));
    const Rect filesRect = files->boundsInRoot();
    CHECK(approx(filesRect.y, 112.0f));
    const Rect settingsRect = settings->boundsInRoot();
    CHECK(approx(settingsRect.width, 320.0f));
    CHECK(settingsRect.y > 400.0f);

    TextBlock* paneHeader = findText(*root, "JewelUI");
    REQUIRE(paneHeader != nullptr);
    CHECK(paneHeader->boundsInRoot().x >= 56.0f);
    TextBlock* pageHeader = findText(*root, "主页标题");
    REQUIRE(pageHeader != nullptr);
    CHECK(pageHeader->boundsInRoot().x >= 320.0f);
    TextBlock* content = findText(*root, "页面内容");
    REQUIRE(content != nullptr);
    CHECK(content->boundsInRoot().x >= 320.0f);
    CHECK(findText(*root, "v0.1") != nullptr);
}

TEST_CASE("A navigation view selects and invokes items by pointer and keyboard",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
    Ref<NavigationItem> settings = makeItem<StandardIcon::Settings>("设置");
    std::vector<int> selected;
    std::vector<int> invoked;
    int paneEvents = 0;

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .items({home, files})
        .footerItems({settings})
        .selectedIndex(0)
        .onSelectionChanged([&selected](int index) { selected.push_back(index); })
        .onItemInvoked([&invoked](int index) { invoked.push_back(index); })
        .onPaneOpenChanged([&paneEvents](bool) { ++paneEvents; });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{kWidth, kHeight});
    InputRouter router(*root);

    // 点击第二行：选中切到 1，两个回调依次收到 1；内嵌模式面板保持打开。
    const Rect filesRect = files->boundsInRoot();
    const Point filesPoint{filesRect.x + filesRect.width * 0.75f,
                           filesRect.y + filesRect.height * 0.5f};
    router.pointerMove(filesPoint);
    router.pointerDown(filesPoint);
    router.pointerUp(filesPoint);
    CHECK(view->selectedIndex() == 1);
    CHECK(files->isSelected());
    CHECK_FALSE(home->isSelected());
    REQUIRE(selected.size() == 1);
    CHECK(selected.back() == 1);
    REQUIRE(invoked.size() == 1);
    CHECK(invoked.back() == 1);
    CHECK(view->isPaneOpen());
    CHECK(paneEvents == 0);

    // 方向键只在条目之间移动焦点，不改变选中；回车激活聚焦的条目。
    REQUIRE(router.focus().focus(*files));
    CHECK(router.keyDown(KeyCode::End, Modifier::None, false));
    CHECK(router.focus().focused() == settings.get());
    CHECK(view->selectedIndex() == 1);
    CHECK(router.keyDown(KeyCode::Enter, Modifier::None, false));
    CHECK(view->selectedIndex() == 2);
    REQUIRE(selected.size() == 2);
    CHECK(selected.back() == 2);
    REQUIRE(invoked.size() == 2);
    CHECK(invoked.back() == 2);

    CHECK(router.keyDown(KeyCode::Home, Modifier::None, false));
    CHECK(router.focus().focused() == home.get());
    CHECK(router.keyDown(KeyCode::Space, Modifier::None, false));
    CHECK(view->selectedIndex() == 0);
    CHECK(invoked.back() == 0);

    // 程序化写入只改选中，不回调。
    selected.clear();
    invoked.clear();
    view->selectedIndex(1);
    CHECK(view->selectedIndex() == 1);
    CHECK(files->isSelected());
    CHECK(selected.empty());
    CHECK(invoked.empty());

    // 越界或空条目落到“无选中”。
    view->selectedIndex(99);
    CHECK(view->selectedIndex() == -1);
    CHECK_FALSE(files->isSelected());
    CHECK(view->selectedItem() == nullptr);
}

TEST_CASE("A navigation view adapts Auto display mode to width", "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
    std::vector<bool> paneEvents;

    NavigationView nav;
    nav.items({home, files})
        .searchVisible(true)
        .searchPlaceholder("搜索")
        .header(Element(TextBlock("HEADER")))
        .content(Element(TextBlock("CONTENT")))
        .selectedIndex(0)
        .onPaneOpenChanged([&paneEvents](bool open) { paneEvents.push_back(open); });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    SearchBox* search = findFirst<SearchBox>(*root);
    REQUIRE(search != nullptr);
    TextBlock* content = findText(*root, "CONTENT");
    REQUIRE(content != nullptr);

    // 宽屏：Auto 解析为 Left，默认展开，面板 320。
    relayout(*root, Size{1200.0f, 600.0f});
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(view->isPaneOpen());
    CHECK(!home->compact());
    CHECK(approx(home->boundsInRoot().width, 320.0f));
    CHECK(content->boundsInRoot().x >= 319.0f);
    CHECK(search->isVisible());

    // 中屏：LeftCompact，收起为 48 宽图标窄栏；条目换成紧凑样式，搜索框隐藏。
    relayout(*root, Size{800.0f, 600.0f});
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::LeftCompact);
    CHECK_FALSE(view->isPaneOpen());
    CHECK(home->compact());
    CHECK(approx(home->boundsInRoot().width, 48.0f));
    CHECK(content->boundsInRoot().x >= 47.0f);
    CHECK(content->boundsInRoot().x < 60.0f);
    CHECK_FALSE(search->isVisible());
    REQUIRE(home->children().size() == 1);
    const Rect iconRect = home->children().front()->boundsInRoot();
#if defined(JEWEL_DESIGN_IS_EVERYDAY)
    CHECK(approx(iconRect.width, 16.0f));
    CHECK(approx(iconRect.x, 16.0f));
#else
    CHECK(approx(iconRect.width, 24.0f));
    CHECK(approx(iconRect.x, 12.0f));
#endif
    // 展开与收起共用同一枚可见开合按钮，而不是按形态各建一个。
    std::vector<jewel::IconButton*> toggles;
    collectAll(*root, toggles);
    std::size_t visibleToggles = 0;
    for (jewel::IconButton* button : toggles) {
        if (button->isVisible()) {
            ++visibleToggles;
        }
    }
    CHECK(visibleToggles == 1);

    // 窄屏：LeftMinimal，面板收起不占空间；内容区铺满，开合按钮移到内容标题行。
    relayout(*root, Size{500.0f, 600.0f});
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::LeftMinimal);
    CHECK_FALSE(view->isPaneOpen());
    CHECK(!home->compact());
    CHECK(content->boundsInRoot().x < 5.0f);

    // 点击内容标题行的开合按钮：浮层打开，触发用户开合回调。
    InputRouter router(*root);
    router.pointerDown(Point{28.0f, 24.0f});
    router.pointerUp(Point{28.0f, 24.0f});
    CHECK(view->isPaneOpen());
    REQUIRE(paneEvents.size() == 1);
    CHECK(paneEvents.back());
    relayout(*root, Size{500.0f, 600.0f});
    CHECK(approx(home->boundsInRoot().width, 320.0f));

    // 点击遮罩：用户收起，回调 false，内容区重新铺满。
    router.pointerMove(Point{450.0f, 300.0f});
    router.pointerDown(Point{450.0f, 300.0f});
    router.pointerUp(Point{450.0f, 300.0f});
    CHECK_FALSE(view->isPaneOpen());
    REQUIRE(paneEvents.size() == 2);
    CHECK_FALSE(paneEvents.back());

    // 回到宽屏：Auto 自动展开。
    relayout(*root, Size{1200.0f, 600.0f});
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(view->isPaneOpen());
    CHECK(paneEvents.size() == 2);
}

TEST_CASE("A navigation view toggles with the pane button and closes on Escape",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    std::vector<bool> paneEvents;

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::LeftMinimal)
        .isPaneOpen(false)
        .content(Element(TextBlock("CONTENT")))
        .items({home})
        .onPaneOpenChanged([&paneEvents](bool open) { paneEvents.push_back(open); });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{600.0f, 400.0f});
    InputRouter router(*root);

    // 程序化开合不触发回调。
    view->isPaneOpen(true);
    CHECK(paneEvents.empty());
    relayout(*root, Size{600.0f, 400.0f});
    CHECK(view->isPaneOpen());

    // 面板顶部按钮（8,8,40×40 中心 28,28）收起面板。
    router.pointerDown(Point{28.0f, 28.0f});
    router.pointerUp(Point{28.0f, 28.0f});
    CHECK_FALSE(view->isPaneOpen());
    REQUIRE(paneEvents.size() == 1);
    CHECK_FALSE(paneEvents.back());
    relayout(*root, Size{600.0f, 400.0f});

    // 打开后按 Esc 收起浮层面板。
    view->isPaneOpen(true);
    relayout(*root, Size{600.0f, 400.0f});
    CHECK(router.keyDown(KeyCode::Escape, Modifier::None, false));
    CHECK_FALSE(view->isPaneOpen());
    REQUIRE(paneEvents.size() == 2);
    CHECK_FALSE(paneEvents.back());

    // 关闭状态下 Esc 不处理。
    CHECK_FALSE(router.keyDown(KeyCode::Escape, Modifier::None, false));
    CHECK(paneEvents.size() == 2);

    // 左内嵌模式没有遮罩：点击面板外不会收起。
    view->paneDisplayMode(NavigationViewPaneDisplayMode::Left);
    view->isPaneOpen(true);
    relayout(*root, Size{600.0f, 400.0f});
    router.pointerMove(Point{500.0f, 200.0f});
    router.pointerDown(Point{500.0f, 200.0f});
    router.pointerUp(Point{500.0f, 200.0f});
    CHECK(view->isPaneOpen());
    CHECK(paneEvents.size() == 2);
}

TEST_CASE("A navigation view pane search box emits live text and submit callbacks",
          "[navigationview]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
    std::vector<std::string> edits;
    std::vector<std::string> submits;

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .searchVisible(true)
        .searchPlaceholder("搜索")
        .searchText("abc")
        .items({home, files})
        .onSearchTextChanged([&edits](const std::string& text) { edits.push_back(text); })
        .onSearchSubmitted([&submits](const std::string& text) { submits.push_back(text); });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{600.0f, 500.0f});

    SearchBox* search = findFirst<SearchBox>(*root);
    REQUIRE(search != nullptr);
    CHECK(search->placeholder() == "搜索");
    CHECK(search->text() == "abc");
    CHECK(view->searchText() == "abc");
    CHECK(search->isVisible());
    const Rect searchRect = search->boundsInRoot();
    CHECK(approx(searchRect.x, 12.0f));
    CHECK(approx(searchRect.y, 60.0f));
    CHECK(approx(searchRect.width, 296.0f));
    CHECK(approx(searchRect.height, 56.0f));
    CHECK(approx(home->boundsInRoot().y, 120.0f));

    std::vector<std::string> observed;
    const jewel::Subscription subscription = view->observeProperty(
        NavigationView::SearchTextProperty,
        [&observed](const std::string& text) { observed.push_back(text); });

    REQUIRE(search->children().size() == 1);
    auto* field = dynamic_cast<TextBox*>(search->children().front().get());
    REQUIRE(field != nullptr);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*field));
    router.textInput("d");
    CHECK(view->searchText() == "abcd");
    REQUIRE_FALSE(edits.empty());
    CHECK(edits.back() == "abcd");
    REQUIRE_FALSE(observed.empty());
    CHECK(observed.back() == "abcd");

    // 程序化写入只通知属性观察者，不触发用户回调。
    const std::size_t editCount = edits.size();
    view->searchText("zzz");
    CHECK(search->text() == "zzz");
    CHECK(edits.size() == editCount);
    CHECK(observed.back() == "zzz");

    REQUIRE(router.focus().focus(*field));
    CHECK(router.keyDown(KeyCode::Enter, Modifier::None, false));
    REQUIRE(submits.size() == 1);
    CHECK(submits.back() == "zzz");

    // 窄栏形态隐藏搜索框，展开后恢复。
    view->paneDisplayMode(NavigationViewPaneDisplayMode::LeftCompact);
    view->isPaneOpen(false);
    relayout(*root, Size{600.0f, 500.0f});
    CHECK_FALSE(search->isVisible());
    view->isPaneOpen(true);
    relayout(*root, Size{600.0f, 500.0f});
    CHECK(search->isVisible());
}

TEST_CASE("A navigation view paints MD3 surfaces, pills and scrim", "[navigationview]") {
    JEWEL_SKIP_UNLESS_MD3();
    const Size size{480.0f, 300.0f};

    // 展开的内嵌面板：根底色 Surface、面板 SurfaceContainerLow、右缘分隔线、选中药丸。
    {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
        Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
        NavigationView nav;
        nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
            .isPaneOpen(true)
            .items({home, files})
            .selectedIndex(0);
        Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
        REQUIRE(root);
        relayout(*root, size);
        auto* view = dynamic_cast<NavigationView*>(root.get());
        REQUIRE(view != nullptr);
        const jewel::Theme& theme = view->theme();

        const jewel::render::SceneSnapshot scene = renderScene(*root, size);
        CHECK(hasFill(scene, Rect{0.0f, 0.0f, 480.0f, 300.0f},
                      theme.color(ColorRole::Surface)));
        CHECK(hasFill(scene, Rect{0.0f, 0.0f, 320.0f, 300.0f},
                      theme.color(ColorRole::SurfaceContainerLow)));
        CHECK(hasFill(scene, Rect{319.0f, 0.0f, 1.0f, 300.0f},
                      theme.color(ColorRole::OutlineVariant)));
        CHECK(hasFill(scene, Rect{12.0f, 56.0f, 296.0f, 56.0f},
                      theme.color(ColorRole::SecondaryContainer)));
        CHECK_FALSE(hasFill(scene, Rect{12.0f, 112.0f, 296.0f, 56.0f},
                            theme.color(ColorRole::SecondaryContainer)));
        CHECK_FALSE(hasShadow(scene));
    }

    // 紧凑窄栏：48 宽面板，选中指示器缩成 40×32 并居中。
    {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
        NavigationView nav;
        nav.paneDisplayMode(NavigationViewPaneDisplayMode::LeftCompact)
            .isPaneOpen(false)
            .items({home})
            .selectedIndex(0);
        Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
        REQUIRE(root);
        relayout(*root, size);
        auto* view = dynamic_cast<NavigationView*>(root.get());
        REQUIRE(view != nullptr);
        const jewel::Theme& theme = view->theme();

        const jewel::render::SceneSnapshot scene = renderScene(*root, size);
        CHECK(hasFill(scene, Rect{4.0f, 68.0f, 40.0f, 32.0f},
                      theme.color(ColorRole::SecondaryContainer)));
        CHECK(hasFill(scene, Rect{0.0f, 0.0f, 48.0f, 300.0f},
                      theme.color(ColorRole::SurfaceContainerLow)));
    }

    // 浮层打开：面板有抬升阴影，32% scrim 盖住整块内容。
    {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
        NavigationView nav;
        nav.paneDisplayMode(NavigationViewPaneDisplayMode::LeftMinimal)
            .isPaneOpen(true)
            .items({home})
            .selectedIndex(0);
        Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
        REQUIRE(root);
        relayout(*root, size);
        auto* view = dynamic_cast<NavigationView*>(root.get());
        REQUIRE(view != nullptr);
        const jewel::Theme& theme = view->theme();

        const jewel::render::SceneSnapshot scene = renderScene(*root, size);
        const Color scrim = theme.color(ColorRole::Scrim);
        CHECK(hasFill(scene, Rect{0.0f, 0.0f, 480.0f, 300.0f},
                      Color{scrim.r, scrim.g, scrim.b, scrim.a * 0.32f}));
        CHECK(hasShadow(scene));
    }
}

TEST_CASE("A navigation view element carries bindings, commands and payload callbacks",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
    Property<NavigationViewPaneDisplayMode> mode{NavigationViewPaneDisplayMode::LeftMinimal};
    Property<int> selected{1};
    std::vector<int> selectionEvents;
    std::vector<int> invokeEvents;

    NavigationView nav;
    nav.items({home, files})
        .onSelectionChanged([&selectionEvents](int index) { selectionEvents.push_back(index); })
        .onItemInvoked([&invokeEvents](int index) { invokeEvents.push_back(index); });
    Ref<Widget> root = reconciler.mount(
        Element(std::move(nav))
            .withBinding(NavigationView::PaneDisplayModeProperty, jewel::bind(mode))
            .withBinding(NavigationView::SelectedIndexProperty, jewel::bindTwoWay(selected)),
        dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{600.0f, 400.0f});

    CHECK(view->paneDisplayMode() == NavigationViewPaneDisplayMode::LeftMinimal);
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::LeftMinimal);
    CHECK(view->selectedIndex() == 1);
    CHECK(files->isSelected());

    mode.set(NavigationViewPaneDisplayMode::Left);
    relayout(*root, Size{600.0f, 400.0f});
    CHECK(view->paneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(view->isPaneOpen());

    InputRouter router(*root);
    const Rect homeRect = home->boundsInRoot();
    const Point point{homeRect.x + homeRect.width * 0.75f,
                      homeRect.y + homeRect.height * 0.5f};
    router.pointerDown(point);
    router.pointerUp(point);
    CHECK(view->selectedIndex() == 0);
    CHECK(selected.get() == 0);
    REQUIRE(selectionEvents.size() == 1);
    CHECK(selectionEvents.back() == 0);
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 0);

    // 声明式命令接到条目激活上。
    int fired = 0;
    int commandSelect = 0;
    Ref<NavigationItem> second = makeItem<StandardIcon::Folder>("第二项");
    NavigationView commandNav;
    commandNav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .items({second})
        .onSelectionChanged([&commandSelect](int) { ++commandSelect; });
    Ref<Widget> commandRoot = reconciler.mount(
        Element(std::move(commandNav)).withCommand(Command([&fired] { ++fired; })),
        dispatcher);
    REQUIRE(commandRoot);
    relayout(*commandRoot, Size{600.0f, 400.0f});
    InputRouter commandRouter(*commandRoot);
    const Rect secondRect = second->boundsInRoot();
    const Point secondPoint{secondRect.x + secondRect.width * 0.75f,
                            secondRect.y + secondRect.height * 0.5f};
    commandRouter.pointerDown(secondPoint);
    commandRouter.pointerUp(secondPoint);
    CHECK(commandSelect == 1);
    CHECK(fired == 1);

    // 禁用：点击与键盘都不响应。
    view->enabled(false);
    selectionEvents.clear();
    invokeEvents.clear();
    router.pointerDown(point);
    router.pointerUp(point);
    CHECK(selectionEvents.empty());
    CHECK(invokeEvents.empty());
    CHECK(view->selectedIndex() == 0);
    view->enabled(true);
    router.pointerDown(point);
    router.pointerUp(point);
    CHECK(view->selectedIndex() == 0);
    CHECK(selectionEvents.empty());
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 0);
}

TEST_CASE("Navigation items support headers, separators and nested expansion",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> header(new NavigationItem("分组"));
    header->kind(NavigationItemKind::Header);
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> parent = makeItem<StandardIcon::Folder>("文档");
    Ref<NavigationItem> child = makeItem<StandardIcon::FileText>("指南");
    Ref<NavigationItem> leaf = makeItem<StandardIcon::Bookmark>("子项");
    Ref<NavigationItem> sibling = makeItem<StandardIcon::Star>("收藏");
    Ref<NavigationItem> separator(new NavigationItem());
    separator->kind(NavigationItemKind::Separator);
    parent->items({child, sibling});
    child->items({leaf});

    std::vector<int> selectionEvents;
    std::vector<int> invokeEvents;
    std::vector<bool> expandEvents;
    parent->onExpandedChanged([&expandEvents](bool open) { expandEvents.push_back(open); });

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .items({header, home, parent, separator})
        .selectedIndex(0)
        .onSelectionChanged([&selectionEvents](int index) { selectionEvents.push_back(index); })
        .onItemInvoked([&invokeEvents](int index) { invokeEvents.push_back(index); });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{kWidth, kHeight});
    InputRouter router(*root);
    const auto click = [&router](Widget& item) {
        const Rect bounds = item.boundsInRoot();
        const Point point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
        router.pointerMove(point);
        router.pointerDown(point);
        router.pointerUp(point);
    };

    // 稳定先序下标：标题、主页、父项、子项、孙子项、兄弟项、分隔线。
    CHECK(view->itemCount() == 7);
    CHECK(view->itemAt(0) == header.get());
    CHECK(view->itemAt(2) == parent.get());
    CHECK(view->itemAt(3) == child.get());
    CHECK(view->itemAt(4) == leaf.get());
    CHECK(view->itemAt(6) == separator.get());
    // 标题/分隔线不可选中，也不能获得焦点或响应点击。
    CHECK(view->selectedIndex() == -1);
    CHECK_FALSE(header->isFocusable());
    CHECK_FALSE(separator->isFocusable());
    view->selectedIndex(0);
    CHECK(view->selectedIndex() == -1);
    view->selectedIndex(1);
    CHECK(view->selectedIndex() == 1);
    CHECK(home->isSelected());
    click(*header);
    click(*separator);
    CHECK(view->selectedIndex() == 1);
    CHECK(selectionEvents.empty());
    CHECK(invokeEvents.empty());

    // 折叠父项时子项不挂载，但下标保持稳定。
    CHECK(child->parent() == nullptr);
    CHECK(leaf->parent() == nullptr);
    CHECK(approx(separator->boundsInRoot().height, 9.0f));

    // 点击可展开的父项：选中 + 激活 + 切换展开，子项以更深层级出现。
    click(*parent);
    CHECK(view->selectedIndex() == 2);
    CHECK(parent->isExpanded());
    REQUIRE(selectionEvents.size() == 1);
    CHECK(selectionEvents.back() == 2);
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 2);
    REQUIRE_FALSE(expandEvents.empty());
    CHECK(expandEvents.back());
    relayout(*root, Size{kWidth, kHeight});
    CHECK(child->parent() != nullptr);
    CHECK(child->boundsInRoot().y > parent->boundsInRoot().y);
    CHECK(leaf->parent() == nullptr);

    click(*child);
    CHECK(view->selectedIndex() == 3);
    CHECK(child->isExpanded());
    relayout(*root, Size{kWidth, kHeight});
    CHECK(leaf->parent() != nullptr);
    CHECK(leaf->boundsInRoot().y > child->boundsInRoot().y);
    click(*sibling);
    CHECK(view->selectedIndex() == 5);
    CHECK(invokeEvents.back() == 5);

    // 程序化折叠保留当前选中下标；再次选中折叠中的孙子项会自动展开祖先。
    parent->isExpanded(false);
    relayout(*root, Size{kWidth, kHeight});
    CHECK(view->selectedIndex() == 5);
    CHECK(view->selectedItem() == sibling.get());
    CHECK(child->parent() == nullptr);
    view->selectedIndex(4);
    CHECK(parent->isExpanded());
    CHECK(child->isExpanded());
    relayout(*root, Size{kWidth, kHeight});
    CHECK(leaf->parent() != nullptr);
    CHECK(leaf->isSelected());

    // 折叠隐藏当前聚焦项时，焦点收回到最近的可见祖先。
    REQUIRE(router.focus().focus(*leaf));
    parent->isExpanded(false);
    CHECK(router.focus().focused() == parent.get());
    expandEvents.clear();
    parent->isExpanded(true);
    REQUIRE(expandEvents.size() == 1);
    CHECK(expandEvents.back());
    relayout(*root, Size{kWidth, kHeight});

    // 键盘树漫游：→ 展开后进入首个子项，← 折叠或回到父项。
    REQUIRE(router.focus().focus(*parent));
    parent->isExpanded(false);
    relayout(*root, Size{kWidth, kHeight});
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(parent->isExpanded());
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == child.get());
    REQUIRE(router.focus().focus(*child));
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK_FALSE(child->isExpanded());
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK(router.focus().focused() == parent.get());
}

TEST_CASE("A navigation view pins settings, footer items and a back button",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> files = makeItem<StandardIcon::Folder>("文件");
    Ref<NavigationItem> help = makeItem<StandardIcon::CircleHelp>("帮助");
    Ref<NavigationItem> updates = makeItem<StandardIcon::Bell>("公告");
    std::vector<int> selectionEvents;
    std::vector<int> invokeEvents;
    int backRequests = 0;

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .openPaneLength(320.0f)
        .items({home, files})
        .footerItems({help, updates})
        .settingsVisible(true)
        .paneHeader(Element(TextBlock("JEWEL")))
        .paneFooter(Element(TextBlock("FOOTER")))
        .header(Element(TextBlock("TITLE")))
        .content(Element(TextBlock("BODY")))
        .backButtonVisible(true)
        .selectedIndex(0)
        .onSelectionChanged([&selectionEvents](int index) { selectionEvents.push_back(index); })
        .onItemInvoked([&invokeEvents](int index) { invokeEvents.push_back(index); })
        .onBackRequested([&backRequests] { ++backRequests; });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{kWidth, kHeight});
    InputRouter router(*root);

    CHECK(view->settingsVisible());
    REQUIRE(view->settingsItem() != nullptr);
    CHECK(view->settingsItem()->kind() == NavigationItemKind::Item);
    CHECK(view->settingsItem()->text() == "设置");
    CHECK(view->itemCount() == 5);
    CHECK(view->itemAt(4) == view->settingsItem().get());
    CHECK_FALSE(view->settingsItem()->children().empty());

    const Rect helpRect = help->boundsInRoot();
    const Rect updatesRect = updates->boundsInRoot();
    const Rect settingsRect = view->settingsItem()->boundsInRoot();
    TextBlock* paneFooter = findText(*root, "FOOTER");
    REQUIRE(paneFooter != nullptr);
    CHECK(updatesRect.y > helpRect.y);
    CHECK(settingsRect.y > updatesRect.y);
    CHECK(paneFooter->boundsInRoot().y > settingsRect.y);
    CHECK(approx(settingsRect.width, 320.0f));

    // 点击设置项得到稳定统一下标 4。
    const Point settingsPoint{settingsRect.x + settingsRect.width * 0.5f,
                              settingsRect.y + settingsRect.height * 0.5f};
    router.pointerMove(settingsPoint);
    router.pointerDown(settingsPoint);
    router.pointerUp(settingsPoint);
    CHECK(view->selectedIndex() == 4);
    CHECK(view->settingsItem()->isSelected());
    REQUIRE(selectionEvents.size() == 1);
    CHECK(selectionEvents.back() == 4);
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 4);

    // 返回按钮位于内容标题区、开合按钮之后，标题之前。
    TextBlock* title = findText(*root, "TITLE");
    REQUIRE(title != nullptr);
    CHECK(title->boundsInRoot().x >= 320.0f + 40.0f);
    std::vector<jewel::IconButton*> buttons;
    collectAll(*root, buttons);
    jewel::IconButton* backButton = nullptr;
    for (jewel::IconButton* button : buttons) {
        const Rect bounds = button->boundsInRoot();
        if (button->isVisible() && bounds.x >= 320.0f) {
            backButton = button;
            break;
        }
    }
    REQUIRE(backButton != nullptr);
    const Rect backRect = backButton->boundsInRoot();
    CHECK(approx(backRect.x, 328.0f));
    const Point backPoint{backRect.x + backRect.width * 0.5f,
                          backRect.y + backRect.height * 0.5f};
    router.pointerMove(backPoint);
    router.pointerDown(backPoint);
    router.pointerUp(backPoint);
    CHECK(backRequests == 1);
    REQUIRE(router.focus().focus(*home));
    CHECK(router.keyDown(KeyCode::Left, Modifier::Alt, false));
    CHECK(backRequests == 2);

    // 禁用返回按钮后点击与 Alt+Left 都无效。
    view->backButtonEnabled(false);
    router.pointerDown(backPoint);
    router.pointerUp(backPoint);
    CHECK(backRequests == 2);
    REQUIRE(router.focus().focus(*home));
    CHECK_FALSE(router.keyDown(KeyCode::Left, Modifier::Alt, false));
    CHECK(backRequests == 2);
    view->backButtonEnabled(true);

    // 自定义设置项替换自动默认项；隐藏再显示时保留实例。
    Ref<NavigationItem> custom = makeItem<StandardIcon::Settings>("偏好设置");
    view->settingsItem(custom);
    relayout(*root, Size{kWidth, kHeight});
    CHECK(view->itemAt(4) == custom.get());
    CHECK(custom->isSelected());
    view->settingsVisible(false);
    relayout(*root, Size{kWidth, kHeight});
    CHECK(view->itemCount() == 4);
    CHECK(view->itemAt(4) == nullptr);
    CHECK(view->selectedIndex() == -1);
    CHECK(custom->parent() == nullptr);
    view->settingsVisible(true);
    relayout(*root, Size{kWidth, kHeight});
    CHECK(view->itemAt(4) == custom.get());
    CHECK(view->selectedIndex() == -1);
}

TEST_CASE("A compact navigation rail hides headers, separators and nested rows",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> header(new NavigationItem("分组"));
    header->kind(NavigationItemKind::Header);
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> parent = makeItem<StandardIcon::Folder>("文档");
    Ref<NavigationItem> child = makeItem<StandardIcon::FileText>("指南");
    Ref<NavigationItem> reference = makeItem<StandardIcon::FileText>("参考");
    Ref<NavigationItem> separator(new NavigationItem());
    separator->kind(NavigationItemKind::Separator);
    Property<std::string> helpText{"查看快捷键"};
    Ref<NavigationItem> help(new NavigationItem(dispatcher));
    help->text("帮助");
    help->content(Ref<Widget>(new VectorImage(jewel::style::standardIcon<StandardIcon::CircleHelp>())));
    help->bindProperty(TooltipService::TextProperty, jewel::bindTwoWay(helpText));
    help->setProperty(TooltipService::GapProperty, 11.0f);
    parent->items({child, reference});
    std::vector<bool> paneEvents;
    std::vector<int> selectionEvents;
    std::vector<int> invokeEvents;

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::LeftCompact)
        .isPaneOpen(false)
        .items({header, home, parent, separator})
        .footerItems({help})
        .settingsVisible(true)
        .onPaneOpenChanged([&paneEvents](bool open) { paneEvents.push_back(open); })
        .onSelectionChanged([&selectionEvents](int index) { selectionEvents.push_back(index); })
        .onItemInvoked([&invokeEvents](int index) { invokeEvents.push_back(index); });
    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{600.0f, 500.0f});

    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::LeftCompact);
    CHECK(header->parent() == nullptr);
    CHECK(separator->parent() == nullptr);
    CHECK(child->parent() == nullptr);
    CHECK(reference->parent() == nullptr);
    CHECK(home->parent() != nullptr);
    CHECK(parent->parent() != nullptr);
    CHECK(home->compact());
    CHECK(view->settingsItem()->compact());
    CHECK(view->settingsItem()->parent() != nullptr);
    CHECK(view->settingsItem()->boundsInRoot().y > help->boundsInRoot().y);

    // 一级条目在窄栏悬停显示标签提示条，附着在窗口内侧（左栏项优先右侧）。
    const jewel::TooltipOptions homeTip = TooltipService::optionsOf(*home);
    CHECK(homeTip.text == "主页");
    CHECK(homeTip.placement == PopupPlacement::Right);
    CHECK(homeTip.constrainToOwner);
    const jewel::TooltipOptions parentTip = TooltipService::optionsOf(*parent);
    CHECK(parentTip.text == "文档");
    CHECK(parentTip.placement == PopupPlacement::Right);
    CHECK(parentTip.constrainToOwner);
    CHECK(TooltipService::optionsOf(*help).text == "帮助\n查看快捷键");
    CHECK(TooltipService::optionsOf(*help).gap == 11.0f);
    CHECK(help->getProperty(TooltipService::TextProperty) == "查看快捷键");
    CHECK(helpText.get() == "查看快捷键");
    helpText.set("查看指南");
    CHECK(TooltipService::optionsOf(*help).text == "帮助\n查看指南");

    // 紧凑窄栏中展开父项不会显示嵌套行；二级列表改为挂在父项上的右侧弹出列表。
    parent->isExpanded(true);
    relayout(*root, Size{600.0f, 500.0f});
    CHECK(parent->isExpanded());
    CHECK(child->parent() == nullptr);
    auto* compactMenu = dynamic_cast<jewel::Menu*>(parent->flyout().get());
    REQUIRE(compactMenu != nullptr);
    REQUIRE(compactMenu->itemCount() == 2);
    REQUIRE(compactMenu->itemAt(0) != nullptr);
    REQUIRE(compactMenu->itemAt(1) != nullptr);
    CHECK(compactMenu->itemAt(0)->label() == "指南");
    CHECK(compactMenu->itemAt(1)->label() == "参考");
    CHECK(parent->flyoutPlacement() == PopupPlacement::Right);

    // 点击父项只打开二级弹出列表：不打开整块面板，也不改选中或触发父项激活。
    parent->isExpanded(false);
    relayout(*root, Size{600.0f, 500.0f});
    InputRouter router(*root);
    const Rect parentRect = parent->boundsInRoot();
    const Point parentPoint{parentRect.x + parentRect.width * 0.5f,
                            parentRect.y + parentRect.height * 0.5f};
    router.pointerMove(parentPoint);
    router.pointerDown(parentPoint);
    router.pointerUp(parentPoint);
    CHECK_FALSE(view->isPaneOpen());
    CHECK_FALSE(parent->isExpanded());
    CHECK(paneEvents.empty());
    CHECK(selectionEvents.empty());
    CHECK(invokeEvents.empty());
    CHECK(parent->flyout() != nullptr);

    // 选中弹出列表里的二级项走与普通条目相同的选中与激活路径，窄栏高亮其一级祖先。
    compactMenu = dynamic_cast<jewel::Menu*>(parent->flyout().get());
    REQUIRE(compactMenu != nullptr);
    REQUIRE(compactMenu->itemAt(1) != nullptr);
    compactMenu->itemAt(1)->performClick();
    CHECK(view->selectedIndex() == 4);
    REQUIRE(selectionEvents.size() == 1);
    CHECK(selectionEvents.back() == 4);
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 4);
    CHECK_FALSE(child->isSelected());
    CHECK(reference->isSelected());
    CHECK(parent->isSelected());

    // 弹出列表的选中标记与"打开时先高亮的那一行"跟随当前二级项，而不是永远第一项。
    CHECK_FALSE(compactMenu->itemAt(0)->selected());
    CHECK(compactMenu->itemAt(1)->selected());
    CHECK(compactMenu->initialHighlight() == 1);
    {
        jewel::detail::measureWidget(*compactMenu, Size{200.0f, 200.0f});
        jewel::detail::arrangeWidget(*compactMenu, Rect{0.0f, 0.0f, 200.0f, 200.0f});
        InputRouter menuRouter(*compactMenu);
        REQUIRE(menuRouter.focus().focus(*compactMenu));
        CHECK(compactMenu->highlighted() == 1);
    }

    // 宽列表模式不显示自动提示条，也不保留窄栏弹出列表。
    view->paneDisplayMode(NavigationViewPaneDisplayMode::Left);
    relayout(*root, Size{600.0f, 500.0f});
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(parent->flyout() == nullptr);
    CHECK(TooltipService::optionsOf(*home).text.empty());
    CHECK(TooltipService::optionsOf(*parent).text.empty());
    CHECK(TooltipService::optionsOf(*help).text == "查看指南");
    CHECK(helpText.get() == "查看指南");
    CHECK(TooltipService::optionsOf(*help).gap == 11.0f);
}

TEST_CASE("A navigation view lays out a top bar with overflow, footer and settings",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> header(new NavigationItem("分组"));
    header->kind(NavigationItemKind::Header);
    Ref<NavigationItem> home = makeItem<StandardIcon::Home>("主页");
    Ref<NavigationItem> parent = makeItem<StandardIcon::Folder>("文档");
    Ref<NavigationItem> child = makeItem<StandardIcon::FileText>("指南");
    Ref<NavigationItem> files = makeItem<StandardIcon::FileText>("文件");
    Ref<NavigationItem> help = makeItem<StandardIcon::CircleHelp>("帮助");
    parent->items({child});

    std::vector<int> selectionEvents;
    std::vector<int> invokeEvents;
    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Top)
        .paneToggleVisible(true)
        .searchVisible(true)
        .paneHeader(Element(TextBlock("PANE")))
        .paneFooter(Element(TextBlock("FOOT")))
        .header(Element(TextBlock("TITLE")))
        .content(Element(TextBlock("BODY")))
        .items({header, home, parent, files})
        .footerItems({help})
        .settingsVisible(true)
        .backButtonVisible(true)
        .selectedIndex(1)
        .onSelectionChanged([&selectionEvents](int index) { selectionEvents.push_back(index); })
        .onItemInvoked([&invokeEvents](int index) { invokeEvents.push_back(index); });

    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{kWidth, kHeight});

    CHECK(view->paneDisplayMode() == NavigationViewPaneDisplayMode::Top);
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::Top);
    CHECK(header->parent() == nullptr);
    CHECK(child->parent() == nullptr);
    REQUIRE(parent->parent() != nullptr);

    const Rect homeRect = home->boundsInRoot();
    const Rect parentRect = parent->boundsInRoot();
    const Rect filesRect = files->boundsInRoot();
    const Rect helpRect = help->boundsInRoot();
    const Rect settingsRect = view->settingsItem()->boundsInRoot();
    REQUIRE(homeRect.width > 0.0f);
    REQUIRE(parentRect.width > 0.0f);
    CHECK(parentRect.x > homeRect.x);
    CHECK(filesRect.x > parentRect.x);
    CHECK(helpRect.x > filesRect.x);
    CHECK(settingsRect.x > helpRect.x);
    CHECK(approx(homeRect.y + homeRect.height * 0.5f,
                 parentRect.y + parentRect.height * 0.5f));
    CHECK(approx(settingsRect.y + settingsRect.height * 0.5f,
                 parentRect.y + parentRect.height * 0.5f));

    // 顶部条占满宽度，内容与页面标题区落在它下面，不再给侧栏让位。
    TextBlock* body = findText(*root, "BODY");
    REQUIRE(body != nullptr);
    CHECK(body->boundsInRoot().x < 20.0f);
    CHECK(body->boundsInRoot().y > homeRect.y + homeRect.height);

    TextBlock* title = findText(*root, "TITLE");
    REQUIRE(title != nullptr);
    CHECK(title->boundsInRoot().y >= homeRect.y + homeRect.height - 1.0f);
    const auto hiddenByAncestor = [](const Widget* widget) {
        for (const Widget* node = widget; node != nullptr; node = node->parent()) {
            if (!node->isVisible()) {
                return true;
            }
        }
        return false;
    };
    TextBlock* paneText = findText(*root, "PANE");
    REQUIRE(paneText != nullptr);
    CHECK(hiddenByAncestor(paneText));
    TextBlock* paneFooter = findText(*root, "FOOT");
    REQUIRE(paneFooter != nullptr);
    CHECK(hiddenByAncestor(paneFooter));

    // 顶部模式只有返回按钮可见：开合按钮与溢出按钮都隐藏。
    std::vector<jewel::IconButton*> visibleButtons;
    std::vector<jewel::IconButton*> allButtons;
    collectAll(*root, allButtons);
    for (jewel::IconButton* button : allButtons) {
        if (button->isVisible()) {
            visibleButtons.push_back(button);
        }
    }
    REQUIRE(visibleButtons.size() == 1);
    const Rect backRect = visibleButtons.front()->boundsInRoot();
    CHECK(approx(backRect.x, 8.0f));
    CHECK(backRect.y >= homeRect.y + homeRect.height - 1.0f);

    // 点击与键盘都在顶层横向条目上工作。
    InputRouter router(*root);
    const auto click = [&router](Widget& item) {
        const Rect bounds = item.boundsInRoot();
        const Point point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
        router.pointerMove(point);
        router.pointerDown(point);
        router.pointerUp(point);
    };
    click(*files);
    CHECK(view->selectedIndex() == 4);
    CHECK(files->isSelected());
    REQUIRE(selectionEvents.size() == 1);
    CHECK(selectionEvents.back() == 4);
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 4);

    REQUIRE(router.focus().focus(*home));
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == parent.get());
    CHECK(router.keyDown(KeyCode::Down, Modifier::None, false));
    CHECK(router.focus().focused() == files.get());
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK(router.focus().focused() == parent.get());
    CHECK(router.keyDown(KeyCode::End, Modifier::None, false));
    CHECK(router.focus().focused() == view->settingsItem().get());

    // 选中折叠中的子项时，顶部条高亮它的顶层祖先。
    view->selectedIndex(3);
    CHECK(view->selectedIndex() == 3);
    CHECK(child->isSelected());
    CHECK(parent->isSelected());

    // 切回左侧模式后，标题、子项与面板部件恢复挂载。
    view->paneDisplayMode(NavigationViewPaneDisplayMode::Left);
    relayout(*root, Size{kWidth, kHeight});
    CHECK(view->effectivePaneDisplayMode() == NavigationViewPaneDisplayMode::Left);
    CHECK(header->parent() != nullptr);
    CHECK(child->parent() != nullptr);
    CHECK(home->boundsInRoot().y > title->boundsInRoot().y);
}

TEST_CASE("A top navigation bar moves overflow items into a more menu",
          "[navigationview]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    std::vector<Ref<NavigationItem>> items{
        makeItem<StandardIcon::Home>("主页"),
        makeItem<StandardIcon::Folder>("文件管理"),
        makeItem<StandardIcon::FileText>("数据统计"),
        makeItem<StandardIcon::Star>("收藏夹"),
        makeItem<StandardIcon::Bell>("通知中心"),
        makeItem<StandardIcon::Clock>("最近访问"),
    };
    std::vector<int> selectionEvents;
    std::vector<int> invokeEvents;
    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Top)
        .items(items)
        .selectedIndex(0)
        .onSelectionChanged([&selectionEvents](int index) { selectionEvents.push_back(index); })
        .onItemInvoked([&invokeEvents](int index) { invokeEvents.push_back(index); });
    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    relayout(*root, Size{200.0f, 400.0f});

    REQUIRE(items[0]->boundsInRoot().width > 0.0f);
    CHECK(items[0]->boundsInRoot().x < 200.0f);
    std::size_t overflowed = 0;
    for (const Ref<NavigationItem>& item : items) {
        if (item->boundsInRoot().x >= 200.0f) {
            ++overflowed;
        }
    }
    REQUIRE(overflowed > 0);

    jewel::IconButton* overflowButton = nullptr;
    std::vector<jewel::IconButton*> buttons;
    collectAll(*root, buttons);
    for (jewel::IconButton* button : buttons) {
        if (button->isVisible()) {
            overflowButton = button;
            break;
        }
    }
    REQUIRE(overflowButton != nullptr);
    const Rect overflowRect = overflowButton->boundsInRoot();
    CHECK(overflowRect.x + overflowRect.width <= 200.0f + 0.6f);
    CHECK(overflowRect.y < items[0]->boundsInRoot().y + items[0]->boundsInRoot().height);
    auto* overflowMenu = dynamic_cast<jewel::Menu*>(overflowButton->flyout().get());
    REQUIRE(overflowMenu != nullptr);
    CHECK(overflowMenu->itemCount() == overflowed);
    CHECK(items[0]->isFocusable());
    REQUIRE(overflowMenu->itemAt(0) != nullptr);
    CHECK(overflowMenu->itemAt(0)->label() == items[1]->text());
    overflowMenu->itemAt(0)->performClick();
    CHECK(view->selectedIndex() == 1);
    CHECK(items[1]->isSelected());
    REQUIRE(selectionEvents.size() == 1);
    CHECK(selectionEvents.back() == 1);
    REQUIRE(invokeEvents.size() == 1);
    CHECK(invokeEvents.back() == 1);

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*items[0]));
    CHECK(router.keyDown(KeyCode::Right, Modifier::None, false));
    CHECK(router.focus().focused() == overflowButton);
    CHECK(router.keyDown(KeyCode::Left, Modifier::None, false));
    CHECK(router.focus().focused() == items[0].get());

    // 拉宽后所有条目重新回到顶部条，溢出按钮隐藏。
    relayout(*root, Size{1600.0f, 400.0f});
    CHECK_FALSE(overflowButton->isVisible());
    for (const Ref<NavigationItem>& item : items) {
        CHECK(item->boundsInRoot().width > 0.0f);
        CHECK(item->boundsInRoot().x < 1600.0f);
        CHECK(item->isFocusable());
    }

    // 再次缩窄：溢出菜单按新的可见宽度重建。
    relayout(*root, Size{200.0f, 400.0f});
    CHECK(overflowButton->isVisible());
    REQUIRE(overflowButton->flyout() != nullptr);
    auto* narrowedMenu = dynamic_cast<jewel::Menu*>(overflowButton->flyout().get());
    REQUIRE(narrowedMenu != nullptr);
    CHECK(narrowedMenu->itemCount() > 0);
}

TEST_CASE("A navigation view paints MD3 nested rows, headers and separators",
          "[navigationview]") {
    JEWEL_SKIP_UNLESS_MD3();
    const Size size{480.0f, 300.0f};
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> header(new NavigationItem("分组"));
    header->kind(NavigationItemKind::Header);
    Ref<NavigationItem> parent = makeItem<StandardIcon::Folder>("文档");
    Ref<NavigationItem> child = makeItem<StandardIcon::FileText>("指南");
    Ref<NavigationItem> separator(new NavigationItem());
    separator->kind(NavigationItemKind::Separator);
    parent->items({child});
    parent->isExpanded(true);

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .items({header, parent, child, separator})
        .selectedIndex(2);
    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    relayout(*root, size);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    const jewel::Theme& theme = view->theme();
    const jewel::render::SceneSnapshot scene = renderScene(*root, size);

    // 标题 40 高占 56..96，父项 96..152，子项 152..208（层级 1 缩进 16），分隔槽 208..217。
    CHECK(approx(child->boundsInRoot().y, 152.0f));
    CHECK(hasFill(scene, Rect{28.0f, 152.0f, 280.0f, 56.0f},
                  theme.color(ColorRole::SecondaryContainer)));
    CHECK_FALSE(hasFill(scene, Rect{12.0f, 96.0f, 296.0f, 56.0f},
                        theme.color(ColorRole::SecondaryContainer)));
    CHECK(hasFill(scene, Rect{16.0f, 212.0f, 288.0f, 1.0f},
                  theme.color(ColorRole::OutlineVariant)));
}

TEST_CASE("A navigation child row refreshes its theme after being reattached", "[navigationview]") {
    const Size size{480.0f, 300.0f};
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<NavigationItem> parent = makeItem<StandardIcon::Folder>("文档");
    Ref<NavigationItem> child = makeItem<StandardIcon::FileText>("指南");
    parent->items({child});
    parent->isExpanded(true);

    NavigationView nav;
    nav.paneDisplayMode(NavigationViewPaneDisplayMode::Left)
        .isPaneOpen(true)
        .items({parent});
    Ref<Widget> root = reconciler.mount(Element(std::move(nav)), dispatcher);
    REQUIRE(root);
    relayout(*root, size);
    auto* view = dynamic_cast<NavigationView*>(root.get());
    REQUIRE(view != nullptr);
    REQUIRE(child->parent() != nullptr);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {size.width, size.height};
    jewel::detail::SceneComposer composer;
    const jewel::Theme& light = view->theme();
    const Color lightText = light.color(ColorRole::OnSurface);
    const jewel::render::SceneSnapshot lightScene = composer.build(*root, options);
    REQUIRE_FALSE(lightScene.glyphs.empty());

    // 折叠后二级项被移出控件树，收不到随后的主题失效。
    parent->isExpanded(false);
    relayout(*root, size);
    CHECK(child->parent() == nullptr);
    composer.build(*root, options);

    root->theme(jewel::Theme::dark());
    const Color darkText = view->theme().color(ColorRole::OnSurface);
    CHECK_FALSE(approxColor(darkText, lightText));

    parent->isExpanded(true);
    relayout(*root, size);
    REQUIRE(child->parent() != nullptr);
    const jewel::render::SceneSnapshot darkScene = composer.build(*root, options);

    bool foundLightText = false;
    bool foundDarkText = false;
    for (const jewel::render::GlyphItem& run : darkScene.glyphs) {
        for (const jewel::render::GlyphQuad& quad : run.glyphs) {
            foundLightText = foundLightText || approxColor(quad.color, lightText);
            foundDarkText = foundDarkText || approxColor(quad.color, darkText);
        }
    }
    CHECK_FALSE(foundLightText);
    CHECK(foundDarkText);
}
