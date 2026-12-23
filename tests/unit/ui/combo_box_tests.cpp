// 下拉选择框（设计 05 §7.1）：选项、选中、展开的菜单与键盘换项。
//
// 用例通过真实的 `InputRouter` 与真实的菜单驱动：展开的菜单就是一份 `Menu`，选中一行、
// 键盘漫游与回调都由它走完整条路，而不是在控件里塞一个"假装"的标志。

#include <catch_amalgamated.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/combo_box.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

#include <limits>
#include <optional>
#include <string>
#include <vector>
#include "support/design_guard.hpp"

using jewel::Column;
using jewel::ComboBox;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Menu;
using jewel::Modifier;
using jewel::Point;
using jewel::Ref;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

struct Page {
    Ref<Widget> root;
    ComboBox* combo = nullptr;
};

Page mountCombo(Dispatcher& dispatcher, Reconciler& reconciler, float width = 240.0f,
                float height = 80.0f) {
    Page page;
    page.root = reconciler.mount(Column().children({Element(ComboBox())}), dispatcher);
    REQUIRE(page.root);
    jewel::detail::measureWidget(*page.root, jewel::Size{width, height});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, width, height});
    REQUIRE(page.root->children().size() == 1);
    page.combo = dynamic_cast<ComboBox*>(page.root->children()[0].get());
    REQUIRE(page.combo != nullptr);
    return page;
}

void reflow(Page& page, float width = 240.0f, float height = 80.0f) {
    jewel::detail::measureWidget(*page.root, jewel::Size{width, height});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, width, height});
}

Point centerOf(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

// 下拉框此刻要展开的菜单（`flyoutForOpening` 是 protected 的，走内部访问入口）。
// 菜单由选择框自己持有，因此这里返回的裸指针在选择框存活期间有效。
Menu* menuOf(ComboBox& combo) {
    const Ref<Widget> content = jewel::detail::WidgetAccess::flyoutForOpening(combo);
    return dynamic_cast<Menu*>(content.get());
}

// 把菜单按自然尺寸量一遍再摆好，键盘与命中测试才拿得到行。
jewel::Size layoutMenu(Menu& menu) {
    const jewel::Size size =
        jewel::detail::measureWidget(menu, jewel::Size{kUnbounded, kUnbounded});
    jewel::detail::arrangeWidget(menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    return size;
}

void press(InputRouter& router, KeyCode code) {
    router.keyDown(code, Modifier::None, false);
}

} // namespace

TEST_CASE("A combo box keeps its selection inside the options", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountCombo(dispatcher, reconciler);
    ComboBox& combo = *page.combo;

    // 没有选项、没有选中：显示占位文本（没给占位文本时什么也没有）。
    CHECK(combo.selectedIndex() == -1);
    CHECK(combo.selectedText().empty());
    combo.placeholder("请选择");
    CHECK(combo.selectedText() == "请选择");

    std::vector<int> reported;
    combo.onSelectionChanged([&reported](int index) { reported.push_back(index); });

    combo.items({"列表", "网格", "紧凑"});
    // 给选项不等于选第一项：没有选中时仍然显示占位文本。
    CHECK(combo.selectedIndex() == -1);
    CHECK(combo.selectedText() == "请选择");

    combo.selectedIndex(1);
    CHECK(combo.selectedText() == "网格");
    combo.selectedIndex(99);
    CHECK(combo.selectedIndex() == 2);
    CHECK(combo.selectedText() == "紧凑");
    // -1 清掉选中，回到占位文本。
    combo.selectedIndex(-1);
    CHECK(combo.selectedIndex() == -1);
    CHECK(combo.selectedText() == "请选择");

    // 选项变少：选中下标夹回最后一项；选项清空：回到没有选中。
    combo.selectedIndex(2);
    combo.items({"只剩一项"});
    CHECK(combo.selectedIndex() == 0);
    CHECK(combo.selectedText() == "只剩一项");
    combo.items({});
    CHECK(combo.selectedIndex() == -1);
    CHECK(combo.selectedText() == "请选择");

    // 以上全是程序化写入：一次回调也没有。
    CHECK(reported.empty());
}

TEST_CASE("The dropdown menu marks the selected row and reports a pick", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountCombo(dispatcher, reconciler);
    ComboBox& combo = *page.combo;
    combo.items({"列表", "网格", "紧凑"});
    combo.selectedIndex(1);

    Menu* menu = menuOf(combo);
    REQUIRE(menu != nullptr);
    REQUIRE(menu->items().size() == 3);
    REQUIRE(menu->items()[0] != nullptr);
    REQUIRE(menu->items()[1] != nullptr);
    REQUIRE(menu->items()[2] != nullptr);
    CHECK(menu->items()[0]->label() == "列表");
    CHECK_FALSE(menu->items()[0]->selected());
    CHECK(menu->items()[1]->selected());
    CHECK_FALSE(menu->items()[2]->selected());
    CHECK(menu->items()[1]->mark() == jewel::MenuMark::None);
    // 打开时落在当前选中项上，而不是第一行。
    CHECK(menu->initialHighlight() == 1);
    // 菜单卡片至少与字段一样宽（两侧阴影留白不算在卡片里）。
    const jewel::Thickness inset = menu->visualInset();
    const jewel::Size size = layoutMenu(*menu);
    CHECK(size.width >= combo.layoutBounds().width + 2.0f * inset.left);

    // 一拿到焦点就停在当前选中项上。
    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    CHECK(menu->highlighted() == 1);

    std::vector<int> reported;
    combo.onSelectionChanged([&reported](int index) { reported.push_back(index); });
    press(router, KeyCode::Down);
    CHECK(menu->highlighted() == 2);
    press(router, KeyCode::Enter);
    CHECK(combo.selectedIndex() == 2);
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == 2);

    // 再要一次菜单：选中着色与"打开时的那一行"都跟着新的选中项挪到第三行。
    menu = menuOf(combo);
    REQUIRE(menu != nullptr);
    REQUIRE(menu->items().size() == 3);
    REQUIRE(menu->items()[1] != nullptr);
    REQUIRE(menu->items()[2] != nullptr);
    CHECK_FALSE(menu->items()[1]->selected());
    CHECK(menu->items()[2]->selected());
    CHECK(menu->initialHighlight() == 2);
    layoutMenu(*menu);
    InputRouter again(*menu);
    REQUIRE(again.focus().focus(*menu));
    CHECK(menu->highlighted() == 2);
    // 选中已经选中的那一行：什么也不发生，也不回调。
    press(again, KeyCode::Enter);
    CHECK(combo.selectedIndex() == 2);
    CHECK(reported.size() == 1);
}

TEST_CASE("Arrow keys change the selection while the dropdown is closed", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountCombo(dispatcher, reconciler);
    ComboBox& combo = *page.combo;
    combo.items({"列表", "网格", "紧凑"});
    InputRouter router(*page.root);
    REQUIRE(router.focus().focus(combo));

    std::vector<int> reported;
    combo.onSelectionChanged([&reported](int index) { reported.push_back(index); });

    // 没有选中时向下从第一项开始，到头夹住不回绕。
    press(router, KeyCode::Down);
    CHECK(combo.selectedIndex() == 0);
    press(router, KeyCode::Down);
    CHECK(combo.selectedIndex() == 1);
    press(router, KeyCode::Down);
    CHECK(combo.selectedIndex() == 2);
    press(router, KeyCode::Down);
    CHECK(combo.selectedIndex() == 2);
    press(router, KeyCode::Up);
    CHECK(combo.selectedIndex() == 1);
    press(router, KeyCode::Home);
    CHECK(combo.selectedIndex() == 0);
    press(router, KeyCode::End);
    CHECK(combo.selectedIndex() == 2);
    CHECK(combo.selectedText() == "紧凑");
    // 0 → 1 → 2 →（到头没变）→ 1 → 0 → 2：六次真的换项。
    REQUIRE(reported.size() == 6);
    CHECK(reported.back() == 2);

    // 选中被清掉之后，向上从最后一项开始。
    combo.selectedIndex(-1);
    press(router, KeyCode::Up);
    CHECK(combo.selectedIndex() == 2);

    // 禁用之后按键不再改选中。
    const std::size_t before = reported.size();
    combo.enabled(false);
    press(router, KeyCode::Home);
    CHECK(combo.selectedIndex() == 2);
    CHECK(reported.size() == before);
}

TEST_CASE("A pick redraws the field text even when the field keeps its size", "[combobox]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    // 高度被上限钉在 40：选中与没选中量出来的自然高度不同（24 行高的文字 + 上下内边距），
    // 但窗口排出来的尺寸一样，只有画的字变了。
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(ComboBox())
                               .withProperty(ComboBox::ItemsProperty,
                                             std::vector<std::string>{"列表", "网格"})
                               .withProperty(jewel::Widget::MaxWidthProperty, 240.0f)
                               .withProperty(jewel::Widget::MaxHeightProperty, 40.0f)
                               .withProperty(jewel::Widget::HorizontalAlignmentProperty,
                                             jewel::HorizontalAlignment::Left)}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    auto* combo = dynamic_cast<ComboBox*>(root->children()[0].get());
    REQUIRE(combo != nullptr);
    const auto reflow = [&root] {
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    };

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    const auto glyphCount = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t total = 0;
        for (const jewel::render::GlyphItem& run : scene.glyphs) {
            total += run.glyphs.size();
        }
        return total;
    };

    const jewel::Rect before = combo->layoutBounds();
    REQUIRE(before.height == 40.0f);
    REQUIRE(glyphCount(composer.build(*root, options)) == 0);

    // 键盘换项：字段尺寸纹丝不动，只有显示的字换了——录制的显示列表必须跟着重录，
    // 否则画面会一直停在占位文本上（真机上就是这样丢掉键盘选中的重绘的）。
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*combo));
    press(router, KeyCode::Down);
    CHECK(combo->selectedIndex() == 0);
    reflow();
    CHECK(combo->layoutBounds().width == before.width);
    CHECK(combo->layoutBounds().height == before.height);
    CHECK(glyphCount(composer.build(*root, options)) == 2);

    // 程序化写入也走同一个重绘通道。
    combo->selectedIndex(1);
    reflow();
    CHECK(glyphCount(composer.build(*root, options)) == 2);

    // 清掉选中回到占位文本（这里没设占位文本，因此一个字也没有）。
    combo->selectedIndex(-1);
    reflow();
    CHECK(glyphCount(composer.build(*root, options)) == 0);
}

TEST_CASE("Press, cancel and focus move the combo box state groups", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountCombo(dispatcher, reconciler);
    ComboBox& combo = *page.combo;
    combo.items({"列表", "网格"});
    InputRouter router(*page.root);

    REQUIRE(combo.commonState() == ComboBox::CommonState::Normal);
    REQUIRE(combo.focusState() == ComboBox::FocusState::Unfocused);

    const Point pressPoint{centerOf(combo)};
    router.pointerMove(pressPoint);
    CHECK(combo.commonState() == ComboBox::CommonState::PointerOver);
    router.pointerDown(pressPoint);
    // 输入型控件：按下就拿焦点（选完一项之后键盘还在它身上）。
    CHECK(combo.isFocused());
    CHECK(combo.focusState() == ComboBox::FocusState::Focused);
    CHECK(combo.commonState() == ComboBox::CommonState::Pressed);

    // 按下被取消了（松手在窗口外、Esc）：按下态收回去、悬停清掉，焦点留在它身上。
    router.pointerCancel(pressPoint);
    CHECK(combo.commonState() == ComboBox::CommonState::Normal);
    CHECK(combo.focusState() == ComboBox::FocusState::Focused);

    // 正常松手回到悬停态（没有窗口可开时激活只是空操作）。
    router.pointerDown(pressPoint);
    CHECK(combo.commonState() == ComboBox::CommonState::Pressed);
    router.pointerUp(pressPoint);
    CHECK(combo.commonState() == ComboBox::CommonState::PointerOver);

    // 禁用后连按下都不理，状态组也不动。
    combo.enabled(false);
    router.pointerDown(pressPoint);
    CHECK(combo.commonState() == ComboBox::CommonState::PointerOver);
}

TEST_CASE("A combo box with nothing to choose opens nothing", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountCombo(dispatcher, reconciler);
    ComboBox& combo = *page.combo;

    // 没有选项：没有可展开的东西。
    CHECK(jewel::detail::WidgetAccess::flyoutForOpening(combo) == nullptr);

    combo.items({"列表"});
    CHECK(jewel::detail::WidgetAccess::flyoutForOpening(combo) != nullptr);

    combo.enabled(false);
    CHECK(jewel::detail::WidgetAccess::flyoutForOpening(combo) == nullptr);
}

TEST_CASE("A dropdown command outliving its combo box is a no-op", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(Column().children({Element(ComboBox())}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    auto* combo = dynamic_cast<ComboBox*>(root->children()[0].get());
    REQUIRE(combo != nullptr);
    combo->items({"列表", "网格"});
    const Ref<Widget> menuRef = jewel::detail::WidgetAccess::flyoutForOpening(*combo);
    REQUIRE(menuRef != nullptr);

    // 把选择框连同整页一起卸掉：菜单还活着（浮层手里有它），行命令指向的控件已经没了。
    jewel::detail::WidgetAccess::setChildren(*root, {});
    auto* menu = dynamic_cast<Menu*>(menuRef.get());
    REQUIRE(menu != nullptr);
    layoutMenu(*menu);

    // 点一行：命令的弱引用已经过期，什么都不做，也不崩。
    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    press(router, KeyCode::Enter);
}

TEST_CASE("A declared command runs when the user picks a row", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int fired = 0;
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(ComboBox())
                               .withProperty(ComboBox::ItemsProperty,
                                             std::vector<std::string>{"列表", "网格"})
                               .withProperty(ComboBox::PlaceholderProperty, std::string("请选择"))
                               .withCommand(jewel::Command([&fired] { ++fired; }))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    auto* combo = dynamic_cast<ComboBox*>(root->children()[0].get());
    REQUIRE(combo != nullptr);
    CHECK(combo->items().size() == 2);
    CHECK(combo->placeholder() == "请选择");
    CHECK(combo->selectedIndex() == -1);

    // 程序化写入不跑命令。
    combo->selectedIndex(1);
    CHECK(fired == 0);

    // 用户在菜单里换一项：命令跑一次，选中跟着换。
    Menu* menu = menuOf(*combo);
    REQUIRE(menu != nullptr);
    layoutMenu(*menu);
    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    press(router, KeyCode::Enter); // 一打开就停在选中的第二行
    CHECK(combo->selectedIndex() == 1);
    CHECK(fired == 0);
    press(router, KeyCode::Up);
    press(router, KeyCode::Enter);
    CHECK(combo->selectedIndex() == 0);
    CHECK(fired == 1);
}

TEST_CASE("A user pick updates a bound source before the declared command runs", "[combobox]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Property<int> bound{-1};
    int commandSaw = -2;
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(ComboBox())
                               .withProperty(ComboBox::ItemsProperty,
                                             std::vector<std::string>{"列表", "网格", "紧凑"})
                               .withBinding(ComboBox::SelectedIndexProperty, jewel::bindTwoWay(bound))
                               .withCommand(jewel::Command([&bound, &commandSaw] {
                                   commandSaw = bound.get();
                               }))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    auto* combo = dynamic_cast<ComboBox*>(root->children()[0].get());
    REQUIRE(combo != nullptr);

    // 用户在键盘上换一项：双向绑定先写回源，命令读到的已经是新下标。
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*combo));
    press(router, KeyCode::Down);
    CHECK(combo->selectedIndex() == 0);
    CHECK(bound.get() == 0);
    CHECK(commandSaw == 0);

    // 菜单里换一行也走同一条路（写回不依赖输入方式）。
    Menu* menu = menuOf(*combo);
    REQUIRE(menu != nullptr);
    layoutMenu(*menu);
    InputRouter menuRouter(*menu);
    REQUIRE(menuRouter.focus().focus(*menu));
    press(menuRouter, KeyCode::Down);
    press(menuRouter, KeyCode::Enter);
    CHECK(combo->selectedIndex() == 1);
    CHECK(bound.get() == 1);
    CHECK(commandSaw == 1);
}

TEST_CASE("The combo field draws its text and flips the arrow when open", "[combobox]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapeItem;
    using jewel::render::ShapePaint;

    Dispatcher dispatcher;
    Reconciler reconciler;
    Page page = mountCombo(dispatcher, reconciler);
    page.combo->items({"列表", "网格"});
    page.combo->selectedIndex(0);
    reflow(page);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;

    const jewel::render::SceneSnapshot closed = composer.build(*page.root, options);
    REQUIRE_FALSE(closed.glyphs.empty());

    // 尾部箭头是唯一那个约 10×5 的实心三角。
    const auto arrow = [](const jewel::render::SceneSnapshot& scene) -> const ShapeItem* {
        for (const ShapeItem& item : scene.items) {
            const std::optional<jewel::Rect> bounds = item.shape.bounds();
            if (item.paint == ShapePaint::Fill && bounds.has_value() &&
                bounds->width >= 9.5f && bounds->width <= 10.5f && bounds->height >= 4.5f &&
                bounds->height <= 5.5f) {
                return &item;
            }
        }
        return nullptr;
    };
    const ShapeItem* closedArrow = arrow(closed);
    REQUIRE(closedArrow != nullptr);
    const jewel::Rect closedBox = closedArrow->shape.bounds();
    // 朝下：宽的那一头在上、尖端在下——靠上的一角在三角里，靠下的一角不在。
    const Point topCorner{closedBox.x + 1.2f, closedBox.y + 1.0f};
    const Point bottomCorner{closedBox.x + 1.2f, closedBox.bottom() - 1.0f};
    CHECK(closedArrow->shape.contains(topCorner));
    CHECK_FALSE(closedArrow->shape.contains(bottomCorner));

    // 展开态由窗口通知：箭头翻半圈，宽的那一头转到下面。
    jewel::detail::WidgetAccess::flyoutChanged(*page.combo, true);
    CHECK(page.combo->isOpen());
    reflow(page);
    const jewel::render::SceneSnapshot opened = composer.build(*page.root, options);
    const ShapeItem* openArrow = arrow(opened);
    REQUIRE(openArrow != nullptr);
    const jewel::Rect openBox = openArrow->shape.bounds();
    CHECK_FALSE(openArrow->shape.contains(Point{openBox.x + 1.2f, openBox.y + 1.0f}));
    CHECK(openArrow->shape.contains(Point{openBox.x + 1.2f, openBox.bottom() - 1.0f}));

    jewel::detail::WidgetAccess::flyoutChanged(*page.combo, false);
    CHECK_FALSE(page.combo->isOpen());
}
