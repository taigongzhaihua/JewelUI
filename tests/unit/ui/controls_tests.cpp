// Control layout smoke checks (design 05 §7, milestone S4.3/S4.7): the declarative
// tree an application builds has to measure, arrange and bind without any imperative
// wiring.

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/check_box.hpp>
#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/segmented_button.hpp>
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/divider.hpp>
#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/virtual_rows_panel.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/scroll_bar.hpp>
#include <jewel/ui/controls/scroll_content_presenter.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/image.hpp>
#include <jewel/ui/controls/progress_ring.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/snackbar.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/split_view.hpp>
#include <jewel/ui/controls/title_bar.hpp>
#include <jewel/ui/controls/tooltip.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/navigation_view.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/controls/tree_view.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <chrono>
#include <limits>
#include <memory>
#include <vector>

#include "graphics/shape_desc.hpp"
#include <jewel/graphics/box_shape.hpp>
#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"
#include "support/design_guard.hpp"

using jewel::Border;
using jewel::Button;
using jewel::Card;
using jewel::Chip;
using jewel::Column;
using jewel::CheckBox;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Fab;
using jewel::IconButton;
using jewel::InputRouter;
using jewel::ProgressBar;
using jewel::ProgressRing;
using jewel::RadioButton;
using jewel::SegmentedButton;
using jewel::Ref;
using jewel::Row;
using jewel::Slider;
using jewel::TextBlock;
using jewel::TextBox;
using jewel::Thickness;
using jewel::ToggleButton;
using jewel::ToggleSwitch;
using jewel::Menu;
using jewel::MenuItem;
using jewel::MenuItemKind;
using jewel::Tooltip;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

// 让控件在窗口之外也能找到动画时钟：根容器直接给出调度器（与文本框用例同一个替身）。
jewel::anim::AnimationScheduler* gScheduler = nullptr;

class ClockedColumn final : public Column {
public:
    explicit ClockedColumn(Dispatcher& dispatcher) : Column(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClockedColumn>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    jewel::anim::AnimationScheduler* animationScheduler() override { return gScheduler; }
};

Element text(std::string value) {
    return Element(TextBlock(std::move(value)));
}

/// Stand-in for an application page: a component that only knows how to describe itself.
class PageComponent final : public jewel::Component {
public:
    explicit PageComponent(Dispatcher& dispatcher) : Component(dispatcher) {}

    jewel::TypeId typeId() const noexcept override { return typeIdOf<PageComponent>(); }

protected:
    Element build() override {
        return Column().spacing(8.0f).children({Element(Button("Go")), text("body")});
    }
};

Element gallery() {
    return Column()
        .spacing(16.0f)
        .padding(Thickness::all(24.0f))
        .children({
            text("JewelUI controls"),
            Row().spacing(12.0f).children({Element(Button("Save")), Element(Button("Disabled"))}),
            TextBox() | jewel::properties::Placeholder << "type here",
            Element(ToggleSwitch()),
            Border()
                .cornerRadius(CornerRadii{4.0f, 12.0f, 24.0f, 12.0f})
                .children({text("rounded")}),
        });
}

// 图标按钮的测试图标：24×24 的加号，`currentColor` 让控件按样式名着色。对称路径
// 还让"图标墨迹居中"可以直接用包围盒中心来量。
jewel::SvgDocument iconDocument() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    REQUIRE(parsed.hasValue());
    return parsed.value();
}

Ref<MenuItem> menuItem(Dispatcher& dispatcher, std::string label) {
    Ref<MenuItem> item(new MenuItem(dispatcher));
    item->label(std::move(label));
    return item;
}

Ref<MenuItem> menuHeading(Dispatcher& dispatcher, std::string label) {
    Ref<MenuItem> item = menuItem(dispatcher, std::move(label));
    item->kind(MenuItemKind::Heading);
    return item;
}

Ref<MenuItem> menuSeparator(Dispatcher& dispatcher) {
    Ref<MenuItem> item(new MenuItem(dispatcher));
    item->kind(MenuItemKind::Separator);
    return item;
}

Ref<MenuItem> menuGap(Dispatcher& dispatcher) {
    Ref<MenuItem> item(new MenuItem(dispatcher));
    item->kind(MenuItemKind::Gap);
    return item;
}

// 只回答"令牌原样返回"的菜单视觉宿主：把动画交到测试调度器上，直接核对容器圆角过渡。
class MenuVisualHost final : public jewel::style::VisualHost {
public:
    explicit MenuVisualHost(jewel::anim::AnimationScheduler* scheduler = nullptr)
        : scheduler_(scheduler) {}

    jewel::anim::AnimationHandle animateVisual(jewel::anim::Animation animation) override {
        if (scheduler_ == nullptr) {
            animation.sampleFinal(animation.duration());
            return {};
        }
        handles_.push_back(scheduler_->start(std::move(animation)));
        return handles_.back();
    }
    jewel::anim::AnimatedValue<float> createAnimatedValue(float initial) override {
        return jewel::anim::AnimatedValue<float>(initial);
    }
    jewel::Brush resolveVisualBackground(const jewel::Brush& token) const override { return token; }
    jewel::Brush resolveVisualForeground(const jewel::Brush& token) const override { return token; }
    jewel::BorderStyle resolveVisualBorder(const jewel::BorderStyle& token) const override {
        return token;
    }
    jewel::ShadowStyle resolveVisualShadow(const jewel::ShadowStyle& token) const override {
        return token;
    }
    jewel::CornerRadii resolveVisualCorners(const jewel::CornerRadii& token) const override {
        return token;
    }
    jewel::CornerSmoothing resolveVisualSmoothing(const jewel::CornerSmoothing& token) const override {
        return token;
    }
    jewel::Font resolveVisualFont(const jewel::Font& token) const override { return token; }

private:
    jewel::anim::AnimationScheduler* scheduler_ = nullptr;
    std::vector<jewel::anim::AnimationHandle> handles_;
};

Element iconButtonElement(std::string variant, bool checked, bool enabled = true) {
    jewel::IconButton button;
    button.variant(std::move(variant));
    button.checked(checked);
    button.enabled(enabled);
    button.content(Element(jewel::VectorImage(iconDocument())));
    return Element(std::move(button));
}

} // namespace

TEST_CASE("A declarative control tree measures and arranges every child", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(gallery(), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{640.0f, 480.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 640.0f, 480.0f});

    const auto children = root->children();
    REQUIRE(children.size() == 5);
    for (std::size_t index = 0; index < children.size(); ++index) {
        INFO("child " << index);
        CHECK(children[index]->layoutBounds().width > 0.0f);
        CHECK(children[index]->layoutBounds().height > 0.0f);
    }
    // Children follow one another down the column, none overlapping.
    for (std::size_t index = 1; index < children.size(); ++index) {
        INFO("child " << index);
        CHECK(children[index]->layoutBounds().y >=
              children[index - 1]->layoutBounds().y +
                  children[index - 1]->layoutBounds().height);
    }
}

TEST_CASE("Two-way bindings feed a declarative text box and label", "[controls]") {
    jewel::Property<std::string> typed{std::string("hello")};
    const Element tree = Column().children(
        {TextBox() | jewel::properties::Text << jewel::bindTwoWay(typed),
         TextBlock() | jewel::properties::Text << jewel::bind(typed)});

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(tree, dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 2);
    auto* box = dynamic_cast<TextBox*>(root->children()[0].get());
    auto* label = dynamic_cast<TextBlock*>(root->children()[1].get());
    REQUIRE(box != nullptr);
    REQUIRE(label != nullptr);

    CHECK(box->text() == "hello");
    CHECK(label->text() == "hello");

    // Source -> controls.
    typed.set("world");
    CHECK(box->text() == "world");
    CHECK(label->text() == "world");
}

TEST_CASE("Equal property versions do not hide changed button handlers", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int result = 0;
    Button source(dispatcher);
    source.text("Go");
    source.onClick([&](const auto&) { result = 1; });
    const Element first = source;
    REQUIRE(first.version() != 0);
    auto root = reconciler.mount(first, dispatcher);
    REQUIRE(root);
    auto& button = dynamic_cast<Button&>(*root);
    button.performClick();
    CHECK(result == 1);
    const auto check = [&](const Element& next, int expected) {
        REQUIRE(next.version() == first.version());
        jewel::detail::WidgetAccess::takeFrameRequest(button);
        reconciler.reconcile(next, button);
        CHECK_FALSE(jewel::detail::WidgetAccess::takeFrameRequest(button));
        result = 0;
        button.performClick();
        CHECK(result == expected);
    };
    source.onClick([&](const auto&) { result = 2; });
    check(Element(source), 2);
    Button other(dispatcher);
    other.text("Go");
    other.onClick([&](const auto&) { result = 3; });
    const Element plain = other;
    check(plain, 3);
    check(plain | jewel::properties::OnCommand << [&] { result = 4; }, 4);
    check(plain | jewel::properties::OnCommand << [&] { result = 5; }, 5);
    check(plain, 3);
    check(plain | jewel::properties::OnCommand << [&] { result = 6; }, 6);
    check(plain | jewel::properties::OnCommand << jewel::Command{}, 3);
    other.onClick({});
    check(Element(other), 0);
}

TEST_CASE("Removing a menu item command restores its snapshot action", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int result = 0;
    MenuItem item(dispatcher);
    item.command([&] { result = 1; });
    const Element plain = item;
    auto root = reconciler.mount(plain | jewel::properties::OnCommand << [&] { result = 2; }, dispatcher);
    REQUIRE(root);
    auto& mounted = dynamic_cast<MenuItem&>(*root);
    mounted.command()();
    CHECK(result == 2);
    reconciler.reconcile(plain, mounted);
    mounted.command()();
    CHECK(result == 1);
    item.command({});
    reconciler.reconcile(Element(item), mounted);
    CHECK_FALSE(mounted.command());
}

TEST_CASE("A declared command runs when the control is activated", "[controls]") {
    int clicks = 0;
    Element button = Button("Go") | jewel::properties::OnCommand << [&clicks] { ++clicks; };
    Element toggle = ToggleSwitch() | jewel::properties::OnCommand << [&clicks] { ++clicks; };
    Element check = CheckBox("选中") | jewel::properties::OnCommand << [&clicks] { ++clicks; };
    Element radio = RadioButton("单选") | jewel::properties::OnCommand << [&clicks] { ++clicks; };

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted =
        reconciler.mount(Column().children({button, toggle, check, radio}), dispatcher);
    REQUIRE(mounted);
    REQUIRE(mounted->children().size() == 4);
    auto* primary = dynamic_cast<Button*>(mounted->children()[0].get());
    auto* switchControl = dynamic_cast<ToggleSwitch*>(mounted->children()[1].get());
    auto* checkBox = dynamic_cast<CheckBox*>(mounted->children()[2].get());
    auto* radioButton = dynamic_cast<RadioButton*>(mounted->children()[3].get());
    REQUIRE(primary != nullptr);
    REQUIRE(switchControl != nullptr);
    REQUIRE(checkBox != nullptr);
    REQUIRE(radioButton != nullptr);

    primary->performClick();
    CHECK(clicks == 1);
    switchControl->toggle();
    CHECK(clicks == 2);
    checkBox->toggle();
    CHECK(clicks == 3);
    radioButton->select();
    CHECK(clicks == 4);
}

TEST_CASE("Every public control can be mounted from an element", "[controls]") {
    // 声明式挂载现在靠控件**自己**声明工厂（`JEWEL_INSTANCE_FACTORY`）：元素带着"怎么再
    // 建一个"，所以不需要一张登记所有控件的表——那样每个控件都会变成链接期可达，链接器
    // 就裁不掉没用到的那些。漏声明工厂的控件挂载时会被协调器判成"没有工厂"，用例在此守
    // 住：新增公开控件时把类型加进这张表。
    struct PublicControl {
        std::string_view name;
        Element element;
    };
    const PublicControl controls[] = {
        {"Badge", Element(jewel::Badge())},
        {"Column", Element(Column())},
        {"Row", Element(jewel::Row())},
        {"Stack", Element(jewel::Stack())},
        {"Grid", Element(jewel::Grid())},
        {"Dock", Element(jewel::Dock())},
        {"Wrap", Element(jewel::Wrap())},
        {"Canvas", Element(jewel::Canvas())},
        {"Border", Element(Border())},
        {"Card", Element(jewel::Card())},
        {"Expander", Element(jewel::Expander())},
        {"Chip", Element(jewel::Chip())},
        {"Divider", Element(jewel::Divider())},
        {"ListItem", Element(jewel::ListItem())},
        {"List", Element(jewel::List())},
        {"Repeat", Element(jewel::Repeat())},
        {"Fab", Element(jewel::Fab())},
        {"TitleBar", Element(jewel::TitleBar())},
        {"SplitView", Element(jewel::SplitView())},
        {"IconButton", Element(jewel::IconButton())},
        {"Image", Element(jewel::Image())},
        {"VectorImage", Element(jewel::VectorImage())},
        {"TextBlock", Element(jewel::TextBlock())},
        {"TextBox", Element(jewel::TextBox())},
        {"SearchBox", Element(jewel::SearchBox())},
        {"NavigationView", Element(jewel::NavigationView())},
        {"Button", Element(Button())},
        {"ToggleButton", Element(ToggleButton())},
        {"ToggleSwitch", Element(ToggleSwitch())},
        {"CheckBox", Element(CheckBox())},
        {"RadioButton", Element(jewel::RadioButton())},
        {"SegmentedButton", Element(jewel::SegmentedButton())},
        {"ProgressBar", Element(jewel::ProgressBar())},
        {"Slider", Element(jewel::Slider())},
        {"ProgressRing", Element(jewel::ProgressRing())},
        {"ScrollViewer", Element(jewel::ScrollViewer())},
        {"ScrollContentPresenter", Element(jewel::ScrollContentPresenter())},
        {"ScrollBar", Element(jewel::ScrollBar())},
        {"Snackbar", Element(jewel::Snackbar())},
        {"TreeView", Element(jewel::TreeView())},
        {"TreeViewItem", Element(jewel::TreeViewItem())},
        {"MenuItem", Element(MenuItem())},
    };

    Dispatcher dispatcher;
    // 空注册表：内建控件必须靠元素自带的工厂挂上去。
    jewel::detail::WidgetFactoryRegistry registry;
    Reconciler reconciler(registry);
    for (const PublicControl& control : controls) {
        INFO("control: " << control.name);
        Ref<Widget> mounted = reconciler.mount(control.element, dispatcher);
        REQUIRE(mounted);
        // 挂出来的必须是元素声明的类型：工厂与类型对不上（例如子类继承了基类的工厂）
        // 会在快照时丢弃工厂并退回注册表，这里就会红。
        CHECK(mounted->typeId() == control.element.type());
    }
}

TEST_CASE("A check box toggles by pointer, keyboard and API", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted =
        reconciler.mount(Column().children({Element(CheckBox("接收通知"))}), dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* box = dynamic_cast<CheckBox*>(mounted->children()[0].get());
    REQUIRE(box != nullptr);

    // 标签也参与尺寸：整行比方框宽得多，且高度按 48 DIP 的触摸目标撑开。
    CHECK(box->layoutBounds().width > 48.0f);
    CHECK(box->layoutBounds().height >= 48.0f);

    std::vector<CheckBox::CheckState> reported;
    box->onToggled([&reported](CheckBox::CheckState state) { reported.push_back(state); });

    // 点一下整行任意位置（这里取标签那一侧）就切换，回调报的是新状态。
    InputRouter router(*mounted);
    const jewel::Point labelPoint{box->layoutBounds().x + box->layoutBounds().width * 0.75f,
                                  box->layoutBounds().y + box->layoutBounds().height * 0.5f};
    router.pointerDown(labelPoint);
    router.pointerUp(labelPoint);
    CHECK(box->checkState() == CheckBox::CheckState::Checked);
    // 点一下不给焦点（`focusOnPress` 只留给输入型控件），所以也不会点亮焦点环。
    CHECK_FALSE(box->isFocused());
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == CheckBox::CheckState::Checked);

    // 空格与回车同样切换（WPF 的惯例），两态时来回走 未选 ↔ 已选。
    router.pointerMove(labelPoint);
    const auto sendKey = [box](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = box;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(*box, args);
    };
    sendKey(jewel::KeyCode::Space);
    CHECK(box->checkState() == CheckBox::CheckState::Unchecked);
    sendKey(jewel::KeyCode::Enter);
    CHECK(box->checkState() == CheckBox::CheckState::Checked);

    // 三态：点击循环 已选 → 不确定 → 未选，与 WPF 一致；不确定态只是"底下值不一致"，
    // 用户点一下必须落成确定值，所以它之后回到未选。
    box->isThreeState(true);
    box->toggle();
    CHECK(box->checkState() == CheckBox::CheckState::Indeterminate);
    CHECK_FALSE(box->isChecked());
    box->toggle();
    CHECK(box->checkState() == CheckBox::CheckState::Unchecked);

    // 程序化写入不回调，也不受三态影响。
    const std::size_t before = reported.size();
    box->checkState(CheckBox::CheckState::Indeterminate);
    CHECK(reported.size() == before);

    // 禁用后连指针带键盘都不再响应。
    box->enabled(false);
    box->checkState(CheckBox::CheckState::Unchecked);
    router.pointerDown(labelPoint);
    router.pointerUp(labelPoint);
    CHECK(box->checkState() == CheckBox::CheckState::Unchecked);
    CHECK(reported.size() == before);
}

TEST_CASE("A toggle button toggles by pointer, keyboard and API", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted =
        reconciler.mount(Column().children({Element(ToggleButton("收藏"))}), dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    // 挂出来的必须还是切换按钮：派生类继承了基类的工厂，快照会把它丢掉，这里守着
    // "自己声明工厂"这一行不能少。
    auto* toggle = dynamic_cast<ToggleButton*>(mounted->children()[0].get());
    REQUIRE(toggle != nullptr);

    // 度量沿用按钮：标签参与宽度，40 DIP 是最小高度。
    CHECK(toggle->layoutBounds().width > 64.0f);
    CHECK(toggle->layoutBounds().height >= 40.0f);
    CHECK_FALSE(toggle->checked());

    // 回调只在用户操作之后来，参数是新状态。
    std::vector<bool> reported;
    toggle->onToggled([&reported](bool state) { reported.push_back(state); });

    InputRouter router(*mounted);
    const jewel::Point center{toggle->layoutBounds().x + toggle->layoutBounds().width * 0.5f,
                              toggle->layoutBounds().y + toggle->layoutBounds().height * 0.5f};
    const auto click = [&router](jewel::Point point) {
        router.pointerDown(point);
        router.pointerUp(point);
    };
    const auto sendKey = [toggle](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = toggle;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(*toggle, args);
    };

    // 点一下切换一次；与按钮一致，点一下不给焦点（`focusOnPress` 只留给输入型控件）。
    click(center);
    CHECK(toggle->checked());
    CHECK(toggle->stateGroup() == ToggleButton::CheckState::Checked);
    CHECK_FALSE(toggle->isFocused());
    REQUIRE(reported.size() == 1);
    CHECK(reported.back());

    // 再点一下回未选中，回调同样只来一次。
    click(center);
    CHECK_FALSE(toggle->checked());
    CHECK(toggle->stateGroup() == ToggleButton::CheckState::Unchecked);
    REQUIRE(reported.size() == 2);
    CHECK_FALSE(reported.back());

    // 空格与回车都能切换（WPF 的惯例），键盘切换时焦点留在原处，可以连着按。
    REQUIRE(router.focus().focus(*toggle));
    sendKey(jewel::KeyCode::Space);
    CHECK(toggle->checked());
    CHECK(toggle->isFocused());
    sendKey(jewel::KeyCode::Enter);
    CHECK_FALSE(toggle->checked());
    CHECK(toggle->isFocused());
    CHECK(reported.size() == 4);

    // 程序化写入与属性键都不回调：它们走的是"同步模型"这条路，不是用户操作。
    const std::size_t before = reported.size();
    toggle->checked(true);
    CHECK(toggle->checked());
    CHECK(reported.size() == before);
    CHECK(toggle->getProperty(ToggleButton::IsCheckedProperty));
    toggle->setProperty(ToggleButton::IsCheckedProperty, false);
    CHECK_FALSE(toggle->checked());
    CHECK_FALSE(toggle->getProperty(ToggleButton::IsCheckedProperty));
    CHECK(reported.size() == before);

    // 声明式那条路同样只写状态：属性先到，命令最后到，点击处理器因此不会被清掉。
    int commands = 0;
    Ref<Widget> declared = reconciler.mount(
        Column().children({ToggleButton("已选")
                               | jewel::properties::IsChecked << true
                               | jewel::properties::OnCommand << [&commands] { ++commands; }}),
        dispatcher);
    REQUIRE(declared);
    jewel::detail::measureWidget(*declared, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*declared, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(declared->children().size() == 1);
    auto* preselected = dynamic_cast<ToggleButton*>(declared->children()[0].get());
    REQUIRE(preselected != nullptr);
    CHECK(preselected->checked());

    // 命令与切换一起生效：点一下既改状态，也跑声明的命令，二者缺一都是接错了线。
    InputRouter declaredRouter(*declared);
    const jewel::Point declaredCenter{
        preselected->layoutBounds().x + preselected->layoutBounds().width * 0.5f,
        preselected->layoutBounds().y + preselected->layoutBounds().height * 0.5f};
    declaredRouter.pointerDown(declaredCenter);
    declaredRouter.pointerUp(declaredCenter);
    CHECK_FALSE(preselected->checked());
    CHECK(commands == 1);

    // 禁用后连指针带键盘都不再响应，也不该被 Tab 当成焦点停靠点。
    toggle->enabled(false);
    toggle->checked(false);
    router.pointerMove(center);
    click(center);
    CHECK_FALSE(toggle->checked());
    sendKey(jewel::KeyCode::Space);
    sendKey(jewel::KeyCode::Enter);
    CHECK_FALSE(toggle->checked());
    CHECK(reported.size() == before);
    CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*toggle));
}

TEST_CASE("A chip toggles only when it is a filter", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    int assistCommands = 0;
    int filterCommands = 0;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({
            jewel::Chip("辅助") | jewel::properties::OnCommand << [&assistCommands] { ++assistCommands; },
            jewel::Chip("筛选")
                | jewel::properties::Variant << "filter"
                | jewel::properties::OnCommand << [&filterCommands] { ++filterCommands; },
        }),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 2);
    // 挂出来的必须还是芯片：派生类继承了按钮的工厂，快照会把它丢掉，这里守着
    // "自己声明工厂"这一行不能少。
    auto* assist = dynamic_cast<jewel::Chip*>(mounted->children()[0].get());
    auto* filter = dynamic_cast<jewel::Chip*>(mounted->children()[1].get());
    REQUIRE(assist != nullptr);
    REQUIRE(filter != nullptr);

    // MD3 芯片几何：32 DIP 高、水平内边距 16 DIP。单元测试里标签的宽度来自字体服务，
    // 因此只比较"选中让出的 24 DIP（16 的对勾 + 8 的间距）"，不写死文字宽度。
    CHECK(assist->desiredSize().height == Catch::Approx(32.0f));
    CHECK(filter->desiredSize().height == Catch::Approx(32.0f));
    const float unselectedWidth = filter->desiredSize().width;
    CHECK(unselectedWidth > 32.0f);
    CHECK_FALSE(assist->toggleable());
    CHECK(filter->toggleable());

    const auto centerOf = [](const Widget& widget) {
        const jewel::Rect bounds = widget.layoutBounds();
        return jewel::Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    };
    InputRouter router(*mounted);
    const auto click = [&router](jewel::Point point) {
        router.pointerDown(point);
        router.pointerUp(point);
    };

    // assist 芯片只是一个按钮：点一下跑命令，不保存任何状态。
    click(centerOf(*assist));
    CHECK(assistCommands == 1);
    CHECK_FALSE(assist->checked());
    CHECK(assist->stateGroup() == jewel::Chip::CheckState::Unchecked);

    // filter 芯片点一下切换；命令挂在切换上，因此只来一次。
    click(centerOf(*filter));
    CHECK(filter->checked());
    CHECK(filter->stateGroup() == jewel::Chip::CheckState::Checked);
    CHECK(filterCommands == 1);
    // 选中多画的对勾占掉 24 DIP：重新测量后宽度跟着变。
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    CHECK(filter->desiredSize().width == Catch::Approx(unselectedWidth + 24.0f));

    // 与按钮一致，点一下不给焦点（`focusOnPress` 只留给输入型控件）。
    CHECK_FALSE(filter->isFocused());

    // 回调只在用户操作之后来，参数是新状态。装回调会换掉上面那条命令——两者都住在
    // 同一个 `std::function` 里，这正是命令与回调不能并存的原因。
    std::vector<bool> reported;
    filter->onToggled([&reported](bool state) { reported.push_back(state); });
    click(centerOf(*filter));
    CHECK_FALSE(filter->checked());
    REQUIRE(reported.size() == 1);
    CHECK_FALSE(reported.back());
    CHECK(filterCommands == 1);

    // 空格与回车都能切换（WPF 的惯例），键盘切换时焦点留在原处。
    const auto sendKey = [filter](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = filter;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(*filter, args);
    };
    REQUIRE(router.focus().focus(*filter));
    sendKey(jewel::KeyCode::Space);
    CHECK(filter->checked());
    CHECK(filter->isFocused());
    sendKey(jewel::KeyCode::Enter);
    CHECK_FALSE(filter->checked());
    CHECK(filter->isFocused());
    CHECK(reported.size() == 3);

    // 程序化写入与属性键都不回调：它们走的是"同步模型"这条路，不是用户操作。
    const std::size_t before = reported.size();
    filter->checked(false);
    CHECK_FALSE(filter->checked());
    CHECK(reported.size() == before);
    filter->setProperty(jewel::Chip::IsCheckedProperty, true);
    CHECK(filter->checked());
    CHECK(filter->getProperty(jewel::Chip::IsCheckedProperty));
    CHECK(reported.size() == before);

    // 禁用后连指针带键盘都不再响应。
    filter->enabled(false);
    filter->checked(false);
    click(centerOf(*filter));
    sendKey(jewel::KeyCode::Space);
    CHECK_FALSE(filter->checked());
    CHECK(reported.size() == before);
}

TEST_CASE("A chip paints the assist and filter palettes and only marks selection", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 一个状态一棵树：场景里的条目就全是这只芯片的。
    const auto build = [&](std::string variant, bool checked, bool enabled) {
        Ref<Widget> root = reconciler.mount(
            Column().children({jewel::Chip("筛选")
                                   | jewel::properties::Variant << std::move(variant)
                                   | jewel::properties::IsChecked << checked
                                   | jewel::properties::Enabled << enabled}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto fills = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::render::ShapeItem> items;
        for (const jewel::render::ShapeItem& item : scene.items) {
            // 与边框合并后的纯色底填充改由 Border 条目携带，仍按填充条目检查。
            if (item.paint == ShapePaint::Fill ||
                (item.paint == ShapePaint::Border && item.brush.asSolid() != nullptr)) {
                items.push_back(item);
            }
        }
        return items;
    };
    const auto has = [](const jewel::render::SceneSnapshot& scene, ShapePaint paint) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == paint) {
                return true;
            }
        }
        return false;
    };
    const auto sameColor = [](const jewel::Brush& brush, const jewel::Color& expected) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() && std::abs(flat->r - expected.r) < 0.001f &&
               std::abs(flat->g - expected.g) < 0.001f &&
               std::abs(flat->b - expected.b) < 0.001f;
    };

    // 未选中的 filter 与 assist 是同一套令牌：`surface` 容器 + 1 DIP `outline-variant`
    // 轮廓，没有对勾。`corner-small` 的 8 DIP 圆角也在容器形状上。
    for (const std::string& variant : {std::string("filter"), std::string("assist")}) {
        INFO("variant: " << variant);
        const auto scene = build(variant, false, true);
        const auto fillItems = fills(scene);
        REQUIRE(fillItems.size() == 1);
        CHECK(sameColor(fillItems.front().brush, theme.color(ColorRole::Surface)));
        CHECK(jewel::detail::describeShape(fillItems.front().shape).radii.topLeft == 8.0f);
        REQUIRE(has(scene, ShapePaint::Border));
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Border) {
                CHECK(sameColor(item.border.top.brush, theme.color(ColorRole::OutlineVariant)));
            }
        }
    }

    // 选中的 filter：`secondary-container` 容器、没有轮廓，标签前多一个 16 DIP 的对勾
    // （路径描边被展平成填充，因此是第二条 Fill 条目）。
    const auto selected = build(std::string("filter"), true, true);
    const auto selectedFills = fills(selected);
    REQUIRE(selectedFills.size() == 2);
    CHECK(sameColor(selectedFills.front().brush, theme.color(ColorRole::SecondaryContainer)));
    CHECK_FALSE(has(selected, ShapePaint::Border));
    CHECK(jewel::detail::describeShape(selectedFills.back().shape).kind ==
          jewel::detail::RenderableShapeKind::Path);
    CHECK(sameColor(selectedFills.back().brush,
                    theme.color(ColorRole::OnSecondaryContainer)));

    // assist 芯片没有选中态：程序化写进去的勾选不画对勾、也不换容器（取舍写在
    // `chip_visual.cpp`）。
    const auto assistChecked = build(std::string("assist"), true, true);
    CHECK(fills(assistChecked).size() == 1);
    CHECK(has(assistChecked, ShapePaint::Border));

    // 禁用：容器与轮廓压到 `on-surface` 的 12%（标签与对勾是 38%，对勾在这里能量到）。
    const auto disabled = build(std::string("filter"), true, false);
    const auto disabledFills = fills(disabled);
    REQUIRE(disabledFills.size() == 2);
    const std::optional<jewel::Color> container = disabledFills.front().brush.flatColor();
    REQUIRE(container.has_value());
    CHECK(std::abs(container->a - 0.12f) < 0.01f);
    const std::optional<jewel::Color> mark = disabledFills.back().brush.flatColor();
    REQUIRE(mark.has_value());
    CHECK(std::abs(mark->a - 0.38f) < 0.01f);
    for (const jewel::render::ShapeItem& item : disabled.items) {
        if (item.paint == ShapePaint::Border) {
            const std::optional<jewel::Color> edge = item.border.top.brush.flatColor();
            REQUIRE(edge.has_value());
            CHECK(std::abs(edge->a - 0.12f) < 0.01f);
        }
    }
}

TEST_CASE("A chip and an icon button share the button's state layer and ripple tokens",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    // 芯片与图标按钮的悬停蒙版与按下的水波纹来自按钮同一份实现
    // （`interaction_feedback.cpp`）：容器色与轮廓不同，强度不该不同——蒙版 8%、水波纹
    // 12% 逐值相等才算共享。
    const auto buildScene = [](Element control, bool pressed) {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<Widget> root = reconciler.mount(Column().children({control}), dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        REQUIRE(root->children().size() == 1);
        const jewel::Rect box = root->children().front()->layoutBounds();
        InputRouter router(*root);
        const jewel::Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
        router.pointerMove(centre);
        if (pressed) {
            router.pointerDown(centre);
        }
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto maskAlpha = [](const jewel::render::SceneSnapshot& scene) {
        float alpha = 0.0f;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint != ShapePaint::Fill) {
                continue;
            }
            const std::optional<jewel::Color> color = item.brush.flatColor();
            if (color.has_value()) {
                alpha = (std::max)(alpha, color->a < 1.0f ? color->a : 0.0f);
            }
        }
        return alpha;
    };
    const auto rippleAlpha = [](const jewel::render::SceneSnapshot& scene) {
        float alpha = 0.0f;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint != ShapePaint::Fill) {
                continue;
            }
            if (const jewel::RadialGradientBrush* gradient = item.brush.asRadialGradient()) {
                for (const jewel::GradientStop& stop : gradient->stops) {
                    alpha = (std::max)(alpha, stop.color.a);
                }
            }
        }
        return alpha;
    };

    const jewel::render::SceneSnapshot buttonHover =
        buildScene(Element(Button("操作")), false);
    const jewel::render::SceneSnapshot chipHover =
        buildScene(Element(jewel::Chip("辅助")), false);
    const jewel::render::SceneSnapshot iconHover =
        buildScene(iconButtonElement("standard", false), false);
    CHECK(maskAlpha(buttonHover) == Catch::Approx(0.08f).margin(0.001f));
    CHECK(maskAlpha(chipHover) == Catch::Approx(maskAlpha(buttonHover)).margin(0.001f));
    CHECK(maskAlpha(iconHover) == Catch::Approx(maskAlpha(buttonHover)).margin(0.001f));

    const jewel::render::SceneSnapshot buttonPress =
        buildScene(Element(Button("操作")), true);
    const jewel::render::SceneSnapshot chipPress =
        buildScene(Element(jewel::Chip("辅助")), true);
    const jewel::render::SceneSnapshot iconPress =
        buildScene(iconButtonElement("standard", false), true);
    CHECK(rippleAlpha(buttonPress) == Catch::Approx(0.12f).margin(0.001f));
    CHECK(rippleAlpha(chipPress) == Catch::Approx(rippleAlpha(buttonPress)).margin(0.001f));
    CHECK(rippleAlpha(iconPress) == Catch::Approx(rippleAlpha(buttonPress)).margin(0.001f));
}

TEST_CASE("An icon button is an action button unless it is toggleable", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int actions = 0;
    int toggles = 0;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({iconButtonElement("standard", false)
                               | jewel::properties::OnCommand << [&actions] { ++actions; }}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* action = dynamic_cast<IconButton*>(mounted->children()[0].get());
    REQUIRE(action != nullptr);
    action->onToggled([&toggles](bool) { ++toggles; });
    CHECK_FALSE(action->toggleable());

    InputRouter actionRouter(*mounted);
    const jewel::Point point{action->layoutBounds().x + action->layoutBounds().width * 0.5f,
                             action->layoutBounds().y + action->layoutBounds().height * 0.5f};
    actionRouter.pointerDown(point);
    actionRouter.pointerUp(point);
    CHECK(actions == 1);
    CHECK(toggles == 0);
    CHECK_FALSE(action->checked());

    action->toggleable(true);
    CHECK(action->toggleable());
    actionRouter.pointerDown(point);
    actionRouter.pointerUp(point);
    CHECK(actions == 2);
    CHECK(toggles == 1);
    CHECK(action->checked());
}

TEST_CASE("A toggleable icon button toggles by pointer, keyboard and API", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({iconButtonElement("standard", false)
                               | jewel::as<IconButton> | jewel::properties::Toggleable << true}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    // 挂出来的必须还是图标按钮：派生类继承了基类的工厂，快照会把它丢掉，这里守着
    // "自己声明工厂"这一行不能少。
    auto* button = dynamic_cast<IconButton*>(mounted->children()[0].get());
    REQUIRE(button != nullptr);

    // MD3 几何：24 DIP 图标 + 四周 8 DIP 内边距 = 40 DIP 见方；图标按自己的尺寸居中，
    // 不撑满 40 DIP。
    CHECK(button->desiredSize().width == Catch::Approx(40.0f));
    CHECK(button->desiredSize().height == Catch::Approx(40.0f));
    REQUIRE(button->children().size() == 1);
    const jewel::Rect iconBox = button->children()[0]->layoutBounds();
    CHECK(iconBox.width == Catch::Approx(24.0f));
    CHECK(iconBox.height == Catch::Approx(24.0f));
    CHECK(iconBox.x == Catch::Approx((button->localBounds().width - 24.0f) * 0.5f));
    CHECK(iconBox.y == Catch::Approx((button->localBounds().height - 24.0f) * 0.5f));
    // 整只控件只有一个焦点停靠点：图标既不吃指针，也不进 Tab 序列。
    CHECK_FALSE(button->children()[0]->hitTestVisible());
    CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*button->children()[0]));
    CHECK_FALSE(button->checked());

    // 回调只在用户操作之后来，参数是新状态。
    std::vector<bool> reported;
    button->onToggled([&reported](bool state) { reported.push_back(state); });

    InputRouter router(*mounted);
    const jewel::Point center{button->layoutBounds().x + button->layoutBounds().width * 0.5f,
                              button->layoutBounds().y + button->layoutBounds().height * 0.5f};
    const auto click = [&router](jewel::Point point) {
        router.pointerDown(point);
        router.pointerUp(point);
    };
    const auto sendKey = [button](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = button;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(*button, args);
    };

    // 点一下切换一次；与按钮一致，点一下不给焦点（`focusOnPress` 只留给输入型控件）。
    click(center);
    CHECK(button->checked());
    CHECK(button->stateGroup() == IconButton::CheckState::Checked);
    CHECK_FALSE(button->isFocused());
    REQUIRE(reported.size() == 1);
    CHECK(reported.back());

    click(center);
    CHECK_FALSE(button->checked());
    CHECK(button->stateGroup() == IconButton::CheckState::Unchecked);
    REQUIRE(reported.size() == 2);
    CHECK_FALSE(reported.back());

    // 空格与回车都能切换（WPF 的惯例），键盘切换时焦点留在原处，可以连着按。
    REQUIRE(router.focus().focus(*button));
    sendKey(jewel::KeyCode::Space);
    CHECK(button->checked());
    CHECK(button->isFocused());
    sendKey(jewel::KeyCode::Enter);
    CHECK_FALSE(button->checked());
    CHECK(button->isFocused());
    CHECK(reported.size() == 4);

    // 程序化写入与属性键都不回调：它们走的是"同步模型"这条路，不是用户操作。
    const std::size_t before = reported.size();
    button->checked(true);
    CHECK(button->checked());
    CHECK(reported.size() == before);
    CHECK(button->getProperty(IconButton::IsCheckedProperty));
    button->setProperty(IconButton::IsCheckedProperty, false);
    CHECK_FALSE(button->checked());
    CHECK_FALSE(button->getProperty(IconButton::IsCheckedProperty));
    CHECK(reported.size() == before);

    // 声明式那条路同样只写状态：属性先到，命令最后到，点击处理器因此不会被清掉。
    int commands = 0;
    Ref<Widget> declared = reconciler.mount(
        Column().children({iconButtonElement("standard", false)
                               | jewel::as<IconButton> | jewel::properties::Toggleable << true
                               | jewel::properties::IsChecked << true
                               | jewel::properties::OnCommand << [&commands] { ++commands; }}),
        dispatcher);
    REQUIRE(declared);
    jewel::detail::measureWidget(*declared, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*declared, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(declared->children().size() == 1);
    auto* preselected = dynamic_cast<IconButton*>(declared->children()[0].get());
    REQUIRE(preselected != nullptr);
    CHECK(preselected->checked());

    // 命令与切换一起生效：点一下既改状态，也跑声明的命令，二者缺一都是接错了线。
    InputRouter declaredRouter(*declared);
    const jewel::Point declaredCenter{
        preselected->layoutBounds().x + preselected->layoutBounds().width * 0.5f,
        preselected->layoutBounds().y + preselected->layoutBounds().height * 0.5f};
    declaredRouter.pointerDown(declaredCenter);
    declaredRouter.pointerUp(declaredCenter);
    CHECK_FALSE(preselected->checked());
    CHECK(commands == 1);

    // 禁用后连指针带键盘都不再响应，也不该被 Tab 当成焦点停靠点。
    button->enabled(false);
    button->checked(false);
    router.pointerMove(center);
    click(center);
    CHECK_FALSE(button->checked());
    sendKey(jewel::KeyCode::Space);
    sendKey(jewel::KeyCode::Enter);
    CHECK_FALSE(button->checked());
    CHECK(reported.size() == before);
    CHECK_FALSE(jewel::detail::InputAccess::isFocusable(*button));
}

TEST_CASE("An icon button paints the MD3 variants, borders and selection", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::detail::RenderableShapeKind;
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 一个状态一棵树：场景里的条目就全是这只图标按钮的。
    jewel::Rect buttonBox;
    const auto build = [&](std::string variant, bool checked, bool enabled) {
        Ref<Widget> root = reconciler.mount(
            Column().children({iconButtonElement(std::move(variant), checked, enabled)}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        REQUIRE(root->children().size() == 1);
        auto* button = dynamic_cast<IconButton*>(root->children()[0].get());
        REQUIRE(button != nullptr);
        buttonBox = button->layoutBounds();
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto fillsOfKind = [](const jewel::render::SceneSnapshot& scene,
                                RenderableShapeKind kind) {
        std::vector<jewel::render::ShapeItem> items;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill &&
                jewel::detail::describeShape(item.shape).kind == kind) {
                items.push_back(item);
            }
        }
        return items;
    };
    const auto borderCount = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Border) {
                ++count;
            }
        }
        return count;
    };
    const auto borderColour = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Border) {
                return item.border.top.brush.flatColor();
            }
        }
        return std::optional<jewel::Color>{};
    };
    const auto sameColor = [](const jewel::Brush& brush, const jewel::Color& expected) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() && std::abs(flat->r - expected.r) < 0.001f &&
               std::abs(flat->g - expected.g) < 0.001f &&
               std::abs(flat->b - expected.b) < 0.001f;
    };
    const auto sameFlat = [](const jewel::Color& actual, const jewel::Color& expected) {
        return std::abs(actual.r - expected.r) < 0.001f &&
               std::abs(actual.g - expected.g) < 0.001f &&
               std::abs(actual.b - expected.b) < 0.001f;
    };

    // 每种样式都按 MD3 图标按钮的两态令牌表配色：未选中一档、选中一档，切换因此一定
    // 看得见。状态层、水波纹与轮廓由 `button_visual.cpp` 提供，这里只看令牌结果。
    const auto checkIcons = [&](const jewel::render::SceneSnapshot& scene,
                                const ColorRole role) {
        const auto icons = fillsOfKind(scene, RenderableShapeKind::Path);
        REQUIRE(icons.size() == 1);
        CHECK(sameColor(icons.front().brush, theme.color(role)));
    };

    // standard：没有容器、没有轮廓，图标在选中时升到 `primary`。
    {
        const auto scene = build("standard", false, true);
        CHECK(fillsOfKind(scene, RenderableShapeKind::Box).empty());
        checkIcons(scene, ColorRole::OnSurfaceVariant);
        CHECK(borderCount(scene) == 0);
    }
    {
        const auto scene = build("standard", true, true);
        CHECK(fillsOfKind(scene, RenderableShapeKind::Box).empty());
        checkIcons(scene, ColorRole::Primary);
        CHECK(borderCount(scene) == 0);
    }

    // filled：未选中 `surface-container-highest` + `primary`，选中 `primary` +
    // `on-primary`；圆角 20 DIP（40 DIP 见方 → corner-full）。
    {
        const auto scene = build("filled", false, true);
        const auto containers = fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        CHECK(sameColor(containers.front().brush,
                        theme.color(ColorRole::SurfaceContainerHighest)));
        CHECK(jewel::detail::describeShape(containers.front().shape).radii.topLeft == 20.0f);
        checkIcons(scene, ColorRole::Primary);

        // 图标墨迹的中心就是按钮中心：SVG 的 24×24 画布居中放进 40×40 的容器。
        const auto icons = fillsOfKind(scene, RenderableShapeKind::Path);
        const jewel::detail::ShapeDescription description =
            jewel::detail::describeShape(icons.front().shape);
        const jewel::Point inkCentre = icons.front().transform.transformPoint(
            jewel::Point{description.localBounds.x + description.localBounds.width * 0.5f,
                         description.localBounds.y + description.localBounds.height * 0.5f});
        CHECK(inkCentre.x ==
              Catch::Approx(buttonBox.x + buttonBox.width * 0.5f).margin(0.5f));
        CHECK(inkCentre.y ==
              Catch::Approx(buttonBox.y + buttonBox.height * 0.5f).margin(0.5f));
    }
    {
        const auto scene = build("filled", true, true);
        const auto containers = fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        CHECK(sameColor(containers.front().brush, theme.color(ColorRole::Primary)));
        checkIcons(scene, ColorRole::OnPrimary);
    }

    // tonal：未选中 `secondary-container` / `on-secondary-container`，选中 `secondary` /
    // `on-secondary`。
    {
        const auto scene = build("tonal", false, true);
        const auto containers = fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        CHECK(sameColor(containers.front().brush, theme.color(ColorRole::SecondaryContainer)));
        checkIcons(scene, ColorRole::OnSecondaryContainer);
    }
    {
        const auto scene = build("tonal", true, true);
        const auto containers = fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        CHECK(sameColor(containers.front().brush, theme.color(ColorRole::Secondary)));
        checkIcons(scene, ColorRole::OnSecondary);
    }

    // outlined：未选中透明 + 1 DIP `outline` 轮廓；选中换 `inverse-surface` 并去掉轮廓。
    {
        const auto scene = build("outlined", false, true);
        CHECK(fillsOfKind(scene, RenderableShapeKind::Box).empty());
        checkIcons(scene, ColorRole::OnSurfaceVariant);
        REQUIRE(borderCount(scene) == 1);
        const std::optional<jewel::Color> edge = borderColour(scene);
        REQUIRE(edge.has_value());
        CHECK(sameFlat(*edge, theme.color(ColorRole::Outline)));
    }
    {
        const auto scene = build("outlined", true, true);
        const auto containers = fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        CHECK(sameColor(containers.front().brush, theme.color(ColorRole::InverseSurface)));
        checkIcons(scene, ColorRole::InverseOnSurface);
        CHECK(borderCount(scene) == 0);
    }

    // 不认识的样式名落到 standard。
    {
        const auto scene = build("bogus", false, true);
        CHECK(fillsOfKind(scene, RenderableShapeKind::Box).empty());
        checkIcons(scene, ColorRole::OnSurfaceVariant);
        CHECK(borderCount(scene) == 0);
    }

    // 禁用：容器与轮廓压到 `on-surface` 的 12%，图标 38%。
    {
        const auto scene = build("filled", false, false);
        const auto containers = fillsOfKind(scene, RenderableShapeKind::Box);
        REQUIRE(containers.size() == 1);
        const std::optional<jewel::Color> container = containers.front().brush.flatColor();
        REQUIRE(container.has_value());
        CHECK(std::abs(container->a - 0.12f) < 0.01f);
        const auto icons = fillsOfKind(scene, RenderableShapeKind::Path);
        REQUIRE(icons.size() == 1);
        const std::optional<jewel::Color> ink = icons.front().brush.flatColor();
        REQUIRE(ink.has_value());
        CHECK(std::abs(ink->a - 0.38f) < 0.01f);
    }
    {
        const auto scene = build("outlined", false, false);
        CHECK(fillsOfKind(scene, RenderableShapeKind::Box).empty());
        REQUIRE(borderCount(scene) == 1);
        const std::optional<jewel::Color> edge = borderColour(scene);
        REQUIRE(edge.has_value());
        CHECK(std::abs(edge->a - 0.12f) < 0.01f);
        const auto icons = fillsOfKind(scene, RenderableShapeKind::Path);
        REQUIRE(icons.size() == 1);
        const std::optional<jewel::Color> ink = icons.front().brush.flatColor();
        REQUIRE(ink.has_value());
        CHECK(std::abs(ink->a - 0.38f) < 0.01f);
    }
}

namespace {

// 分段按钮各段在控件本地坐标下的矩形：绘制出来的容器填充就是分段几何，测试按同一份
// 几何取点，因此不需要在用例里重算标签宽度。
std::vector<jewel::Rect> segmentBoxes(jewel::SegmentedButton& control) {
    std::vector<jewel::Rect> boxes;
    jewel::PaintContext context{jewel::Size{control.localBounds().width,
                                            control.localBounds().height}};
    jewel::detail::paintWidget(control, context);
    const jewel::DisplayList list = context.finish();
    for (std::size_t index = 0; index < list.size(); ++index) {
        const jewel::PaintCommand& command = list[index];
        // 容器是"填充、不描边、不透明"的那几条；状态层是半透明，对勾是描边。
        if (command.kind != jewel::PaintCommandKind::Shape || command.stroked ||
            command.brush.isNone()) {
            continue;
        }
        const std::optional<jewel::Color> flat = command.brush.flatColor();
        if (!flat.has_value() || flat->a < 0.999f) {
            continue;
        }
        boxes.push_back(jewel::detail::describeShape(command.shape).localBounds);
    }
    return boxes;
}

} // namespace

TEST_CASE("A segmented button keeps exactly one segment selected", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({SegmentedButton()
                               | jewel::properties::Items << std::vector<std::string>{"日", "周", "月"}}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    // 挂出来的必须还是分段按钮：派生控件漏了 `JEWEL_INSTANCE_FACTORY` 会静默变成基类。
    auto* segmented = dynamic_cast<SegmentedButton*>(mounted->children()[0].get());
    REQUIRE(segmented != nullptr);

    // MD3 几何：容器 40 DIP 高；有段就有且只有一段选中，默认第一段。
    CHECK(segmented->desiredSize().height == Catch::Approx(40.0f));
    CHECK(segmented->selectedIndex() == 0);
    REQUIRE(segmented->items().size() == 3);
    CHECK(segmented->items()[1] == "周");

    const std::vector<jewel::Rect> boxes = segmentBoxes(*segmented);
    REQUIRE(boxes.size() == 3);
    // 三段首尾相接、共享边不留缝。
    for (std::size_t index = 1; index < boxes.size(); ++index) {
        CHECK(boxes[index].x ==
              Catch::Approx(boxes[index - 1].x + boxes[index - 1].width));
    }
    const auto centerOf = [segmented](const jewel::Rect& box) {
        const jewel::Rect bounds = segmented->layoutBounds();
        return jewel::Point{bounds.x + box.x + box.width * 0.5f,
                            bounds.y + box.y + box.height * 0.5f};
    };

    std::vector<int> reported;
    segmented->onSelectionChanged([&reported](int index) { reported.push_back(index); });

    InputRouter router(*mounted);
    const auto click = [&router](jewel::Point point) {
        router.pointerDown(point);
        router.pointerUp(point);
    };

    // 指针：点中间一段就选中间一段；点已经选中的一段什么也不发生（单选没有"取消"）。
    click(centerOf(boxes[1]));
    CHECK(segmented->selectedIndex() == 1);
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == 1);
    // 与按钮一致，点一下不给焦点（`focusOnPress` 只留给输入型控件）。
    CHECK_FALSE(segmented->isFocused());
    click(centerOf(boxes[1]));
    CHECK(segmented->selectedIndex() == 1);
    CHECK(reported.size() == 1);

    // 键盘：整条控件一个焦点停靠点，左右方向键把选中挪一格，到头回绕。
    const auto sendKey = [segmented](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = segmented;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(*segmented, args);
    };
    REQUIRE(router.focus().focus(*segmented));
    sendKey(jewel::KeyCode::Right);
    CHECK(segmented->selectedIndex() == 2);
    CHECK(reported.size() == 2);
    // 末尾再往右绕回第一段。
    sendKey(jewel::KeyCode::Right);
    CHECK(segmented->selectedIndex() == 0);
    CHECK(reported.size() == 3);
    // 开头再往左绕回最后一段。
    sendKey(jewel::KeyCode::Left);
    CHECK(segmented->selectedIndex() == 2);
    sendKey(jewel::KeyCode::Home);
    CHECK(segmented->selectedIndex() == 0);
    sendKey(jewel::KeyCode::End);
    CHECK(segmented->selectedIndex() == 2);
    CHECK(reported.size() == 6);
    // 空格与回车确认当前段：已经选中，因此不回调。
    sendKey(jewel::KeyCode::Space);
    sendKey(jewel::KeyCode::Enter);
    CHECK(segmented->selectedIndex() == 2);
    CHECK(reported.size() == 6);
    // 键盘换段时焦点留在控件上。
    CHECK(segmented->isFocused());

    // 程序化写入与属性键都不回调：它们走的是"同步模型"这条路，不是用户操作。
    const std::size_t before = reported.size();
    segmented->selectedIndex(1);
    CHECK(segmented->selectedIndex() == 1);
    CHECK(reported.size() == before);
    segmented->setProperty(SegmentedButton::IsSelectedIndexProperty, 2);
    CHECK(segmented->selectedIndex() == 2);
    CHECK(segmented->getProperty(SegmentedButton::IsSelectedIndexProperty));
    CHECK(reported.size() == before);

    // 标签列表变化会重新测量；段数变少时选中下标被夹回合法范围。
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    const float narrow = segmented->desiredSize().width;
    segmented->items({"短", "更长的一段", "中等"});
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    CHECK(segmented->desiredSize().width > narrow);
    segmented->items({"一"});
    CHECK(segmented->items().size() == 1);
    CHECK(segmented->selectedIndex() == 0);

    // 禁用后连指针带键盘都不再响应。
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    const std::vector<jewel::Rect> disabledBoxes = segmentBoxes(*segmented);
    REQUIRE(disabledBoxes.size() == 1);
    segmented->enabled(false);
    click(centerOf(disabledBoxes[0]));
    sendKey(jewel::KeyCode::Right);
    CHECK(segmented->selectedIndex() == 0);
    CHECK(reported.size() == before);
}

TEST_CASE("A segmented button paints shared edges, round outer ends and one check mark",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::style::ColorRole;

    struct PaintedBox {
        jewel::detail::ShapeDescription shape;
        jewel::Brush brush;
    };
    const auto sameColor = [](const jewel::Brush& brush, const jewel::Color& expected) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() && std::abs(flat->r - expected.r) < 0.001f &&
               std::abs(flat->g - expected.g) < 0.001f &&
               std::abs(flat->b - expected.b) < 0.001f;
    };
    const auto alphaOf = [](const jewel::Brush& brush) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() ? flat->a : 1.0f;
    };

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Ref<SegmentedButton> control(new SegmentedButton(dispatcher));
    control->items({"一", "二", "三"});
    control->selectedIndex(1);
    jewel::detail::measureWidget(*control, jewel::Size{300.0f, 80.0f});
    jewel::detail::arrangeWidget(*control, jewel::Rect{0.0f, 0.0f, 300.0f, 40.0f});
    CHECK(control->desiredSize().height == Catch::Approx(40.0f));

    // 一个状态一棵绘制列表：列表里只剩这条控件的指令。
    const auto record = [&control](bool enabled) {
        control->enabled(enabled);
        jewel::PaintContext context{jewel::Size{300.0f, 40.0f}};
        jewel::detail::paintWidget(*control, context);
        return context.finish();
    };

    std::vector<PaintedBox> containers;
    std::vector<jewel::BorderStyle> borders;
    std::vector<jewel::detail::ShapeDescription> checks;
    std::vector<jewel::Brush> labels;
    const jewel::DisplayList list = record(true);
    for (std::size_t index = 0; index < list.size(); ++index) {
        const jewel::PaintCommand& command = list[index];
        if (command.kind == jewel::PaintCommandKind::Shape && !command.stroked &&
            !command.brush.isNone()) {
            containers.push_back(
                PaintedBox{jewel::detail::describeShape(command.shape), command.brush});
        } else if (command.kind == jewel::PaintCommandKind::Border) {
            borders.push_back(command.border);
        } else if (command.kind == jewel::PaintCommandKind::Shape && command.stroked) {
            checks.push_back(jewel::detail::describeShape(command.shape));
        } else if (command.kind == jewel::PaintCommandKind::Text) {
            labels.push_back(command.brush);
        }
    }

    // 三段、三条边框、恰好一个对勾、三个标签。
    REQUIRE(containers.size() == 3);
    REQUIRE(borders.size() == 3);
    REQUIRE(checks.size() == 1);
    REQUIRE(labels.size() == 3);

    // 段首尾相接：后一段从前一段的右边缘开始，段与段之间没有缝。
    for (std::size_t index = 1; index < containers.size(); ++index) {
        CHECK(containers[index].shape.localBounds.x ==
              Catch::Approx(containers[index - 1].shape.localBounds.x +
                            containers[index - 1].shape.localBounds.width));
        CHECK(containers[index].shape.localBounds.height == Catch::Approx(40.0f));
    }

    // 只有最外两段的外侧两角是 `corner-full`（40 DIP 高 → 20 DIP），内部共享边是直角。
    CHECK(containers[0].shape.radii.topLeft == Catch::Approx(20.0f));
    CHECK(containers[0].shape.radii.bottomLeft == Catch::Approx(20.0f));
    CHECK(containers[0].shape.radii.topRight == 0.0f);
    CHECK(containers[0].shape.radii.bottomRight == 0.0f);
    CHECK(containers[1].shape.radii.topLeft == 0.0f);
    CHECK(containers[1].shape.radii.topRight == 0.0f);
    CHECK(containers[1].shape.radii.bottomLeft == 0.0f);
    CHECK(containers[1].shape.radii.bottomRight == 0.0f);
    CHECK(containers[2].shape.radii.topRight == Catch::Approx(20.0f));
    CHECK(containers[2].shape.radii.bottomRight == Catch::Approx(20.0f));
    CHECK(containers[2].shape.radii.topLeft == 0.0f);
    CHECK(containers[2].shape.radii.bottomLeft == 0.0f);

    // 选中段是 `secondary-container`，其余是 `surface`。
    CHECK(sameColor(containers[0].brush, theme.color(ColorRole::Surface)));
    CHECK(sameColor(containers[1].brush, theme.color(ColorRole::SecondaryContainer)));
    CHECK(sameColor(containers[2].brush, theme.color(ColorRole::Surface)));

    // 共享边只画一次：每段上下都画，左边只有第一段、右边每段都画（最后一段是外沿）。
    CHECK(borders[0].top.width == Catch::Approx(1.0f));
    CHECK(borders[0].bottom.width == Catch::Approx(1.0f));
    CHECK(borders[0].left.width == Catch::Approx(1.0f));
    CHECK(borders[0].right.width == Catch::Approx(1.0f));
    CHECK(borders[1].left.width == 0.0f);
    CHECK(borders[1].right.width == Catch::Approx(1.0f));
    CHECK(borders[2].left.width == 0.0f);
    CHECK(borders[2].right.width == Catch::Approx(1.0f));
    for (const jewel::BorderStyle& border : borders) {
        CHECK(sameColor(border.top.brush, theme.color(ColorRole::Outline)));
        CHECK(sameColor(border.right.brush, theme.color(ColorRole::Outline)));
    }

    // 标签：选中的那段用 `on-secondary-container`，其余用 `on-surface`。
    CHECK(sameColor(labels[0], theme.color(ColorRole::OnSurface)));
    CHECK(sameColor(labels[1], theme.color(ColorRole::OnSecondaryContainer)));
    CHECK(sameColor(labels[2], theme.color(ColorRole::OnSurface)));

    // 对勾只画在选中段里：是包自己画的路径，横向不出该段的矩形。
    CHECK(checks.front().kind == jewel::detail::RenderableShapeKind::Path);
    const jewel::Rect mark = checks.front().localBounds;
    const jewel::Rect selectedBox = containers[1].shape.localBounds;
    CHECK(mark.x >= selectedBox.x);
    CHECK(mark.x + mark.width <= selectedBox.x + selectedBox.width);

    // 禁用：容器与轮廓压到 `on-surface` 12%，标签与对勾 38%（对勾仍然画）。
    std::size_t disabledContainers = 0;
    std::size_t disabledChecks = 0;
    const jewel::DisplayList disabled = record(false);
    for (std::size_t index = 0; index < disabled.size(); ++index) {
        const jewel::PaintCommand& command = disabled[index];
        if (command.kind == jewel::PaintCommandKind::Shape && !command.stroked &&
            !command.brush.isNone()) {
            ++disabledContainers;
            CHECK(std::abs(alphaOf(command.brush) - 0.12f) < 0.01f);
        } else if (command.kind == jewel::PaintCommandKind::Shape && command.stroked) {
            ++disabledChecks;
            // 对勾是描边：颜色在描边样式里，填充是 `none`。
            CHECK(std::abs(alphaOf(command.stroke.brush) - 0.38f) < 0.01f);
        } else if (command.kind == jewel::PaintCommandKind::Border) {
            CHECK(std::abs(alphaOf(command.border.top.brush) - 0.12f) < 0.01f);
        } else if (command.kind == jewel::PaintCommandKind::Text) {
            CHECK(std::abs(alphaOf(command.brush) - 0.38f) < 0.01f);
        }
    }
    CHECK(disabledContainers == 3);
    CHECK(disabledChecks == 1);
}

TEST_CASE("Radio buttons keep exactly one selection per group", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({Element(RadioButton("小")), Element(RadioButton("中")),
                           Element(RadioButton("大"))}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 3);
    auto* small = dynamic_cast<RadioButton*>(mounted->children()[0].get());
    auto* medium = dynamic_cast<RadioButton*>(mounted->children()[1].get());
    auto* large = dynamic_cast<RadioButton*>(mounted->children()[2].get());
    REQUIRE(small != nullptr);
    REQUIRE(medium != nullptr);
    REQUIRE(large != nullptr);

    // 一开始组里什么都没有选中：单选按钮允许"初始空选"，只是用户点不回去。
    CHECK_FALSE(small->isChecked());
    CHECK_FALSE(medium->isChecked());
    CHECK_FALSE(large->isChecked());

    // 标签也参与尺寸：整行比 40 DIP 的状态层圆宽得多，高度按 48 DIP 的触摸目标撑开。
    CHECK(large->layoutBounds().width > 48.0f);
    CHECK(large->layoutBounds().height >= 48.0f);

    // 回调只在"变成选中"时来：被清掉不算。
    int checks = 0;
    for (RadioButton* radio : {small, medium, large}) {
        radio->onChecked([&checks] { ++checks; });
    }

    InputRouter router(*mounted);
    const auto centerOf = [](const RadioButton& radio) {
        const jewel::Rect bounds = radio.layoutBounds();
        return jewel::Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    };
    const auto clickOn = [&router, &centerOf](const RadioButton& radio) {
        const jewel::Point point = centerOf(radio);
        router.pointerDown(point);
        router.pointerUp(point);
    };

    clickOn(*medium);
    CHECK(medium->isChecked());
    // 点一下不给焦点（`focusOnPress` 只留给输入型控件），所以也不会点亮焦点环。
    CHECK_FALSE(medium->isFocused());
    CHECK(checks == 1);

    // 换一项：新的一项选中，旧的那项被清掉——清掉不回调。
    clickOn(*large);
    CHECK(large->isChecked());
    CHECK_FALSE(medium->isChecked());
    CHECK(checks == 2);

    // 点已经选中的那一项：什么都不发生，单选按钮点不掉。
    clickOn(*large);
    CHECK(large->isChecked());
    CHECK(checks == 2);

    // 方向键：选中往后挪一格并把焦点带走，到末尾回绕。
    REQUIRE(router.focus().focus(*large));
    const auto sendKey = [](RadioButton& radio, jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = &radio;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(radio, args);
    };
    sendKey(*large, jewel::KeyCode::Down);
    CHECK(small->isChecked());
    CHECK_FALSE(large->isChecked());
    CHECK(checks == 3);
    CHECK(router.focus().focused() == small);
    // 往前一格同样回绕（从头绕到尾）。
    sendKey(*small, jewel::KeyCode::Up);
    CHECK(large->isChecked());
    CHECK(checks == 4);

    // 程序化写入 `true` 与点击等价（清组内其它项，但不回调）；写 `false` 只清自己。
    small->checked(true);
    CHECK(small->isChecked());
    CHECK_FALSE(large->isChecked());
    CHECK(checks == 4);

    // 禁用后连指针带键盘都不再响应。
    small->enabled(false);
    small->checked(false);
    clickOn(*small);
    CHECK_FALSE(small->isChecked());
    sendKey(*small, jewel::KeyCode::Space);
    CHECK_FALSE(small->isChecked());
    CHECK(checks == 4);
}

TEST_CASE("A progress bar clamps its range and paints the fraction", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({ProgressBar() | jewel::properties::Value << 25.0f}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* bar = dynamic_cast<ProgressBar*>(mounted->children()[0].get());
    REQUIRE(bar != nullptr);

    CHECK(bar->minimum() == 0.0f);
    CHECK(bar->maximum() == 100.0f);
    CHECK(bar->value() == 25.0f);
    CHECK(bar->progress() == Catch::Approx(0.25f));
    // 只读控件：Tab 不该停在它身上。
    CHECK_FALSE(bar->isFocusable());
    // 纵向占用只有一根轨道；横向铺满可用宽度（Column 里默认拉伸）。
    CHECK(bar->layoutBounds().height == 4.0f);
    CHECK(bar->layoutBounds().width == 300.0f);

    // 绘制顺序是轨道、指示条、末尾停止点；25% 就是 75 DIP。
    const auto rects = [&mounted] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {300.0f, 200.0f};
        jewel::detail::SceneComposer composer;
        std::vector<jewel::Rect> result;
        for (const jewel::render::ShapeItem& item : composer.build(*mounted, options).items) {
            if (item.paint == jewel::render::ShapePaint::Fill) {
                result.push_back(item.shape.bounds());
            }
        }
        return result;
    }();
    REQUIRE(rects.size() == 3);
    CHECK(rects[0] == jewel::Rect{0.0f, 0.0f, 300.0f, 4.0f});
    CHECK(rects[1] == jewel::Rect{0.0f, 0.0f, 75.0f, 4.0f});
    CHECK(rects[2] == jewel::Rect{296.0f, 0.0f, 4.0f, 4.0f});

    // 取值夹进范围：写下界之下、上界之上都不会越界。
    bar->value(150.0f);
    CHECK(bar->value() == 100.0f);
    CHECK(bar->progress() == 1.0f);
    bar->value(-20.0f);
    CHECK(bar->value() == 0.0f);
    CHECK(bar->progress() == 0.0f);

    // 把下界抬过上界：上界跟着抬起来，范围因此永远不倒挂；取值随之夹回范围。
    bar->minimum(50.0f).maximum(200.0f).value(125.0f);
    CHECK(bar->progress() == Catch::Approx(0.5f));
    bar->minimum(300.0f);
    CHECK(bar->maximum() == 300.0f);
    CHECK(bar->value() == 300.0f);
    // 范围长度是 0：没有"完成百分之几"可言。
    CHECK(bar->progress() == 0.0f);

    // 上界写到下界之下：下界不动，范围收成空，而不是把下界一起拉下来。
    bar->minimum(50.0f).maximum(10.0f);
    CHECK(bar->minimum() == 50.0f);
    CHECK(bar->maximum() == 50.0f);
}

TEST_CASE("An indeterminate progress bar lets the pack loop itself", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({ProgressBar()
                               | jewel::properties::Value << 40.0f
                               | jewel::properties::IsIndeterminate << true}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* bar = dynamic_cast<ProgressBar*>(mounted->children()[0].get());
    REQUIRE(bar != nullptr);

    // 不定态只是"不再看取值"：取值仍可读可写，进度条的其它语义不变。
    CHECK(bar->isIndeterminate());
    CHECK(bar->value() == 40.0f);
    CHECK(bar->progress() == Catch::Approx(0.4f));

    // 画出来的是一根轨道加两段循环指示条，不再有停止点（不动的点会被读成故障）。
    // 宿主没有时钟时循环不会被采样，相位停在四分之一程：两条一头一尾，各占 27%。
    jewel::detail::SceneBuildOptions options;
    options.viewport = {300.0f, 200.0f};
    jewel::detail::SceneComposer composer;
    std::vector<jewel::Rect> rects;
    for (const jewel::render::ShapeItem& item : composer.build(*mounted, options).items) {
        if (item.paint == jewel::render::ShapePaint::Fill) {
            rects.push_back(item.shape.bounds());
        }
    }
    REQUIRE(rects.size() == 3);
    CHECK(rects[0] == jewel::Rect{0.0f, 0.0f, 300.0f, 4.0f});
    CHECK(rects[1].width == Catch::Approx(82.0f).margin(1.0f));
    CHECK(rects[2].width == Catch::Approx(82.0f).margin(1.0f));
}

TEST_CASE("An indeterminate progress bar keeps moving once it is on screen", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({ProgressBar() | jewel::properties::IsIndeterminate << true});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{300.0f, 60.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 300.0f, 60.0f});
    REQUIRE(root->children().size() == 1);
    auto* bar = dynamic_cast<ProgressBar*>(root->children()[0].get());
    REQUIRE(bar != nullptr);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {300.0f, 60.0f};
    jewel::detail::SceneComposer composer;
    // 填充条目里第一条永远是整条轨道，第二条才是循环的那一段；只有一条就等于"宽度 0"。
    const auto barWidths = [&root, &composer, &options] {
        std::vector<float> widths;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint == ShapePaint::Fill) {
                widths.push_back(item.shape.bounds().width);
            }
        }
        return widths;
    };

    // 挂载时属性先于父节点写入，那时还没有时钟；循环是在第一帧真正绘制时补起来的。
    // 两条错开半周期的指示条意味着一开始就至少有一段在轨道上。
    const std::vector<float> first = barWidths();
    REQUIRE(first.size() >= 2);
    CHECK(first[0] == 300.0f);

    // 时钟往前走：指示条在动，而且是连续的（每次采样都与上一帧不同）。
    scheduler.advance(std::chrono::milliseconds(400));
    const std::vector<float> growing = barWidths();
    CHECK(growing != first);

    scheduler.advance(std::chrono::milliseconds(700));
    const std::vector<float> sliding = barWidths();
    CHECK(sliding != growing);

    // 关掉不定态：循环被替换下来，不再写相位；条回到确定态的 0%，只剩轨道和末尾停止点。
    bar->isIndeterminate(false);
    scheduler.advance(std::chrono::milliseconds(400));
    const std::vector<float> stopped = barWidths();
    REQUIRE(stopped.size() == 2);
    CHECK(stopped[1] == 4.0f);
}

TEST_CASE("Radio groups follow the parent unless a name is given", "[controls]") {
    // 无名组只看直接父控件：两个 Column 各自成组，互不影响。
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({
            Column().children({Element(RadioButton("A1")), Element(RadioButton("A2"))}),
            Column().children({Element(RadioButton("B1")), Element(RadioButton("B2"))}),
        }),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 2);
    auto* first = dynamic_cast<RadioButton*>(mounted->children()[0]->children()[0].get());
    auto* second = dynamic_cast<RadioButton*>(mounted->children()[0]->children()[1].get());
    auto* third = dynamic_cast<RadioButton*>(mounted->children()[1]->children()[0].get());
    auto* fourth = dynamic_cast<RadioButton*>(mounted->children()[1]->children()[1].get());
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(third != nullptr);
    REQUIRE(fourth != nullptr);

    first->select();
    CHECK(first->isChecked());
    third->select();
    CHECK(third->isChecked());
    // 另一组的选择不关本组的事。
    CHECK(first->isChecked());
    second->select();
    CHECK(second->isChecked());
    CHECK_FALSE(first->isChecked());
    CHECK(third->isChecked());
    CHECK_FALSE(fourth->isChecked());

    // 有名组跨容器：两个不同 Column 里的同名组照样互斥。
    third->groupName("size");
    fourth->groupName("size");
    first->groupName("size");
    third->checked(true);
    CHECK(third->isChecked());
    fourth->checked(true);
    CHECK(fourth->isChecked());
    CHECK_FALSE(third->isChecked());
    // 同名组把另一个容器里的也算了进来。
    first->checked(true);
    CHECK(first->isChecked());
    CHECK_FALSE(fourth->isChecked());
    // 改回无名：它重新回到"父容器"那一组，不再影响别的容器。
    first->groupName(std::string{});
    first->checked(true);
    CHECK(first->isChecked());
    CHECK_FALSE(second->isChecked());
}

TEST_CASE("A slider follows the pointer and steps with the keyboard", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({Slider() | jewel::properties::Value << 25.0f}), dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 120.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 120.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* slider = dynamic_cast<Slider*>(mounted->children()[0].get());
    REQUIRE(slider != nullptr);

    CHECK(slider->minimum() == 0.0f);
    CHECK(slider->maximum() == 100.0f);
    CHECK(slider->value() == 25.0f);
    CHECK(slider->step() == 1.0f);
    CHECK(slider->largeStep() == 10.0f);
    CHECK(slider->progress() == Catch::Approx(0.25f));
    // 一行触摸目标：44 DIP 高，横向铺满。
    CHECK(slider->layoutBounds().height == 44.0f);
    CHECK(slider->layoutBounds().width == 300.0f);

    // 画出来的几何：轨道两端各让出半个状态层，已走过的一段停在拇指中心。
    const auto fills = [&mounted] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {300.0f, 120.0f};
        jewel::detail::SceneComposer composer;
        std::vector<jewel::Rect> rects;
        for (const jewel::render::ShapeItem& item : composer.build(*mounted, options).items) {
            if (item.paint == jewel::render::ShapePaint::Fill) {
                rects.push_back(item.shape.bounds());
            }
        }
        return rects;
    }();
    REQUIRE(fills.size() == 3);
    CHECK(fills[0] == jewel::Rect{20.0f, 20.0f, 260.0f, 4.0f});
    CHECK(fills[1] == jewel::Rect{20.0f, 20.0f, 65.0f, 4.0f});
    CHECK(fills[2] == jewel::Rect{75.0f, 12.0f, 20.0f, 20.0f});

    // 用户改值才回调；程序化写入不回调。
    std::vector<float> reported;
    slider->onValueChanged([&reported](float value) { reported.push_back(value); });

    InputRouter router(*mounted);
    // 按在轨道中点：值直接落到 50（拇指中心走完 260 DIP 的轨道）。
    router.pointerDown(jewel::Point{150.0f, 22.0f});
    CHECK(slider->value() == Catch::Approx(50.0f));
    // 拖着走到 75% 的位置，再松手。
    router.pointerMove(jewel::Point{215.0f, 22.0f});
    CHECK(slider->value() == Catch::Approx(75.0f));
    router.pointerUp(jewel::Point{215.0f, 22.0f});
    REQUIRE(reported.size() == 2);
    CHECK(reported.back() == Catch::Approx(75.0f));

    // 键盘：方向键走 `step`，PageUp/PageDown 走 `largeStep`，Home/End 到两端。
    const auto sendKey = [slider](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = slider;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(*slider, args);
    };
    sendKey(jewel::KeyCode::Right);
    CHECK(slider->value() == 76.0f);
    sendKey(jewel::KeyCode::Down);
    CHECK(slider->value() == 75.0f);
    sendKey(jewel::KeyCode::PageUp);
    CHECK(slider->value() == 85.0f);
    sendKey(jewel::KeyCode::PageDown);
    CHECK(slider->value() == 75.0f);
    sendKey(jewel::KeyCode::Home);
    CHECK(slider->value() == 0.0f);
    sendKey(jewel::KeyCode::End);
    CHECK(slider->value() == 100.0f);
    // 到头了再按不会越界，也不回调。
    const std::size_t atEnd = reported.size();
    sendKey(jewel::KeyCode::Right);
    CHECK(slider->value() == 100.0f);
    CHECK(reported.size() == atEnd);

    // 程序化写入夹进范围且静默。
    slider->value(150.0f);
    CHECK(slider->value() == 100.0f);
    slider->value(-5.0f);
    CHECK(slider->value() == 0.0f);
    CHECK(reported.size() == atEnd);

    // 步长写负数按 0 处理：方向键不再改变取值。
    slider->step(-3.0f);
    CHECK(slider->step() == 0.0f);
    sendKey(jewel::KeyCode::Right);
    CHECK(slider->value() == 0.0f);

    // 禁用后指针与键盘都不再响应。
    slider->step(1.0f).value(40.0f);
    slider->enabled(false);
    router.pointerDown(jewel::Point{150.0f, 22.0f});
    CHECK(slider->value() == 40.0f);
    router.pointerUp(jewel::Point{150.0f, 22.0f});
    sendKey(jewel::KeyCode::Right);
    CHECK(slider->value() == 40.0f);
    CHECK(reported.size() == atEnd);
}

TEST_CASE("A slider keeps its state layer a full circle at either end", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({Slider() | jewel::properties::Value << 0.0f}), dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 120.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 120.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* slider = dynamic_cast<Slider*>(mounted->children()[0].get());
    REQUIRE(slider != nullptr);

    InputRouter router(*mounted);
    const auto fills = [&mounted] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {300.0f, 120.0f};
        jewel::detail::SceneComposer composer;
        std::vector<jewel::Rect> rects;
        for (const jewel::render::ShapeItem& item : composer.build(*mounted, options).items) {
            if (item.paint == jewel::render::ShapePaint::Fill) {
                rects.push_back(item.shape.bounds());
            }
        }
        return rects;
    };

    // 拇指在最左端：状态层是 40 DIP 的整圆，整个落在控件里，不会被边界压成半圆。
    router.pointerMove(jewel::Point{20.0f, 22.0f});
    REQUIRE(slider->commonState() == Slider::CommonState::PointerOver);
    const std::vector<jewel::Rect> atStart = fills();
    REQUIRE(atStart.size() == 3);
    CHECK(atStart[0] == jewel::Rect{0.0f, 2.0f, 40.0f, 40.0f});

    // 最右端同理。
    slider->value(100.0f);
    router.pointerMove(jewel::Point{280.0f, 22.0f});
    const std::vector<jewel::Rect> atEnd = fills();
    REQUIRE(atEnd.size() == 4);
    CHECK(atEnd[0] == jewel::Rect{260.0f, 2.0f, 40.0f, 40.0f});
}

TEST_CASE("A progress ring draws an arc for its fraction", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({ProgressRing() | jewel::properties::Value << 25.0f}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* ring = dynamic_cast<ProgressRing*>(mounted->children()[0].get());
    REQUIRE(ring != nullptr);

    CHECK(ring->minimum() == 0.0f);
    CHECK(ring->maximum() == 100.0f);
    CHECK(ring->value() == 25.0f);
    CHECK(ring->progress() == Catch::Approx(0.25f));
    // 只读控件：Tab 不该停在它身上；按正方形测量（默认直径 48）。
    CHECK_FALSE(ring->isFocusable());
    CHECK(ring->layoutBounds().height == 48.0f);

    // 弧是"整圈椭圆 + 虚线遮罩"：轨道与指示弧的几何都是同一条整圈椭圆，弧的信息在
    // 虚线的两段长度与相位里，两端另补两个圆点当圆头端点。
    struct Painted {
        jewel::render::ShapePaint paint;
        jewel::Rect bounds;
        std::vector<float> dash;
        float dashOffset = 0.0f;
    };
    const auto painted = [&mounted] {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {100.0f, 100.0f};
        jewel::detail::SceneComposer composer;
        std::vector<Painted> items;
        for (const jewel::render::ShapeItem& item : composer.build(*mounted, options).items) {
            items.push_back(Painted{item.paint, item.shape.bounds(), item.stroke.dash.pattern,
                                    item.stroke.dash.offset});
        }
        return items;
    };

    const jewel::Rect bounds = ring->layoutBounds();
    const float cx = bounds.x + bounds.width * 0.5f;
    const float cy = bounds.y + bounds.height * 0.5f;
    const float radius = std::min(bounds.width, bounds.height) * 0.5f - 2.0f;
    const jewel::Rect ringBox{cx - radius, cy - radius, radius * 2.0f, radius * 2.0f};
    const float perimeter = 2.0f * 3.14159265358979f * radius;

    const std::vector<Painted> quarter = painted();
    REQUIRE(quarter.size() == 4);
    // 轨道：整圈实线。
    CHECK(quarter[0].paint == jewel::render::ShapePaint::Stroke);
    CHECK(quarter[0].bounds == ringBox);
    CHECK(quarter[0].dash.empty());
    // 25% 从 12 点顺时针到 3 点：两端的圆点落在 12 点与 3 点。
    CHECK(quarter[1].paint == jewel::render::ShapePaint::Fill);
    CHECK(quarter[1].bounds.x == Catch::Approx(cx - 2.0f).margin(0.01f));
    CHECK(quarter[1].bounds.y == Catch::Approx(cy - radius - 2.0f).margin(0.01f));
    CHECK(quarter[2].bounds.x == Catch::Approx(cx + radius - 2.0f).margin(0.01f));
    CHECK(quarter[2].bounds.y == Catch::Approx(cy - 2.0f).margin(0.01f));
    // 指示弧：实线四分之一周长，相位从不偏移（0 度是 12 点）。
    REQUIRE(quarter[3].dash.size() == 2);
    CHECK(quarter[3].paint == jewel::render::ShapePaint::Stroke);
    CHECK(quarter[3].bounds == ringBox);
    CHECK(quarter[3].dash[0] == Catch::Approx(perimeter * 0.25f).margin(0.1f));
    CHECK(quarter[3].dash[1] == Catch::Approx(perimeter * 0.75f).margin(0.1f));
    CHECK(quarter[3].dashOffset == Catch::Approx(0.0f).margin(0.01f));

    // 0% 时不画指示弧，也不留端点（圆头会留下一个点，读起来像卡住了）。
    ring->value(0.0f);
    CHECK(painted().size() == 1);
    // 100% 是整圈：不加虚线，避免遮罩在接缝处留下淡痕。
    ring->value(100.0f);
    const std::vector<Painted> full = painted();
    REQUIRE(full.size() == 2);
    CHECK(full[1].bounds == ringBox);
    CHECK(full[1].dash.empty());

    // 取值范围与进度条同一套。
    ring->minimum(200.0f);
    CHECK(ring->maximum() == 200.0f);
    CHECK(ring->value() == 200.0f);
    CHECK(ring->progress() == 0.0f);
    ring->minimum(0.0f).maximum(100.0f).value(-5.0f);
    CHECK(ring->value() == 0.0f);
}

TEST_CASE("An indeterminate progress ring keeps spinning once it is on screen", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({ProgressRing() | jewel::properties::IsIndeterminate << true});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});
    REQUIRE(root->children().size() == 1);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {100.0f, 100.0f};
    jewel::detail::SceneComposer composer;
    // 弧本身是固定的整圈椭圆，转动体现在虚线的相位、呼吸体现在实线长度上——几何每帧
    // 都不变，因此这里比较的是遮罩参数而不是包围盒。
    const auto arcDash = [&root, &composer, &options] {
        std::vector<jewel::DashStyle> dashes;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint == ShapePaint::Stroke && !item.stroke.dash.pattern.empty()) {
                dashes.push_back(item.stroke.dash);
            }
        }
        return dashes;
    };

    // 挂载时没有时钟，循环是在第一帧绘制时补起来的；之后弧一直在转。
    const std::vector<jewel::DashStyle> first = arcDash();
    REQUIRE(first.size() == 1);
    scheduler.advance(std::chrono::milliseconds(300));
    const std::vector<jewel::DashStyle> turning = arcDash();
    REQUIRE(turning.size() == 1);
    CHECK_FALSE(first[0].offset == turning[0].offset);

    scheduler.advance(std::chrono::milliseconds(400));
    const std::vector<jewel::DashStyle> later = arcDash();
    REQUIRE(later.size() == 1);
    CHECK_FALSE(turning[0].offset == later[0].offset);
    // 两个相位差 400 ms：转动之外弧长也在呼吸，实线段长度不可能一直相同。
    CHECK_FALSE(turning[0].pattern[0] == later[0].pattern[0]);
}

TEST_CASE("An indeterminate ring only ever moves its arc forwards", "[controls]") {
    using jewel::render::ShapePaint;

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({ProgressRing() | jewel::properties::IsIndeterminate << true});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});

    jewel::detail::SceneBuildOptions options;
    options.viewport = {100.0f, 100.0f};
    jewel::detail::SceneComposer composer;
    // 弧的两端（度）来自虚线的相位与实线长度：0 度是 12 点，顺时针为正。
    const auto arcEnds = [&root, &composer, &options](float& tail, float& head) {
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint != ShapePaint::Stroke || item.stroke.dash.pattern.empty()) {
                continue;
            }
            const float perimeter = item.stroke.dash.pattern[0] + item.stroke.dash.pattern[1];
            tail = item.stroke.dash.offset / perimeter * 360.0f;
            head = tail + item.stroke.dash.pattern[0] / perimeter * 360.0f;
            return true;
        }
        return false;
    };
    // 端头只会向前：把差值折进 (-180, 180] 后必须为正。
    const auto forward = [](float previous, float current) {
        float delta = std::fmod(current - previous + 540.0f, 360.0f) - 180.0f;
        return delta;
    };

    float tail = 0.0f;
    float head = 0.0f;
    REQUIRE(arcEnds(tail, head));
    float previousTail = tail;
    float previousHead = head;
    // 采样两个完整周期（2 × 1333 ms），伸长与收短各会被踩到好几次。
    for (int step = 0; step < 60; ++step) {
        scheduler.advance(std::chrono::milliseconds(45));
        REQUIRE(arcEnds(tail, head));
        CHECK(forward(previousTail, tail) > 0.0f);
        CHECK(forward(previousHead, head) > 0.0f);
        previousTail = tail;
        previousHead = head;
    }
}

TEST_CASE("A scissor-only clip keeps strokes analytic", "[controls]") {
    using jewel::render::ShapePaint;

    // `clipToBounds()` 之类的矩形裁剪只收紧剪刀矩形，不该逼着场景构建器把描边展开成
    // 填充再求交：展开会把解析距离场的一次抗锯齿换成烘出来的贴图，而且每帧重做一遍。
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().clipToBounds(true).children(
            {ProgressRing() | jewel::properties::Value << 25.0f}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f});

    jewel::detail::SceneBuildOptions options;
    options.viewport = {100.0f, 100.0f};
    jewel::detail::SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*mounted, options);
    const auto& items = scene.items;
    REQUIRE(items.size() == 4);
    // 轨道与指示弧都还是描边，且都带着剪刀矩形。
    CHECK(items[0].paint == ShapePaint::Stroke);
    CHECK(items[3].paint == ShapePaint::Stroke);
    REQUIRE_FALSE(items[3].stroke.dash.pattern.empty());
    for (const jewel::render::ShapeItem& item : items) {
        CHECK(item.clip.has_value());
    }
}


TEST_CASE("A repeater builds one row per item and follows the collection", "[controls]") {
    using jewel::detail::Reconciler;

    Dispatcher dispatcher;
    Reconciler reconciler;

    jewel::ObservableCollection<std::string> items;
    items.add("甲");
    items.add("乙");
    items.add("丙");

    // 行带 key：插入与重排按 key 复用控件，没变的行不会被重建。
    const auto rows = [&items] {
        return jewel::itemsSource(items, [](const std::string& text, std::size_t) {
            return jewel::TextBlock(text) | jewel::properties::Key << text;
        });
    };
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(jewel::Repeat().source(rows()).spacing(4.0f))}), dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    auto* repeat = dynamic_cast<jewel::Repeat*>(root->children()[0].get());
    REQUIRE(repeat != nullptr);
    // 重复器的唯一子控件就是包着行的线性面板。
    REQUIRE(repeat->children().size() == 1);
    auto* panel = dynamic_cast<jewel::LinearPanel*>(repeat->children()[0].get());
    REQUIRE(panel != nullptr);
    CHECK(panel->axis() == jewel::StackAxis::Vertical);
    CHECK(panel->spacing() == 4.0f);
    REQUIRE(panel->children().size() == 3);
    const auto texts = [&panel] {
        std::vector<std::string> values;
        for (const Ref<Widget>& row : panel->children()) {
            auto* label = dynamic_cast<jewel::TextBlock*>(row.get());
            REQUIRE(label != nullptr);
            values.push_back(label->text());
        }
        return values;
    };
    CHECK(texts() == std::vector<std::string>{"甲", "乙", "丙"});

    // 集合变了只请求重复器自己重建：整棵树 pump 一趟，行数就跟上了。
    items.add("丁");
    CHECK(reconciler.pumpRebuilds(*root).changed());
    REQUIRE(panel->children().size() == 4);
    CHECK(texts() == std::vector<std::string>{"甲", "乙", "丙", "丁"});
    // 没有待重建的组件时这一趟什么都不做——窗口每出帧都会走它。
    CHECK_FALSE(reconciler.pumpRebuilds(*root).changed());

    // 插入到最前面：带 key 的行按 key 复用，"甲" 还是同一个控件，只是往后挪了一位。
    const Ref<Widget> first = panel->children()[0];
    items.insert(0, "零");
    CHECK(reconciler.pumpRebuilds(*root).changed());
    REQUIRE(panel->children().size() == 5);
    CHECK(panel->children()[0] != first);
    CHECK(panel->children()[1] == first);
    CHECK(texts() == std::vector<std::string>{"零", "甲", "乙", "丙", "丁"});

    // 删除与清空同样跟上。
    items.removeAt(0);
    CHECK(reconciler.pumpRebuilds(*root).changed());
    REQUIRE(panel->children().size() == 4);
    items.clear();
    CHECK(reconciler.pumpRebuilds(*root).changed());
    CHECK(panel->children().empty());

    // 换方向：容器从 `Column` 换成 `Row`，间距照样生效。
    repeat->axis(jewel::StackAxis::Horizontal).spacing(6.0f);
    CHECK(reconciler.pumpRebuilds(*root).changed());
    REQUIRE(repeat->children().size() == 1);
    auto* horizontal = dynamic_cast<jewel::LinearPanel*>(repeat->children()[0].get());
    REQUIRE(horizontal != nullptr);
    CHECK(horizontal->axis() == jewel::StackAxis::Horizontal);
    CHECK(horizontal->spacing() == 6.0f);

    // 同一份数据源的副本不会让行重建；重新声明数据源才会。行内容没变时重建不改动控件
    // 树（`changed()` 看不出区别），因此这里比重建版本号。
    const jewel::ItemsSource source = rows();
    const std::uint64_t beforeSource = repeat->buildVersion();
    repeat->source(source);
    CHECK(repeat->buildVersion() > beforeSource);
    CHECK(reconciler.pumpRebuilds(*root).changed() == false);
    const std::uint64_t settled = repeat->buildVersion();
    repeat->source(source);
    CHECK(repeat->buildVersion() == settled);
    repeat->source(rows());
    CHECK(repeat->buildVersion() > settled);

    // 断开数据源：行全部消失，只留下空容器。
    items.add("戊");
    reconciler.pumpRebuilds(*root);
    REQUIRE(repeat->children().size() == 1);
    REQUIRE(repeat->children()[0]->children().size() == 1);
    repeat->source(jewel::ItemsSource{});
    CHECK(reconciler.pumpRebuilds(*root).changed());
    REQUIRE(repeat->children().size() == 1);
    CHECK(repeat->children()[0]->children().empty());
}

TEST_CASE("A component lays out the subtree it built", "[controls]") {
    Dispatcher dispatcher;
    Ref<PageComponent> page(new PageComponent(dispatcher));
    Reconciler reconciler;

    // Nothing else would ever ask a directly hosted component to build, so its first
    // pass has to be pending by default.
    CHECK(page->rebuildRequested());
    reconciler.mountHosted(*page);
    CHECK_FALSE(page->rebuildRequested());
    REQUIRE(page->children().size() == 1);

    // And it has to measure/arrange like a content control, otherwise the subtree
    // stays at zero size and nothing renders.
    jewel::detail::measureWidget(*page, jewel::Size{400.0f, 300.0f});
    jewel::detail::arrangeWidget(*page, jewel::Rect{0.0f, 0.0f, 400.0f, 300.0f});
    CHECK(page->desiredSize().width > 0.0f);
    CHECK(page->desiredSize().height > 0.0f);
    CHECK(page->children()[0]->layoutBounds().width > 0.0f);
    CHECK(page->children()[0]->layoutBounds().height > 0.0f);
}

TEST_CASE("A button centers its label inside its padding", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Button> button(new Button(dispatcher));
    button->text("Save");

    // Records the button at one width and reports where its label landed.
    const auto labelX = [&button](float width) {
        jewel::detail::measureWidget(*button, jewel::Size{width, 100.0f});
        jewel::detail::arrangeWidget(*button, jewel::Rect{0.0f, 0.0f, width, 40.0f});
        jewel::PaintContext context{jewel::Size{width, 40.0f}};
        jewel::detail::paintWidget(*button, context);
        const jewel::DisplayList list = context.finish();
        for (std::size_t index = 0; index < list.size(); ++index) {
            if (list[index].kind == jewel::PaintCommandKind::Text) {
                return list[index].origin.x;
            }
        }
        return -1.0f;
    };

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Size hug =
        jewel::detail::measureWidget(*button, jewel::Size{kUnbounded, kUnbounded});
    REQUIRE(hug.width > 0.0f);

    // At its own width the label fills the content box, so it starts exactly at the
    // button's padding instead of at the surface edge.
    const float flush = labelX(hug.width);
    CHECK(flush > 0.0f);
    CHECK(flush < hug.width * 0.5f);

    // Extra width is split evenly: the label moves right by half of it, which is what
    // "centred" means and what a stretched button needs.
    const float centred = labelX(hug.width + 40.0f);
    CHECK(centred - flush == Catch::Approx(20.0f));

    // A label that does not fit is trimmed to the box and starts at the padding edge.
    const float squeezed = labelX(hug.width * 0.5f + 8.0f);
    CHECK(squeezed == Catch::Approx(flush));
}

TEST_CASE("A tooltip paints its own container, shadow and text", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 提示条的外观归设计包：控件只给文字，容器、阴影与字色都由 `TooltipVisual` 画。
    // 因此这里检查的重点不是"画得对不对"，而是"包真的接管了这三样"。
    Dispatcher dispatcher;
    Ref<Tooltip> tooltip(new Tooltip(dispatcher));
    tooltip->text("提示文字");

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Size hug =
        jewel::detail::measureWidget(*tooltip, jewel::Size{kUnbounded, kUnbounded});
    REQUIRE(hug.width > 0.0f);
    REQUIRE(hug.height > 0.0f);

    jewel::detail::arrangeWidget(*tooltip, jewel::Rect{0.0f, 0.0f, hug.width, hug.height});
    jewel::PaintContext context{jewel::Size{hug.width, hug.height}};
    jewel::detail::paintWidget(*tooltip, context);
    const jewel::DisplayList list = context.finish();

    bool shadow = false;
    bool surface = false;
    bool label = false;
    jewel::Rect card;
    for (std::size_t index = 0; index < list.size(); ++index) {
        switch (list[index].kind) {
        case jewel::PaintCommandKind::Shadow:
            shadow = true;
            break;
        case jewel::PaintCommandKind::Shape:
            surface = true;
            card = list[index].shape.bounds();
            break;
        case jewel::PaintCommandKind::Text:
            label = true;
            // 文字必须落在容器里面：容器的四周是留给阴影的留白。
            CHECK(list[index].origin.x > 0.0f);
            CHECK(list[index].origin.y > 0.0f);
            break;
        default:
            break;
        }
    }
    CHECK(shadow);
    CHECK(surface);
    CHECK(label);

    // 留白必须自报家门：窗口按 `hug` 定尺寸，浮层摆放时靠 `visualInset()` 把它扣掉，
    // 卡片本体才会正好落在锚点下方。两个数一旦对不上，提示条就会整整偏出一圈。
    const jewel::Thickness inset = tooltip->visualInset();
    CHECK(inset.left > 0.0f);
    CHECK(inset.left == Catch::Approx(inset.top));
    CHECK(inset.left == Catch::Approx(inset.right));
    CHECK(inset.left == Catch::Approx(inset.bottom));
    CHECK(card == (jewel::Rect{inset.left, inset.top, hug.width - 2.0f * inset.left,
                               hug.height - 2.0f * inset.top}));

    // MD3 的 plain tooltip 是"8 DIP 左右内边距 + body-small（12/16）"：单行因此 24 DIP 高。
    CHECK(card.height == Catch::Approx(24.0f));
}

TEST_CASE("A tooltip wraps at sixty characters and no sooner", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // PC 惯例：提示条按内容长，一句话就是一行。折行点是一条"一句话"的上限——MD3 包取
    // 60 个汉字宽（60 × body-small 的字号），只有超长句子才会折成两行。
    Dispatcher dispatcher;
    Ref<Tooltip> shortTip(new Tooltip(dispatcher));
    shortTip->text("短提示");

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = shortTip->visualInset();
    const jewel::Size shortSize =
        jewel::detail::measureWidget(*shortTip, jewel::Size{kUnbounded, kUnbounded});
    // 短句就是一行，高度是 24 DIP（16 行高 + 8 内边距）。
    CHECK(shortSize.height == Catch::Approx(24.0f + 2.0f * inset.top));
    CHECK(shortSize.width < 200.0f);

    Ref<Tooltip> longTip(new Tooltip(dispatcher));
    longTip->text("这是一段很长的提示文字，用来验证提示条会在六十个汉字的宽度处折行，"
                  "而不是一路排到屏幕边缘去，也不是被一个移动端尺码卡成定宽的小盒子");
    const jewel::Size longSize =
        jewel::detail::measureWidget(*longTip, jewel::Size{kUnbounded, kUnbounded});
    // 上限是 60 个汉字 × 12 DIP 的字号，再加上左右内边距与阴影留白。
    const float cap = 60.0f * 12.0f + 2.0f * 8.0f + 2.0f * inset.left;
    CHECK(longSize.width <= Catch::Approx(cap));
    CHECK(longSize.width > cap - 24.0f);
    CHECK(longSize.height > shortSize.height);

    // 可用宽度比上限还窄时（贴着屏幕边缘），收在可用宽度里，不会跑出工作区。
    const jewel::Size squeezed =
        jewel::detail::measureWidget(*longTip, jewel::Size{300.0f, kUnbounded});
    CHECK(squeezed.width == Catch::Approx(300.0f));
}

TEST_CASE("A menu retains its viewport on reconciliation", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Menu menu(dispatcher);
    auto item = menuItem(dispatcher, "Copy");
    menu.items({item});
    REQUIRE(menu.children().size() == 1);
    const auto viewport = menu.children().front();
    CHECK(Element(menu).children().empty());
    reconciler.reconcile(Element(Menu()), menu);
    REQUIRE(menu.children().size() == 1);
    CHECK(menu.children().front().get() == viewport.get());
    CHECK(item->parent() == viewport.get());
}

TEST_CASE("A menu highlights, activates and cancels from the keyboard", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 菜单只负责"哪一行是高亮"与"用户选了谁"：出现、消失、Esc 收起浮层这些弹出语义归
    // `Popup`。因此这里既查键盘漫游（跳过分隔线与禁用行），也查它上报的下标。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    std::size_t activated = Menu::kNoEntry;
    bool dismissed = false;
    Ref<MenuItem> copy = menuItem(dispatcher, "复制");
    copy->shortcut("Ctrl+C");
    Ref<MenuItem> paste = menuItem(dispatcher, "粘贴");
    paste->shortcut("Ctrl+V");
    paste->mark(jewel::MenuMark::Check);
    Ref<MenuItem> remove = menuItem(dispatcher, "删除");
    remove->enabled(false);
    menu->items({copy, menuSeparator(dispatcher), paste, remove, menuItem(dispatcher, "属性")});
    menu->onActivate([&activated](std::size_t index) { activated = index; });
    menu->onDismiss([&dismissed] { dismissed = true; });

    // 行槽由设计包决定（M3 竖向菜单普通行槽 48 DIP、分组标题 32 DIP、分隔槽 8 DIP），
    // 控件只把测量结果交出去：5 行里 4 个普通行、1 条分隔槽，加上容器内边距与阴影留白。
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = menu->visualInset();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    CHECK(size.height == Catch::Approx(4.0f * 48.0f + 8.0f + 4.0f + 2.0f * inset.top));
    CHECK(size.width >= 112.0f + 2.0f * inset.left);
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});

    // 画出来的东西：容器 + 选中行药丸 + 每行文字 + 分隔线 + 对勾。
    jewel::PaintContext context{size};
    jewel::detail::paintWidget(*menu, context);
    const jewel::DisplayList list = context.finish();
    std::size_t shapes = 0;
    std::size_t texts = 0;
    bool shadow = false;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Shadow) {
            shadow = true;
        } else if (list[index].kind == jewel::PaintCommandKind::Shape) {
            ++shapes;
        } else if (list[index].kind == jewel::PaintCommandKind::Text) {
            ++texts;
        }
    }
    CHECK(shadow);
    // 容器 + 选中行容器 + 分隔线 + 对勾（路径描边，不是文字）。
    CHECK(shapes == 4);
    // 4 行文字 + 2 条快捷键。
    CHECK(texts == 6);

    // 键盘：嵌进路由器才有焦点；第一下 Down 落到第一行，再一下跳过分隔线。
    InputRouter router(*menu);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 0);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 2);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    // 第 3 行禁用，因此直接跳到第 4 行。
    CHECK(menu->highlighted() == 4);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    CHECK(activated == 4);

    // 关闭这一路：Esc 交给宿主，菜单自己不管浮层。
    router.keyDown(jewel::KeyCode::Escape, jewel::Modifier::None, false);
    CHECK(dismissed);

    // 指针直接点在第二行（数据下标 2，跳过上面的分隔线）上：按下即激活。
    activated = Menu::kNoEntry;
    const jewel::Point point{inset.left + 20.0f,
                             inset.top + 2.0f + 48.0f + 8.0f + 24.0f};
    router.pointerDown(point);
    CHECK(activated == 2);

    // 打字跳转：直接敲"属"落到最后一行，再 Enter 就激活它。文本输入只送给焦点控件，
    // 前面那次按下把焦点清掉了，这里先把它交回菜单（真实路径由浮层在打开时给）。
    activated = Menu::kNoEntry;
    REQUIRE(router.focus().focus(*menu));
    router.textInput("属");
    CHECK(menu->highlighted() == 4);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    CHECK(activated == 4);

    // 敲一个谁都不开头的字：高亮不动。
    const std::size_t before = menu->highlighted();
    router.textInput("z");
    CHECK(menu->highlighted() == before);

    // 高亮行必须真的画出来：容器 + 选中行容器 + 分隔线 + 对勾 + 焦点行状态层 + 焦点环
    // = 6 个形状。
    jewel::PaintContext highlightContext{size};
    jewel::detail::paintWidget(*menu, highlightContext);
    const jewel::DisplayList highlighted = highlightContext.finish();
    std::size_t shapeCount = 0;
    for (std::size_t index = 0; index < highlighted.size(); ++index) {
        if (highlighted[index].kind == jewel::PaintCommandKind::Shape) {
            ++shapeCount;
        }
    }
    CHECK(shapeCount == 6);
    CHECK(menu->highlighted() != Menu::kNoEntry);
}

TEST_CASE("A menu gives its current row real roving focus", "[controls]") {
    // 每一行都是真正的控件：菜单只有一个 Tab 停靠点，当前行持有真实键盘焦点；方向键移动
    // 当前行时焦点逐行转移，禁用行与分组标题始终不是焦点目标。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> first = menuItem(dispatcher, "复制");
    Ref<MenuItem> disabled = menuItem(dispatcher, "删除");
    disabled->enabled(false);
    Ref<MenuItem> heading = menuHeading(dispatcher, "视图");
    Ref<MenuItem> last = menuItem(dispatcher, "属性");
    std::vector<int> activated;
    first->command(jewel::Command([&activated] { activated.push_back(0); }));
    last->command(jewel::Command([&activated] { activated.push_back(3); }));
    menu->items({first, disabled, heading, last});
    menu->initialHighlight(3);

    InputRouter router(*menu);
    // 菜单本身拿到焦点（浮层打开时的路径）：焦点立刻交给初始行。
    REQUIRE(router.focus().focus(*menu));
    CHECK(menu->itemCount() == 4);
    CHECK(menu->itemAt(0) == first.get());
    CHECK(menu->highlighted() == 3);
    CHECK(router.focus().focused() == last.get());
    CHECK(last->isFocused());
    CHECK_FALSE(first->isFocused());
    CHECK(last->isFocusable());
    CHECK_FALSE(first->isFocusable());
    CHECK_FALSE(disabled->isFocusable());
    CHECK_FALSE(heading->isFocusable());

    // 方向键移动当前行：焦点跟着走，并跳过禁用行与标题。
    router.keyDown(jewel::KeyCode::Up, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 0);
    CHECK(router.focus().focused() == first.get());
    CHECK(first->isFocused());
    CHECK_FALSE(last->isFocused());
    CHECK(first->isFocusable());
    CHECK_FALSE(last->isFocusable());

    // 焦点在菜单项上时，Enter 由冒泡到菜单的键盘处理激活当前项并执行它的命令。
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    REQUIRE(activated.size() == 1);
    CHECK(activated[0] == 0);
}

TEST_CASE("Mouse hover does not show a focus ring or steal keyboard focus", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 菜单打开后真实焦点仍按 roving focus 落在当前行，但焦点环只在键盘操作后显示；
    // 鼠标悬停只换高亮行与悬停状态层，不移动真实焦点，也不画焦点环。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> first = menuItem(dispatcher, "复制");
    Ref<MenuItem> second = menuItem(dispatcher, "粘贴");
    menu->items({first, second});

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = menu->visualInset();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    const auto ringCount = [&menu, &size]() {
        jewel::PaintContext context{size};
        jewel::detail::paintWidget(*menu, context);
        const jewel::DisplayList list = context.finish();
        std::size_t rings = 0;
        for (std::size_t index = 0; index < list.size(); ++index) {
            const jewel::PaintCommand& command = list[index];
            if (command.kind == jewel::PaintCommandKind::Shape && command.stroked &&
                command.stroke.width == Catch::Approx(3.0f)) {
                ++rings;
            }
        }
        return rings;
    };
    const auto hoveredStateCorners = [&menu, &size]() {
        jewel::PaintContext context{size};
        jewel::detail::paintWidget(*menu, context);
        const jewel::DisplayList list = context.finish();
        for (std::size_t index = 0; index < list.size(); ++index) {
            const jewel::PaintCommand& command = list[index];
            if (command.kind != jewel::PaintCommandKind::Shape || command.stroked) {
                continue;
            }
            const jewel::detail::ShapeDescription shape =
                jewel::detail::describeShape(command.shape);
            if (shape.localBounds.height == Catch::Approx(44.0f)) {
                return shape.radii;
            }
        }
        return CornerRadii{};
    };

    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    CHECK(menu->highlighted() == 0);
    CHECK(router.focus().focused() == first.get());
    CHECK_FALSE(first->isFocusVisible());
    CHECK(ringCount() == 0);

    // 键盘操作立刻获得焦点环，真实焦点随当前行转移。
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 1);
    CHECK(router.focus().focused() == second.get());
    CHECK(second->isFocusVisible());
    CHECK(ringCount() == 1);

    // 鼠标悬停到第一行：高亮跟着鼠标，但真实焦点留在第二行，焦点环隐藏。
    router.pointerMove(jewel::Point{inset.left + 20.0f, inset.top + 2.0f + 24.0f});
    CHECK(menu->highlighted() == 0);
    CHECK(router.focus().focused() == second.get());
    CHECK_FALSE(first->isFocusVisible());
    CHECK(ringCount() == 0);
    // 状态层内角用小圆角 8 DIP；整列首行靠外侧的上两角同心放大到 12 DIP。
    const CornerRadii hoveredCorners = hoveredStateCorners();
    CHECK(hoveredCorners.topLeft == Catch::Approx(12.0f));
    CHECK(hoveredCorners.topRight == Catch::Approx(12.0f));
    CHECK(hoveredCorners.bottomRight == Catch::Approx(8.0f));
    CHECK(hoveredCorners.bottomLeft == Catch::Approx(8.0f));

    // 再次键盘操作（Home 落到当前高亮的第一行）才重新出现焦点环。
    router.keyDown(jewel::KeyCode::Home, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 0);
    CHECK(router.focus().focused() == first.get());
    CHECK(first->isFocusVisible());
    CHECK(ringCount() == 1);
}

TEST_CASE("A submenu row expands instead of activating", "[controls]") {
    // 有下一级的行不是叶子：激活它只展开，菜单的选择落在叶子行上。键盘与指针走同一条
    // 规则——`Right` 更是只表达"进下一级"，不该被当成选中。
    Dispatcher dispatcher;
    Ref<Menu> submenu(new Menu(dispatcher));
    submenu->items({menuItem(dispatcher, "列表"), menuItem(dispatcher, "网格")});
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> viewItem = menuItem(dispatcher, "视图");
    viewItem->submenu(jewel::Ref<jewel::Widget>(submenu));
    menu->items({viewItem, menuItem(dispatcher, "属性")});
    REQUIRE(menu->items()[0]->submenu().get() == submenu.get());

    std::vector<std::size_t> activated;
    menu->onActivate([&activated](std::size_t index) { activated.push_back(index); });

    InputRouter router(*menu);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    REQUIRE(menu->highlighted() == 0);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    CHECK(activated.empty());
    router.keyDown(jewel::KeyCode::Right, jewel::Modifier::None, false);
    CHECK(activated.empty());

    // 叶子行照旧激活。
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    REQUIRE(menu->highlighted() == 1);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    REQUIRE(activated.size() == 1);
    CHECK(activated.back() == 1);

    // 指针点在有下一级的行上同样只展开。
    const jewel::Thickness inset = menu->visualInset();
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    router.pointerDown(jewel::Point{inset.left + 20.0f, inset.top + 2.0f + 24.0f});
    CHECK(activated.size() == 1);
}

TEST_CASE("A group heading is skipped by the keyboard and never activates", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 分组标题只是把一列菜单项分段的一行字：不是可点的行。键盘漫游、打字跳转、指针命中
    // 与激活都跳过它，高亮因此永远停不在标题上。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    std::vector<std::size_t> activated;
    menu->items({
        menuHeading(dispatcher, "编辑"),
        menuItem(dispatcher, "复制"),
        menuItem(dispatcher, "粘贴"),
        menuHeading(dispatcher, "视图"),
        menuItem(dispatcher, "属性"),
    });
    menu->onActivate([&activated](std::size_t index) { activated.push_back(index); });

    // 尺寸：3 个普通行 × 48 + 2 个标题 × 32 + 容器上下各 2 内边距（外加阴影留白）。
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = menu->visualInset();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    CHECK(size.height == Catch::Approx(3.0f * 48.0f + 2.0f * 32.0f + 4.0f + 2.0f * inset.top));
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});

    // 键盘：拿到焦点（菜单刚打开）时当前行落在标题之下的"复制"（下标 1），往上走到头
    // 也不在标题上停。
    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    CHECK(menu->highlighted() == 1);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 2);
    // "粘贴"再往下的那一行是标题：跳过它落到"属性"。
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 4);
    router.keyDown(jewel::KeyCode::Up, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 2);
    router.keyDown(jewel::KeyCode::Home, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 1);
    router.keyDown(jewel::KeyCode::End, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 4);

    // 打字跳转：标题的"编"不是匹配项，高亮不动。
    router.textInput("编");
    CHECK(menu->highlighted() == 4);

    // 指针点在标题上（第一行，容器顶 + 2 + 16）什么都不发生。
    router.pointerDown(jewel::Point{inset.left + 20.0f, inset.top + 2.0f + 16.0f});
    CHECK(activated.empty());
    CHECK(menu->highlighted() == 4);

    // 点在标题之下的"复制"（容器顶 + 2 + 32 + 24）照常激活。
    router.pointerDown(jewel::Point{inset.left + 20.0f, inset.top + 2.0f + 32.0f + 24.0f});
    REQUIRE(activated.size() == 1);
    CHECK(activated.back() == 1);
}

TEST_CASE("A menu gap splits the card into separate group containers", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 官方 M3 竖向菜单的 gap 变体：组间留 2 DIP，每组是一张独立的圆角容器。Gap 行是
    // 不可见的组边界标记，既参与布局也不可聚焦；它占据的 6 DIP 包含前组底部内边距 2、
    // 组间间隙 2 与后组顶部内边距 2。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> first = menuItem(dispatcher, "复制");
    Ref<MenuItem> second = menuItem(dispatcher, "粘贴");
    Ref<MenuItem> third = menuItem(dispatcher, "显示网格");
    Ref<MenuItem> fourth = menuItem(dispatcher, "属性");
    menu->items({first, second, menuGap(dispatcher), third, fourth});

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = menu->visualInset();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    CHECK(size.height == Catch::Approx(4.0f * 48.0f + 6.0f + 4.0f + 2.0f * inset.top));
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});

    jewel::PaintContext context{size};
    jewel::detail::paintWidget(*menu, context);
    const jewel::DisplayList list = context.finish();
    std::vector<jewel::Rect> cards;
    std::vector<CornerRadii> cardCorners;
    std::size_t texts = 0;
    std::size_t shadows = 0;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Shape) {
            cards.push_back(list[index].shape.bounds());
            cardCorners.push_back(jewel::detail::describeShape(list[index].shape).radii);
        } else if (list[index].kind == jewel::PaintCommandKind::Text) {
            ++texts;
        } else if (list[index].kind == jewel::PaintCommandKind::Shadow) {
            ++shadows;
        }
    }
    REQUIRE(cards.size() == 2);
    CHECK(cards[0].height == Catch::Approx(2.0f * 48.0f + 4.0f));
    CHECK(cards[1].height == Catch::Approx(2.0f * 48.0f + 4.0f));
    CHECK(cards[0].y == Catch::Approx(inset.top));
    CHECK(cards[1].y == Catch::Approx(cards[0].y + cards[0].height + 2.0f));
    // 首组上外角 16、朝 Gap 的下内角 12；末组朝 Gap 的上内角 12、下外角 16。
    CHECK(cardCorners[0].topLeft == Catch::Approx(16.0f));
    CHECK(cardCorners[0].topRight == Catch::Approx(16.0f));
    CHECK(cardCorners[0].bottomRight == Catch::Approx(12.0f));
    CHECK(cardCorners[0].bottomLeft == Catch::Approx(12.0f));
    CHECK(cardCorners[1].topLeft == Catch::Approx(12.0f));
    CHECK(cardCorners[1].topRight == Catch::Approx(12.0f));
    CHECK(cardCorners[1].bottomRight == Catch::Approx(16.0f));
    CHECK(cardCorners[1].bottomLeft == Catch::Approx(16.0f));
    CHECK(texts == 4);
    CHECK(shadows > 0);

    // Gap 不参与键盘漫游：第二行按 Down 直接落到第二组的第一行。
    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    CHECK(menu->highlighted() == 0);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 1);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 3);
}

TEST_CASE("An Everyday menu gap leaves a clear separation between group cards",
          "[controls]") {
    JEWEL_SKIP_UNLESS_EVERYDAY();
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> first = menuItem(dispatcher, "复制");
    Ref<MenuItem> second = menuItem(dispatcher, "粘贴");
    Ref<MenuItem> third = menuItem(dispatcher, "显示网格");
    Ref<MenuItem> fourth = menuItem(dispatcher, "属性");
    menu->items({first, second, menuGap(dispatcher), third, fourth});

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = menu->visualInset();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    CHECK(size.height ==
          Catch::Approx(4.0f * 32.0f + 10.0f + 2.0f * 4.0f + 2.0f * inset.top));
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});

    jewel::PaintContext context{size};
    jewel::detail::paintWidget(*menu, context);
    const jewel::DisplayList list = context.finish();
    std::vector<jewel::Rect> cards;
    std::size_t shadows = 0;
    std::size_t lastShadow = 0;
    std::size_t firstCard = std::numeric_limits<std::size_t>::max();
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Shadow) {
            ++shadows;
            lastShadow = index;
        }
        if (list[index].kind == jewel::PaintCommandKind::Shape && !list[index].stroked &&
            !list[index].shape.isEmpty()) {
            firstCard = (std::min)(firstCard, index);
            cards.push_back(list[index].shape.bounds());
        }
    }
    REQUIRE(cards.size() == 2);
    CHECK(cards[0].height == Catch::Approx(2.0f * 32.0f + 2.0f * 4.0f));
    CHECK(cards[1].height == Catch::Approx(2.0f * 32.0f + 2.0f * 4.0f));
    CHECK(cards[0].y == Catch::Approx(inset.top));
    CHECK(cards[1].y == Catch::Approx(cards[0].y + cards[0].height + 2.0f));
    CHECK(cards[1].y - (cards[0].y + cards[0].height) == Catch::Approx(2.0f));
    REQUIRE(shadows > 0);
    CHECK(lastShadow < firstCard);
}

TEST_CASE("A menu container animates its outer corners when a submenu opens", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::anim::AnimationScheduler scheduler;
    MenuVisualHost host(&scheduler);
    std::unique_ptr<jewel::style::MenuVisual> visual = jewel::style::createMenuVisual(host);
    const jewel::Theme theme = jewel::Theme::light();
    const jewel::Rect bounds{0.0f, 0.0f, 180.0f, 142.0f};
    const std::vector<jewel::Rect> groups{jewel::Rect{10.0f, 10.0f, 160.0f, 60.0f},
                                          jewel::Rect{10.0f, 72.0f, 160.0f, 60.0f}};

    const auto makeView = [&](bool active) {
        return jewel::style::MenuView{theme,
                                      bounds,
                                      jewel::Size{160.0f, 120.0f},
                                      std::span<const jewel::Rect>(groups),
                                      active,
                                      1.0f};
    };
    const auto corners = [&](bool active) {
        jewel::PaintContext context{jewel::Size{bounds.width, bounds.height}};
        visual->paint(context, makeView(active));
        const jewel::DisplayList list = context.finish();
        std::vector<CornerRadii> cards;
        for (std::size_t index = 0; index < list.size(); ++index) {
            if (list[index].kind == jewel::PaintCommandKind::Shape) {
                cards.push_back(jewel::detail::describeShape(list[index].shape).radii);
            }
        }
        return cards;
    };

    const std::vector<CornerRadii> active = corners(true);
    REQUIRE(active.size() == 2);
    CHECK(active[0].topLeft == Catch::Approx(16.0f));
    CHECK(active[0].bottomRight == Catch::Approx(12.0f));
    CHECK(active[1].bottomRight == Catch::Approx(16.0f));
    CHECK(active[1].topLeft == Catch::Approx(12.0f));

    // 打开子菜单：父菜单外角从 16 DIP 开始平滑回落到 12 DIP，而不是瞬间跳变。
    visual->stateChanged(makeView(false));
    const std::vector<CornerRadii> immediate = corners(false);
    CHECK(immediate[0].topLeft == Catch::Approx(16.0f));
    CHECK(immediate[1].bottomRight == Catch::Approx(16.0f));
    CHECK(immediate[0].bottomRight == Catch::Approx(12.0f));
    CHECK(immediate[1].topLeft == Catch::Approx(12.0f));

    scheduler.advance(std::chrono::milliseconds(60));
    const std::vector<CornerRadii> middle = corners(false);
    CHECK(middle[0].topLeft < 16.0f);
    CHECK(middle[0].topLeft > 12.0f);
    CHECK(middle[1].bottomRight == Catch::Approx(middle[0].topLeft));
    CHECK(middle[0].bottomRight == Catch::Approx(12.0f));
    CHECK(middle[1].topLeft == Catch::Approx(12.0f));

    scheduler.advance(std::chrono::milliseconds(500));
    const std::vector<CornerRadii> collapsed = corners(false);
    CHECK(collapsed[0].topLeft == Catch::Approx(12.0f));
    CHECK(collapsed[1].bottomRight == Catch::Approx(12.0f));

    // 关闭子菜单：反向从 12 DIP 平滑展开回 16 DIP。
    visual->stateChanged(makeView(true));
    CHECK(corners(true)[0].topLeft == Catch::Approx(12.0f));
    scheduler.advance(std::chrono::milliseconds(60));
    const std::vector<CornerRadii> reopening = corners(true);
    CHECK(reopening[0].topLeft > 12.0f);
    CHECK(reopening[0].topLeft < 16.0f);
    scheduler.advance(std::chrono::milliseconds(500));
    CHECK(corners(true)[0].topLeft == Catch::Approx(16.0f));
    CHECK(corners(true)[1].bottomRight == Catch::Approx(16.0f));
}

TEST_CASE("A row's command runs when that row is activated", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 每一行能做什么写在行自己的 `command` 上：选中叶子行先跑命令、再上报下标。禁用行走
    // 不到、分组标题走不到、有下一级的行只展开也不跑——菜单因此不是纯外观。
    Dispatcher dispatcher;
    Ref<Menu> submenu(new Menu(dispatcher));
    submenu->items({menuItem(dispatcher, "列表")});

    std::vector<std::string> events;
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> heading = menuHeading(dispatcher, "编辑");
    heading->command(jewel::Command([&events] { events.push_back("heading"); }));
    Ref<MenuItem> copy = menuItem(dispatcher, "复制");
    copy->command(jewel::Command([&events] { events.push_back("copy"); }));
    Ref<MenuItem> remove = menuItem(dispatcher, "删除");
    remove->enabled(false);
    remove->command(jewel::Command([&events] { events.push_back("delete"); }));
    Ref<MenuItem> view = menuItem(dispatcher, "视图");
    view->submenu(jewel::Ref<jewel::Widget>(submenu));
    view->command(jewel::Command([&events] { events.push_back("view"); }));
    Ref<MenuItem> info = menuItem(dispatcher, "属性");
    info->command(jewel::Command([&events] { events.push_back("info"); }));
    menu->items({heading, copy, remove, view, info});
    menu->onActivate([&events](std::size_t index) {
        events.push_back("activate " + std::to_string(index));
    });

    InputRouter router(*menu);
    REQUIRE(router.focus().focus(*menu));
    // 当前行落在标题之下的"复制"（下标 1）：Enter 先跑它的命令，再上报下标。
    REQUIRE(menu->highlighted() == 1);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    REQUIRE(events.size() == 2);
    CHECK(events[0] == "copy");
    CHECK(events[1] == "activate 1");

    // 往下越过禁用的"删除"先落到带下一级的"视图"，再落到"属性"：命令与下标同样按
    // 这个顺序来。
    events.clear();
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    REQUIRE(menu->highlighted() == 3);
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    REQUIRE(menu->highlighted() == 4);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    REQUIRE(events.size() == 2);
    CHECK(events[0] == "info");
    CHECK(events[1] == "activate 4");

    // 指针点带下一级的"视图"（标题 32 + 复制 48 + 删除 48 之后那一行）：只展开，不跑命令。
    events.clear();
    const jewel::Thickness inset = menu->visualInset();
    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    router.pointerDown(jewel::Point{inset.left + 20.0f,
                                    inset.top + 2.0f + 32.0f + 48.0f + 48.0f + 24.0f});
    CHECK(events.empty());

    // 命令里改写菜单项（勾选态跟着状态走，正是画廊视图菜单的写法）：激活照常收尾，
    // 不回读已经被换掉的旧行。
    events.clear();
    Ref<MenuItem> grid = menuItem(dispatcher, "显示网格");
    // 命令里改写菜单项：用当前菜单指针替换整列，旧行随即被换掉。
    grid->command(jewel::Command([&menu, &events, &dispatcher] {
        events.push_back("toggle");
        Ref<MenuItem> next = menuItem(dispatcher, "显示网格");
        next->mark(jewel::MenuMark::Check);
        next->command(jewel::Command([&events] { events.push_back("again"); }));
        menu->items({next});
    }));
    menu->items({grid});
    REQUIRE(router.focus().focus(*menu));
    REQUIRE(menu->highlighted() == 0);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    REQUIRE(events.size() == 2);
    CHECK(events[0] == "toggle");
    CHECK(events[1] == "activate 0");
    CHECK(menu->items()[0]->mark() == jewel::MenuMark::Check);
    // 换过之后的新行照样能激活。
    events.clear();
    router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    REQUIRE(menu->highlighted() == 0);
    router.keyDown(jewel::KeyCode::Enter, jewel::Modifier::None, false);
    REQUIRE(events.size() == 2);
    CHECK(events[0] == "again");
    CHECK(events[1] == "activate 0");
}

TEST_CASE("A menu draws a leading icon unless the row carries a mark", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 行首只有一条槽：标记是**状态**、图标是**装饰**，一行两样都有时画标记。图标本身是
    // SVG 的路径（`currentColor` 由包按行的文字色解析），不是图片资源、也不是字符。
    Dispatcher dispatcher;
    const jewel::SvgDocument icon = iconDocument();
    Ref<Menu> menu(new Menu(dispatcher));
    Ref<MenuItem> copy = menuItem(dispatcher, "复制这一整段文字");
    copy->icon(icon);
    Ref<MenuItem> paste = menuItem(dispatcher, "粘贴");
    paste->mark(jewel::MenuMark::Check);
    paste->icon(icon);
    menu->items({copy, paste, menuItem(dispatcher, "属性")});

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Size size =
        jewel::detail::measureWidget(*menu, jewel::Size{kUnbounded, kUnbounded});
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    jewel::PaintContext context{size};
    jewel::detail::paintWidget(*menu, context);
    const jewel::DisplayList list = context.finish();
    std::size_t shapes = 0;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Shape) {
            ++shapes;
        }
    }
    // 容器 + 选中行容器 + 第一行的图标（一条填充路径）+ 第二行的对勾（描边）＝ 4；
    // 第三行两样都没有。
    CHECK(shapes == 4);

    // 行首槽按图标的宽度留：同样的文字，有图标的菜单比没图标的宽。
    Ref<Menu> plain(new Menu(dispatcher));
    plain->items({menuItem(dispatcher, "复制这一整段文字"), menuItem(dispatcher, "粘贴"),
                  menuItem(dispatcher, "属性")});
    const jewel::Size plainSize =
        jewel::detail::measureWidget(*plain, jewel::Size{kUnbounded, kUnbounded});
    CHECK(size.width > plainSize.width);
}

TEST_CASE("A menu item lays out supporting text, badge and trailing icon", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 官方竖向菜单 Anatomy 的其余槽：supporting text 是标签下的第二行（BodySmall），
    // 徽标是 16 DIP 的大徽标，行尾图标占 20 DIP 槽；它们都留在 44 DIP 的行形状里，
    // 不把行槽从 48 DIP 撑高。
    Dispatcher dispatcher;
    const jewel::SvgDocument icon = iconDocument();
    Ref<Menu> plain(new Menu(dispatcher));
    Ref<MenuItem> plainItem = menuItem(dispatcher, "收件箱");
    plain->items({plainItem});

    Ref<Menu> rich(new Menu(dispatcher));
    Ref<MenuItem> item = menuItem(dispatcher, "收件箱");
    item->supportingText("12 封未读消息");
    item->badge("New");
    item->shortcut("Ctrl+I");
    item->trailingIcon(icon);
    rich->items({item});

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Thickness inset = rich->visualInset();
    const jewel::Size plainSize =
        jewel::detail::measureWidget(*plain, jewel::Size{kUnbounded, kUnbounded});
    const jewel::Size richSize =
        jewel::detail::measureWidget(*rich, jewel::Size{kUnbounded, kUnbounded});
    CHECK(richSize.height == Catch::Approx(48.0f + 4.0f + 2.0f * inset.top));
    CHECK(richSize.width > plainSize.width);

    jewel::detail::arrangeWidget(*rich, jewel::Rect{0.0f, 0.0f, richSize.width, richSize.height});
    jewel::PaintContext context{richSize};
    jewel::detail::paintWidget(*rich, context);
    const jewel::DisplayList list = context.finish();
    std::size_t shapes = 0;
    std::size_t texts = 0;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Shape) {
            ++shapes;
        } else if (list[index].kind == jewel::PaintCommandKind::Text) {
            ++texts;
        }
    }
    // 容器 + 徽标药丸 + 行尾图标（一条填充路径）＝ 3；标签、辅助文本、徽标文字、
    // 快捷键共 4 条文本。
    CHECK(shapes == 3);
    CHECK(texts == 4);
}

TEST_CASE("A row with a submenu keeps room for its chevron", "[controls]") {
    // 行尾的箭头是画出来的（与对勾一样是描边路径），并且要占一条槽：不占的话长标签会
    // 顶到箭头上，快捷键也会跟它叠在一起。
    Dispatcher dispatcher;
    Ref<Menu> submenu(new Menu(dispatcher));
    submenu->items({menuItem(dispatcher, "列表")});

    Ref<Menu> withSubmenu(new Menu(dispatcher));
    Ref<MenuItem> view = menuItem(dispatcher, "显示网格与标尺");
    view->shortcut("Ctrl+G");
    view->submenu(jewel::Ref<jewel::Widget>(submenu));
    withSubmenu->items({view});
    Ref<Menu> plain(new Menu(dispatcher));
    Ref<MenuItem> plainView = menuItem(dispatcher, "显示网格与标尺");
    plainView->shortcut("Ctrl+G");
    plain->items({plainView});

    constexpr float kUnbounded = std::numeric_limits<float>::infinity();
    const jewel::Size wide =
        jewel::detail::measureWidget(*withSubmenu, jewel::Size{kUnbounded, kUnbounded});
    const jewel::Size narrow =
        jewel::detail::measureWidget(*plain, jewel::Size{kUnbounded, kUnbounded});
    CHECK(wide.width > narrow.width);

    jewel::detail::arrangeWidget(*withSubmenu, jewel::Rect{0.0f, 0.0f, wide.width, wide.height});
    jewel::PaintContext context{wide};
    jewel::detail::paintWidget(*withSubmenu, context);
    const jewel::DisplayList list = context.finish();
    std::size_t shapes = 0;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Shape) {
            ++shapes;
        }
    }
    // 容器 + 箭头：箭头是形状，不是字符。
    CHECK(shapes == 2);
}

TEST_CASE("A flyout attached to a button survives the element snapshot", "[controls]") {
    // 浮层内容与提示文字都得是属性：元素快照只带属性，普通成员重建一次就丢了。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    menu->items({menuItem(dispatcher, "属性"), menuItem(dispatcher, "网格")});

    Element withTooltip = Element(Button("悬停").tooltip("点我"));
    Element withFlyout = Element(Button("菜单")
                                     .flyout(menu)
                                     .flyoutPlacement(jewel::PopupPlacement::Right)
                                     .contextMenu(menu));

    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(Column().children({withTooltip, withFlyout}), dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 2);
    CHECK(root->children()[0]->tooltip() == "点我");
    CHECK(root->children()[1]->flyout().get() == menu.get());
    CHECK(root->children()[1]->flyoutPlacement() == jewel::PopupPlacement::Right);
    CHECK(root->children()[1]->contextMenu().get() == menu.get());
    CHECK(root->children()[1]->tooltip().empty());
}

TEST_CASE("A button reaches the flyout hook from pointer and keyboard alike", "[controls]") {
    // 开关浮层的动作挂在 `onActivated()` 上：指针点与键盘激活必须是同一个出口，
    // 否则会出现"鼠标能点开、空格没反应"。
    class Probe final : public Button {
    public:
        using Button::Button;

        int activations = 0;

    protected:
        void onActivated() override {
            ++activations;
            Button::onActivated();
        }
    };

    Probe button("菜单");
    button.performClick();
    CHECK(button.activations == 1);

    const auto sendKey = [&button](jewel::KeyCode code) {
        jewel::KeyEventArgs args;
        args.action = jewel::KeyAction::Down;
        args.phase = jewel::RoutingPhase::Target;
        args.target = &button;
        args.code = code;
        jewel::detail::InputAccess::dispatchKey(button, args);
    };
    sendKey(jewel::KeyCode::Enter);
    CHECK(button.activations == 2);
    sendKey(jewel::KeyCode::Space);
    CHECK(button.activations == 3);
}

TEST_CASE("A release with no press in the tree does not click", "[controls]") {
    // 菜单浮层在按下的那一刻就收起，鼠标松开于是落到浮层下面盖着的宿主窗口上；按在空白处
    // 拖进按钮再松开也是同一个形状。没有按下就没有"松开"可言：抬起只交给按下时捕获指针的
    // 控件，否则"松手"会被当成一次点击。
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted =
        reconciler.mount(Column().children({Element(Button("确定"))}), dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{300.0f, 200.0f});
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* button = dynamic_cast<Button*>(mounted->children()[0].get());
    REQUIRE(button != nullptr);

    int clicks = 0;
    button->onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    InputRouter router(*mounted);
    const jewel::Point centre{button->layoutBounds().x + button->layoutBounds().width * 0.5f,
                              button->layoutBounds().y + button->layoutBounds().height * 0.5f};
    const jewel::Point blank{290.0f, 190.0f};
    REQUIRE_FALSE(button->layoutBounds().contains(blank));

    router.pointerUp(centre);
    CHECK(clicks == 0);

    router.pointerDown(blank);
    router.pointerUp(centre);
    CHECK(clicks == 0);

    router.pointerDown(centre);
    router.pointerUp(centre);
    CHECK(clicks == 1);
}

TEST_CASE("A menu taller than its window scrolls with the highlight", "[controls]") {
    // 长菜单在小屏上：容器只长到可用高度，看不见的行靠滚动偏移带出来——键盘走到哪，
    // 视口就跟到哪。
    Dispatcher dispatcher;
    Ref<Menu> menu(new Menu(dispatcher));
    std::vector<Ref<MenuItem>> entries;
    for (int index = 0; index < 20; ++index) {
        entries.push_back(menuItem(dispatcher, "第 " + std::to_string(index) + " 项"));
    }
    menu->items(std::move(entries));

    const jewel::Thickness inset = menu->visualInset();
    // 只给 240 DIP 高：20 行要 960 DIP 高，装不下。
    const jewel::Size size = jewel::detail::measureWidget(*menu, jewel::Size{400.0f, 240.0f});
    CHECK(size.height == Catch::Approx(240.0f));
    jewel::detail::arrangeWidget(*menu, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    CHECK(menu->scrollOffset() == 0.0f);

    // 一路往下按到底：滚动量停在"最后一行贴住容器底"，不会越界。
    InputRouter router(*menu);
    for (int step = 0; step < 20; ++step) {
        router.keyDown(jewel::KeyCode::Down, jewel::Modifier::None, false);
    }
    CHECK(menu->highlighted() == 19);
    const float cardHeight = size.height - 2.0f * inset.top;
    CHECK(menu->scrollOffset() > 0.0f);
    CHECK(menu->scrollOffset() <= Catch::Approx(20.0f * 48.0f + 4.0f - cardHeight));

    // 走回第一行：偏移回到 0。
    router.keyDown(jewel::KeyCode::Home, jewel::Modifier::None, false);
    CHECK(menu->highlighted() == 0);
    CHECK(menu->scrollOffset() == 0.0f);
}
TEST_CASE("A button repaints when only its label changes", "[controls]") {
    // 标题是按钮自己画出来的，而绘制列表按 (paintVersion, arrangeVersion, 尺寸, DPI)
    // 缓存。改字通常不改尺寸，所以只写 `invalidateMeasure()` 会让缓存继续命中，屏幕上
    // 还是旧字——虚拟化列表复用的行换了下标却一直显示上一行的文字，就是这个原因。
    Dispatcher dispatcher;
    Ref<Button> button(new Button(dispatcher));
    button->text("记录 5");

    constexpr float kWidth = 200.0f;
    constexpr float kHeight = 40.0f;
    const auto paintedLabel = [&button]() -> std::string {
        jewel::detail::measureWidget(*button, jewel::Size{kWidth, kHeight});
        jewel::detail::arrangeWidget(*button, jewel::Rect{0.0f, 0.0f, kWidth, kHeight});
        jewel::PaintContext context{jewel::Size{kWidth, kHeight}};
        jewel::detail::paintWidget(*button, context);
        const jewel::DisplayList list = context.finish();
        for (std::size_t index = 0; index < list.size(); ++index) {
            if (list[index].kind == jewel::PaintCommandKind::Text) {
                return std::string(list[index].text.text());
            }
        }
        return {};
    };

    CHECK(paintedLabel() == "记录 5");
    // 同一个盒子、同一份排版：只有字变了，缓存也必须丢掉。
    button->text("记录 9");
    CHECK(paintedLabel() == "记录 9");
}

TEST_CASE("Appearance properties fall back until they are set", "[controls]") {
    Dispatcher dispatcher;
    Ref<Button> button(new Button(dispatcher));
    button->text("Save");

    // 尚未覆盖时，每一项外观属性都为空值。
    CHECK(button->background().isNone());
    CHECK(button->foreground().isNone());
    CHECK(button->borderBrush().isNone());
    CHECK_FALSE(button->borderThickness().has_value());
    CHECK_FALSE(button->cornerRadii().has_value());
    CHECK_FALSE(button->font().isValid());

    const jewel::Brush accent = jewel::SolidBrush{jewel::Color::fromArgb(0xFF3366CC)};
    const auto measure = button->measureVersion();
    const auto paint = button->paintVersion();
    button->foreground(accent);
    CHECK(button->foreground() == accent);
    // 颜色只影响绘制，不会改变测量结果。
    CHECK(button->measureVersion() == measure);
    CHECK(button->paintVersion() > paint);

    // 字体参与排版，因此会触发重新测量。
    button->font(jewel::Font::systemUI(20.0f));
    CHECK(button->font().isValid());
    CHECK(button->measureVersion() > measure);

    // 写回空值即回到“未覆盖”。
    button->foreground(jewel::Brush{});
    CHECK(button->foreground().isNone());
}

TEST_CASE("Appearance properties apply from an element", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const jewel::Brush fill = jewel::SolidBrush{jewel::Color::fromArgb(0xFF112233)};
    const jewel::Brush ink = jewel::SolidBrush{jewel::Color::fromArgb(0xFFFFFFFF)};
    const jewel::CornerRadii corners = jewel::CornerRadii::uniform(8.0f);

    Ref<Widget> root = reconciler.mount(
        Button("Save")
            | jewel::properties::Background << fill
            | jewel::properties::Foreground << ink
            | jewel::properties::CornerRadii << std::optional<jewel::CornerRadii>(corners),
        dispatcher);
    auto* button = dynamic_cast<Button*>(root.get());
    REQUIRE(button != nullptr);
    CHECK(button->background() == fill);
    CHECK(button->foreground() == ink);
    REQUIRE(button->cornerRadii().has_value());
    CHECK(button->cornerRadii() == corners);
}

TEST_CASE("Granular font properties refine the base font", "[controls]") {
    Dispatcher dispatcher;
    Ref<TextBlock> block(new TextBlock(dispatcher));
    block->text("Aa");

    CHECK_FALSE(block->font().isValid());
    CHECK_FALSE(block->fontSize().has_value());

    // 完整字体是基准，细分属性在其上叠加，彼此不互相清除。
    block->font(jewel::Font::systemUI(30.0f));
    block->fontSize(18.0f);
    block->fontWeight(jewel::FontWeight::Bold);
    block->fontStyle(jewel::FontStyle::Italic);
    CHECK(block->font().size() == 30.0f);

    jewel::detail::measureWidget(*block, jewel::Size{400.0f, 200.0f});
    const jewel::Font resolved = block->textLayout().style().font;
    CHECK(resolved.size() == 18.0f);
    CHECK(resolved.weight() == jewel::FontWeight::Bold);
    CHECK(resolved.style() == jewel::FontStyle::Italic);

    // 清掉一个细分项，只有它回到基准值。
    block->fontSize(std::nullopt);
    jewel::detail::measureWidget(*block, jewel::Size{400.0f, 200.0f});
    const jewel::Font relaxed = block->textLayout().style().font;
    CHECK(relaxed.size() == 30.0f);
    CHECK(relaxed.weight() == jewel::FontWeight::Bold);
}

TEST_CASE("Custom border shapes paint only explicit strokes using the largest edge", "[controls]") {
    Dispatcher dispatcher;
    Ref<Border> border(new Border(dispatcher));
    border->shape(jewel::rectShape(jewel::Rect{0, 0, 100, 60}));
    jewel::detail::measureWidget(*border, jewel::Size{100, 60});
    jewel::detail::arrangeWidget(*border, jewel::Rect{0, 0, 100, 60});
    const auto stroke = [&]() -> std::optional<jewel::StrokeStyle> {
        jewel::PaintContext context{jewel::Size{100, 60}};
        jewel::detail::paintWidget(*border, context);
        const auto list = context.finish();
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (list[i].kind == jewel::PaintCommandKind::Shape && list[i].stroked) {
                return list[i].stroke;
            }
        }
        return std::nullopt;
    };
    CHECK_FALSE(stroke());
    const jewel::Brush accent = jewel::SolidBrush{jewel::Color::fromArgb(0xFF3366CC)};
    border->borderBrush(accent);
    const auto single = stroke();
    REQUIRE(single);
    CHECK(single->width == 1.0f);
    border->borderThickness(jewel::Thickness{1, 2, 6, 3});
    const jewel::DashStyle dash{.pattern = {4, 2}};
    border->setProperty(Border::BorderDashProperty, dash);
    border->setProperty(Border::BorderLineCapProperty, jewel::LineCap::Round);
    border->setProperty(Border::BorderLineJoinProperty, jewel::LineJoin::Bevel);
    border->setProperty(Border::BorderMiterLimitProperty, 6.0f);
    border->setProperty(Border::BorderOffsetProperty, -1.0f);
    border->setProperty(Border::BorderScalingProperty, jewel::StrokeScaling::NonScaling);
    const auto styled = stroke();
    REQUIRE(styled);
    CHECK(styled->width == 6.0f);
    CHECK(styled->brush == accent);
    CHECK(styled->dash == dash);
    CHECK(styled->cap == jewel::LineCap::Round);
    CHECK(styled->join == jewel::LineJoin::Bevel);
    CHECK(styled->miterLimit == 6.0f);
    CHECK(styled->offset == -1.0f);
    CHECK(styled->scaling == jewel::StrokeScaling::NonScaling);
    border->borderWidth(0.0f);
    CHECK_FALSE(stroke());
}

TEST_CASE("Border thickness and brush are per edge", "[controls]") {
    Dispatcher dispatcher;
    Ref<Border> border(new Border(dispatcher));
    const jewel::Brush accent = jewel::SolidBrush{jewel::Color::fromArgb(0xFF3366CC)};
    border->borderBrush(accent);
    // 左、上、右、下各不相同，验证四边独立生效。
    border->borderThickness(jewel::Thickness{1.0f, 2.0f, 3.0f, 4.0f});
    jewel::detail::measureWidget(*border, jewel::Size{100.0f, 60.0f});
    jewel::detail::arrangeWidget(*border, jewel::Rect{0.0f, 0.0f, 100.0f, 60.0f});

    jewel::PaintContext context{jewel::Size{100.0f, 60.0f}};
    jewel::detail::paintWidget(*border, context);
    const jewel::DisplayList list = context.finish();

    const jewel::PaintCommand* painted = nullptr;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (list[index].kind == jewel::PaintCommandKind::Border) {
            painted = &list[index];
        }
    }
    REQUIRE(painted != nullptr);
    CHECK(painted->border.left.width == 1.0f);
    CHECK(painted->border.top.width == 2.0f);
    CHECK(painted->border.right.width == 3.0f);
    CHECK(painted->border.bottom.width == 4.0f);
    CHECK(painted->border.left.brush == accent);

    // 单值简写与 `cornerRadius(float)` 对称，等价于四边同宽。
    border->borderWidth(2.0f);
    jewel::PaintContext uniformContext{jewel::Size{100.0f, 60.0f}};
    jewel::detail::paintWidget(*border, uniformContext);
    const jewel::DisplayList uniformList = uniformContext.finish();
    const jewel::PaintCommand* uniform = nullptr;
    for (std::size_t index = 0; index < uniformList.size(); ++index) {
        if (uniformList[index].kind == jewel::PaintCommandKind::Border) {
            uniform = &uniformList[index];
        }
    }
    REQUIRE(uniform != nullptr);
    CHECK(uniform->border.left.width == 2.0f);
    CHECK(uniform->border.top.width == 2.0f);
    CHECK(uniform->border.right.width == 2.0f);
    CHECK(uniform->border.bottom.width == 2.0f);
}

TEST_CASE("Corner smoothing drives the shape's continuous corners", "[controls]") {
    Dispatcher dispatcher;
    Ref<Border> border(new Border(dispatcher));
    const jewel::Brush fill = jewel::SolidBrush{jewel::Color::fromArgb(0xFF112233)};
    border->background(fill);
    border->cornerRadius(jewel::CornerRadii::uniform(12.0f));

    const auto paintedShape = [&border]() {
        jewel::detail::measureWidget(*border, jewel::Size{100.0f, 60.0f});
        jewel::detail::arrangeWidget(*border, jewel::Rect{0.0f, 0.0f, 100.0f, 60.0f});
        jewel::PaintContext context{jewel::Size{100.0f, 60.0f}};
        jewel::detail::paintWidget(*border, context);
        const jewel::DisplayList list = context.finish();
        for (std::size_t index = 0; index < list.size(); ++index) {
            if (list[index].kind == jewel::PaintCommandKind::Shape) {
                return list[index].shape;
            }
        }
        return jewel::Shape{};
    };

    // 默认是标准圆弧：平滑度为 0。
    const jewel::detail::ShapeDescription round = jewel::detail::describeShape(paintedShape());
    CHECK(round.smoothing.topLeft == 0.0f);
    CHECK(round.radii.topLeft == 12.0f);

    // 平滑度把四角融成连续曲率，半径不变；一次调用同时设置两者。
    border->cornerRadius(jewel::CornerRadii::uniform(12.0f), 0.7f);
    const jewel::detail::ShapeDescription smooth = jewel::detail::describeShape(paintedShape());
    CHECK(smooth.smoothing.topLeft == 0.7f);
    CHECK(smooth.smoothing.bottomRight == 0.7f);
    CHECK(smooth.radii.topLeft == 12.0f);

    // 半径与平滑度仍是两个独立属性，可以单独重置其一。
    border->cornerRadii(std::optional<jewel::CornerRadii>(jewel::CornerRadii::uniform(4.0f)));
    const jewel::detail::ShapeDescription reset = jewel::detail::describeShape(paintedShape());
    CHECK(reset.radii.topLeft == 4.0f);
    CHECK(reset.smoothing.topLeft == 0.7f);
}

TEST_CASE("A card pads its content and sizes itself to the child", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(
        Column().children({Card(Element(TextBlock("卡片内容")))
                               | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left}),
        dispatcher);
    REQUIRE(mounted);
    jewel::detail::measureWidget(*mounted, jewel::Size{400.0f, 300.0f});
    REQUIRE(mounted->children().size() == 1);
    auto* card = dynamic_cast<Card*>(mounted->children()[0].get());
    REQUIRE(card != nullptr);
    REQUIRE(card->children().size() == 1);
    const Widget& label = *card->children().front();

    // 默认内边距是 16 DIP，并且就是 `Widget::padding()`：没有第二份副本。
    CHECK(card->padding() == Thickness::all(16.0f));
    // 期望尺寸 = 内容尺寸 + 两倍内边距。
    CHECK(card->desiredSize().width == Catch::Approx(label.desiredSize().width + 32.0f));
    CHECK(card->desiredSize().height == Catch::Approx(label.desiredSize().height + 32.0f));

    // 内容摆在内边距盒里：左上角离卡片边界正好一个内边距。
    jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 400.0f, 300.0f});
    CHECK(label.layoutBounds().x == Catch::Approx(card->layoutBounds().x + 16.0f));
    CHECK(label.layoutBounds().y == Catch::Approx(card->layoutBounds().y + 16.0f));

    // 写小内边距，期望尺寸跟着缩：卡片没有在别处记住一份。文字把约束宽度当成自己
    // 的宽度，卡片因此总占满可用宽度；先把标签钉成 100 DIP 宽，差值才只看内边距。
    card->children().front()->maxWidth(100.0f);
    jewel::detail::measureWidget(*mounted, jewel::Size{400.0f, 300.0f});
    const float width = card->desiredSize().width;
    const float height = card->desiredSize().height;
    CHECK(width == Catch::Approx(100.0f + 32.0f));
    card->padding(Thickness::all(8.0f));
    jewel::detail::measureWidget(*mounted, jewel::Size{400.0f, 300.0f});
    CHECK(card->desiredSize().width == Catch::Approx(width - 16.0f));
    CHECK(card->desiredSize().height == Catch::Approx(height - 16.0f));
}

TEST_CASE("A card sizes to a mounted fixed-size content child plus its padding", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    // 内容不靠文字：单元测试没有字体服务，文字量出来的宽高是 0。内边距也故意不用
    // 默认的 16 DIP，证明加回去的是当前值。
    Ref<Widget> card = reconciler.mount(
        Element(Card(Column()
                         | jewel::properties::MinWidth << 200.0f
                         | jewel::properties::MinHeight << 80.0f))
            | jewel::properties::Padding << Thickness::all(8.0f),
        dispatcher);
    REQUIRE(card);
    jewel::detail::measureWidget(*card, jewel::Size{600.0f, 400.0f});
    REQUIRE(card->children().size() == 1);
    const Widget& content = *card->children().front();

    // 卡片挂载后内容住在 `children()` 里：期望尺寸 = 内容尺寸 + 两倍内边距。
    CHECK(content.desiredSize().width == Catch::Approx(200.0f));
    CHECK(content.desiredSize().height == Catch::Approx(80.0f));
    CHECK(card->desiredSize().width == Catch::Approx(200.0f + 16.0f));
    CHECK(card->desiredSize().height == Catch::Approx(80.0f + 16.0f));

    // 内容摆在内边距盒里：卡片矩形四边各缩 8 DIP，内容不会越过卡片边界。
    jewel::detail::arrangeWidget(*card, jewel::Rect{0.0f, 0.0f, 300.0f, 200.0f});
    const jewel::Rect contentRect = content.layoutBounds();
    CHECK(contentRect.x == Catch::Approx(card->layoutBounds().x + 8.0f));
    CHECK(contentRect.y == Catch::Approx(card->layoutBounds().y + 8.0f));
    CHECK(contentRect.width == Catch::Approx(card->layoutBounds().width - 16.0f));
    CHECK(contentRect.height == Catch::Approx(card->layoutBounds().height - 16.0f));
}

TEST_CASE("A card is a pure container, not a focus stop", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted =
        reconciler.mount(Column().children({Element(Card(Element(TextBlock("卡片"))))}), dispatcher);
    REQUIRE(mounted);
    REQUIRE(mounted->children().size() == 1);
    auto* card = dynamic_cast<Card*>(mounted->children()[0].get());
    REQUIRE(card != nullptr);

    // 容器不是按钮：Tab 不该停在它上面，卡片自己也不接受输入。
    CHECK_FALSE(card->isFocusable());
    CHECK(card->isEnabled());
}

TEST_CASE("Each card variant paints the container, outline and elevation its tokens name",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;
    using jewel::style::ElevationLevel;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 一个变体一棵树：只放一张卡片，场景里的填充条目就全是它的。
    const auto build = [&](std::string variant) {
        Ref<Widget> root = reconciler.mount(
            Column().children({Card(Element(TextBlock("卡片")))
                                   | jewel::properties::Variant << std::move(variant)}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 120.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 120.0f});
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 120.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto fills = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::render::ShapeItem> items;
        for (const jewel::render::ShapeItem& item : scene.items) {
            // 与边框合并后的纯色底填充改由 Border 条目携带，仍按填充条目检查。
            if (item.paint == ShapePaint::Fill ||
                (item.paint == ShapePaint::Border && item.brush.asSolid() != nullptr)) {
                items.push_back(item);
            }
        }
        return items;
    };
    const auto has = [](const jewel::render::SceneSnapshot& scene, ShapePaint paint) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == paint) {
                return true;
            }
        }
        return false;
    };
    const auto sameColor = [](const jewel::Brush& brush, const jewel::Color& expected) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() && std::abs(flat->r - expected.r) < 0.001f &&
               std::abs(flat->g - expected.g) < 0.001f &&
               std::abs(flat->b - expected.b) < 0.001f;
    };

    // 填充式：最高的容器表面，没有轮廓、没有阴影。
    const auto filledScene = build(std::string("filled"));
    const auto filled = fills(filledScene);
    REQUIRE(filled.size() == 1);
    CHECK(sameColor(filled.front().brush, theme.color(ColorRole::SurfaceContainerHighest)));
    CHECK_FALSE(has(filledScene, ShapePaint::Border));
    CHECK_FALSE(has(filledScene, ShapePaint::Shadow));
    // 三种样式共用 `corner-medium`（12 DIP）。
    CHECK(jewel::detail::describeShape(filled.front().shape).radii.topLeft == 12.0f);

    // 抬升式：低层容器 + level1 阴影。
    const auto elevatedScene = build(std::string("elevated"));
    const auto elevated = fills(elevatedScene);
    REQUIRE(elevated.size() == 1);
    CHECK(sameColor(elevated.front().brush, theme.color(ColorRole::SurfaceContainerLow)));
    REQUIRE(has(elevatedScene, ShapePaint::Shadow));
    CHECK_FALSE(has(elevatedScene, ShapePaint::Border));
    // 阴影强度就是主题 level1 的。
    const jewel::ShadowStyle level1 = theme.elevation(ElevationLevel::Level1).toShadow();
    for (const jewel::render::ShapeItem& item : elevatedScene.items) {
        if (item.paint == ShapePaint::Shadow) {
            REQUIRE(item.brush.flatColor().has_value());
            CHECK(std::abs(item.brush.flatColor()->a - level1.color.a) < 0.02f);
        }
    }

    // 描边式：基础表面 + 1 DIP 的 outline-variant 轮廓，没有阴影。
    const auto outlinedScene = build(std::string("outlined"));
    const auto outlined = fills(outlinedScene);
    REQUIRE(outlined.size() == 1);
    CHECK(sameColor(outlined.front().brush, theme.color(ColorRole::Surface)));
    REQUIRE(has(outlinedScene, ShapePaint::Border));
    CHECK_FALSE(has(outlinedScene, ShapePaint::Shadow));
    for (const jewel::render::ShapeItem& item : outlinedScene.items) {
        if (item.paint == ShapePaint::Border) {
            CHECK(sameColor(item.border.top.brush, theme.color(ColorRole::OutlineVariant)));
        }
    }

    // 样式名归包解释：空字符串与不认识的名字都落到 `"filled"`，不是画不出东西。
    const auto fallback = fills(build(std::string{}));
    REQUIRE(fallback.size() == 1);
    CHECK(sameColor(fallback.front().brush, theme.color(ColorRole::SurfaceContainerHighest)));
    const auto unknown = fills(build(std::string("no-such-style")));
    REQUIRE(unknown.size() == 1);
    CHECK(sameColor(unknown.front().brush, theme.color(ColorRole::SurfaceContainerHighest)));
}

TEST_CASE("A divider measures as a hairline and paints the MD3 token", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();

    // 一棵 200×120 的树：横线放在 Column 里（横向撑满），竖线放在 Row 里（纵向撑满）。
    // `padding` 给父控件内边距——通栏与缩进的区别全靠它才看得出来。
    const auto build = [&](Element divider, bool vertical, float padding = 0.0f) {
        const auto wrap = [&](auto panel) {
            panel.padding(jewel::Thickness::all(padding));
            return Element(std::move(panel).children({std::move(divider)}));
        };
        Element root = vertical ? wrap(jewel::Row()) : wrap(jewel::Column());        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<Widget> mounted = reconciler.mount(std::move(root), dispatcher);
        REQUIRE(mounted);
        jewel::detail::measureWidget(*mounted, jewel::Size{200.0f, 120.0f});
        jewel::detail::arrangeWidget(*mounted, jewel::Rect{0.0f, 0.0f, 200.0f, 120.0f});
        REQUIRE(mounted->children().size() == 1);
        const jewel::Rect box = mounted->children().front()->layoutBounds();
        jewel::detail::SceneBuildOptions options;
        options.viewport = {200.0f, 120.0f};
        jewel::detail::SceneComposer composer;
        return std::make_pair(composer.build(*mounted, options), box);
    };
    // 场景里只有这一条线，因此第一块填充就是它；取它在世界坐标下的矩形。
    const auto line = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill) {
                return item.shape.transformed(item.transform).bounds();
            }
        }
        return jewel::Rect{};
    };
    const auto lineBrush = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill) {
                return item.brush.flatColor();
            }
        }
        return std::optional<jewel::Color>{};
    };
    const auto sameColor = [](const std::optional<jewel::Color>& actual,
                              const jewel::Color& expected) {
        return actual.has_value() && std::abs(actual->r - expected.r) < 0.001f &&
               std::abs(actual->g - expected.g) < 0.001f &&
               std::abs(actual->b - expected.b) < 0.001f;
    };

    // 通栏横线：只有 1 DIP 高，横向撑满 200 DIP，颜色是 `outline-variant`。
    {
        const auto [scene, box] = build(Element(jewel::Divider()), false);
        CHECK(box.width == 200.0f);
        CHECK(box.height == 1.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(drawn.x == 0.0f);
        CHECK(drawn.width == 200.0f);
        CHECK(drawn.height == 1.0f);
        CHECK(sameColor(lineBrush(scene), theme.color(ColorRole::OutlineVariant)));
    }

    // `"inset"`：落在父控件的内容区里——父控件有 16 DIP 内边距时，线不越过它；不认识
    // 的样式名回到通栏。
    {
        const auto [scene, box] = build(Element(jewel::Divider().variant("inset")), false, 16.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 1.0f);
        // 通栏才吃父控件的内边距，缩进正好落在自己的布局盒里。
        CHECK(drawn.x == Catch::Approx(box.x));
        CHECK(drawn.width == Catch::Approx(box.width));
        CHECK(box.x == 16.0f);
        CHECK(box.width == 168.0f);
    }
    {
        const auto [scene, box] = build(Element(jewel::Divider().variant("no-such-style")), false, 16.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 1.0f);
        // 不认识的样式名是通栏：一直画到父控件的边。
        CHECK(drawn.x == 0.0f);
        CHECK(drawn.width == 200.0f);
    }

    // 显式内缩盖过样式名，横线读左右、竖线读上下；缩进样式下它是从内容区再往里收。
    {
        const auto [scene, box] = build(
            Element(jewel::Divider().variant("inset").inset(jewel::Thickness{8.0f, 0.0f, 4.0f, 0.0f})),
            false, 16.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 1.0f);
        CHECK(drawn.x == 24.0f);
        CHECK(drawn.width == 156.0f);
    }
    // 写了全 0 的内缩就是"不内缩"，与没写是两回事。
    {
        const auto [scene, box] = build(
            Element(jewel::Divider().variant("inset").inset(jewel::Thickness{})), false, 16.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 1.0f);
        CHECK(drawn.x == 16.0f);
        CHECK(drawn.width == 168.0f);
    }
    // 通栏 + 显式内缩：从父控件的边往里收。
    {
        const auto [scene, box] = build(
            Element(jewel::Divider().inset(jewel::Thickness{8.0f, 0.0f, 4.0f, 0.0f})), false,
            16.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 1.0f);
        CHECK(drawn.x == 8.0f);
        CHECK(drawn.width == 188.0f);
    }

    // 显式线宽：高度与画的线都跟着变。
    {
        const auto [scene, box] = build(Element(jewel::Divider().thickness(2.0f)), false);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 2.0f);
        CHECK(drawn.height == 2.0f);
    }

    // 竖线：只占 1 DIP 宽，纵向撑满 120 DIP；内缩读上下。
    {
        const auto [scene, box] = build(Element(jewel::Divider().vertical(true)), true);
        CHECK(box.width == 1.0f);
        CHECK(box.height == 120.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(drawn.y == 0.0f);
        CHECK(drawn.height == 120.0f);
        CHECK(drawn.width == 1.0f);
    }
    {
        const auto [scene, box] = build(
            Element(jewel::Divider().vertical(true).variant("inset")), true, 16.0f);
        const jewel::Rect drawn = line(scene);
        CHECK(box.height == 88.0f);
        // 缩进的竖线落在父控件的内容区里，不再越过内边距。
        CHECK(drawn.y == Catch::Approx(box.y));
        CHECK(drawn.height == Catch::Approx(box.height));
        CHECK(drawn.x == Catch::Approx(box.x));
        CHECK(drawn.width == 1.0f);
    }

    // 显式 `background()` 换掉线的颜色：分隔线一样走外观属性的合并规则。
    {
        const jewel::Color red = jewel::Color::fromArgb(0xFFFF0000);
        const auto [scene, box] = build(
            Element(jewel::Divider().background(jewel::SolidBrush{red})), false);
        (void)box;
        CHECK(sameColor(lineBrush(scene), red));
    }
}

TEST_CASE("A list item is a one- or two-line row with a leading slot and MD3 tokens",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();

    // 一棵 320 DIP 宽的树：列表项放进 Column，横向撑满，行高由列表项自己定。
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto build = [&dispatcher, &reconciler](Element item) {
        Ref<Widget> root = reconciler.mount(Column().children({std::move(item)}), dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 400.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 400.0f});
        REQUIRE(root->children().size() == 1);
        return std::pair<Ref<Widget>, Ref<Widget>>{root, root->children().front()};
    };
    // 只量不排：无穷可用宽度下的自然尺寸，用来量内边距占了多少。
    const auto desired = [&dispatcher, &reconciler](Element item) {
        Ref<Widget> root = reconciler.mount(Column().children({std::move(item)}), dispatcher);
        REQUIRE(root);
        Ref<Widget> child = root->children().front();
        jewel::detail::measureWidget(
            *child, jewel::Size{std::numeric_limits<float>::infinity(),
                                std::numeric_limits<float>::infinity()});
        return child->desiredSize();
    };
    const auto render = [](Widget& root) {
        jewel::detail::SceneBuildOptions options;
        options.viewport = {320.0f, 400.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(root, options);
    };
    const auto fills = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<std::pair<jewel::Rect, jewel::Color>> result;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint != ShapePaint::Fill) {
                continue;
            }
            if (item.brush.asRadialGradient() != nullptr) {
                continue;
            }
            result.emplace_back(item.shape.transformed(item.transform).bounds(),
                                item.brush.flatColor().value_or(jewel::Color{}));
        }
        return result;
    };
    const auto glyphColors = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::Color> colors;
        for (const jewel::render::GlyphItem& run : scene.glyphs) {
            for (const jewel::render::GlyphQuad& quad : run.glyphs) {
                colors.push_back(quad.color);
            }
        }
        return colors;
    };
    const auto hasColor = [](const std::vector<jewel::Color>& colors,
                             const jewel::Color& expected) {
        return std::any_of(colors.begin(), colors.end(), [&](const jewel::Color& actual) {
            return std::abs(actual.r - expected.r) < 0.001f &&
                   std::abs(actual.g - expected.g) < 0.001f &&
                   std::abs(actual.b - expected.b) < 0.001f;
        });
    };
    const auto sameColor = [](const jewel::Color& actual, const jewel::Color& expected) {
        return std::abs(actual.r - expected.r) < 0.001f &&
               std::abs(actual.g - expected.g) < 0.001f &&
               std::abs(actual.b - expected.b) < 0.001f;
    };

    // 单行项 56 DIP、两行项（带辅助文本）72 DIP：MD3 直接规定容器高度，不是内边距算的。
    {
        const auto [root, item] = build(Element(jewel::ListItem("Wi-Fi")));
        (void)root;
        CHECK(item->layoutBounds().width == 320.0f);
        CHECK(item->layoutBounds().height == 56.0f);
    }
    {
        const auto [root, item] =
            build(Element(jewel::ListItem("Wi-Fi").supportingText("已连接")));
        (void)root;
        CHECK(item->layoutBounds().height == 72.0f);
    }
    // 前置内容不改变单行高度，只在文字前面多留 24 + 16 = 40 DIP（左侧内边距两边都有）。
    {
        jewel::ListItem withIcon("相册");
        withIcon.content(Element(jewel::VectorImage(iconDocument())));
        const jewel::Size withLeading = desired(Element(std::move(withIcon)));
        const jewel::Size withoutLeading = desired(Element(jewel::ListItem("相册")));
        CHECK(withLeading.height == 56.0f);
        CHECK(withLeading.width - withoutLeading.width == 40.0f);
    }
    // 尾部文本占掉宽度：同样的标题，有尾部文本的那一行更宽。
    {
        const jewel::Size withTrailing =
            desired(Element(jewel::ListItem("收件箱").trailingText("24")));
        const jewel::Size withoutTrailing = desired(Element(jewel::ListItem("收件箱")));
        CHECK(withTrailing.width > withoutTrailing.width);
        CHECK(withTrailing.height == 56.0f);
    }

    // 未选中：没有容器填充，标题 `on-surface`，辅助文本 `on-surface-variant`。
    {
        const auto [root, item] =
            build(Element(jewel::ListItem("Wi-Fi").supportingText("已连接")));
        (void)item;
        const jewel::render::SceneSnapshot scene = render(*root);
        CHECK(fills(scene).empty());
        const std::vector<jewel::Color> colors = glyphColors(scene);
        CHECK(hasColor(colors, theme.color(ColorRole::OnSurface)));
        CHECK(hasColor(colors, theme.color(ColorRole::OnSurfaceVariant)));
    }
    // 选中：容器换成 `secondary-container`，两段文字都换成 `on-secondary-container`。
    {
        const auto [root, item] =
            build(Element(jewel::ListItem("Wi-Fi").supportingText("已连接").selected(true)));
        (void)item;
        const jewel::render::SceneSnapshot scene = render(*root);
        const auto drawn = fills(scene);
        REQUIRE_FALSE(drawn.empty());
        CHECK(sameColor(drawn.front().second, theme.color(ColorRole::SecondaryContainer)));
        // 整行通栏：容器就是这一行本身。
        CHECK(drawn.front().first.width == 320.0f);
        CHECK(drawn.front().first.height == 72.0f);
        const std::vector<jewel::Color> colors = glyphColors(scene);
        CHECK(hasColor(colors, theme.color(ColorRole::OnSecondaryContainer)));
        CHECK_FALSE(hasColor(colors, theme.color(ColorRole::OnSurfaceVariant)));
    }
    // 选中是声明、不是点击的副作用：点一下只跑点击处理器。
    {
        int clicks = 0;
        jewel::ListItem item("Wi-Fi");
        item.onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
        const auto [root, widget] = build(Element(item));
        InputRouter router(*root);
        const jewel::Rect box = widget->layoutBounds();
        const jewel::Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
        router.pointerMove(centre);
        router.pointerDown(centre);
        router.pointerUp(centre);
        CHECK(clicks == 1);
        CHECK_FALSE(item.isSelected());
    }
    // 前置图标：不吃指针事件、不进 Tab 序列，颜色写进子控件的 `currentColor`。
    {
        jewel::ListItem item("相册");
        item.content(Element(jewel::VectorImage(iconDocument())));
        const auto [root, widget] = build(Element(item));
        (void)root;
        REQUIRE(widget->children().size() == 1);
        const Ref<Widget>& icon = widget->children().front();
        CHECK_FALSE(icon->hitTestVisible());
        const auto* control = dynamic_cast<jewel::Control*>(icon.get());
        REQUIRE(control != nullptr);
        CHECK_FALSE(control->isFocusable());
        // 前置槽是行内竖直居中的正方形：24 DIP 的图标在 56 DIP 的行里上下各留 16 DIP。
        CHECK(icon->layoutBounds().x == 16.0f);
        CHECK(icon->layoutBounds().y == 16.0f);
        CHECK(icon->layoutBounds().width == 24.0f);
        CHECK(icon->layoutBounds().height == 24.0f);
        // 画一遍才会把颜色写下去。
        const jewel::render::SceneSnapshot unselected = render(*widget);
        (void)unselected;
        auto* image = dynamic_cast<jewel::VectorImage*>(icon.get());
        REQUIRE(image != nullptr);
        CHECK(sameColor(image->palette().currentColor,
                        theme.color(ColorRole::OnSurfaceVariant)));
    }
}

TEST_CASE("A list item shares the button's hover layer and press ripple", "[controls]") {
    using jewel::render::ShapePaint;

    // 同一套布局、同一套指针输入，只把控件换成列表项或按钮：两者必须画出同一份反馈。
    const auto build = [](Element control, bool pressed) {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<Widget> root = reconciler.mount(Column().children({control}), dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        REQUIRE(root->children().size() == 1);
        const jewel::Rect box = root->children().front()->layoutBounds();
        InputRouter router(*root);
        const jewel::Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
        router.pointerMove(centre);
        if (pressed) {
            router.pointerDown(centre);
        }
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    // 状态层是不透明度小于 1 的纯色填充；水波纹是径向渐变。
    const auto overlays = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::Color> layers;
        int ripples = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint != ShapePaint::Fill) {
                continue;
            }
            if (item.brush.asRadialGradient() != nullptr) {
                ++ripples;
                continue;
            }
            const std::optional<jewel::Color> color = item.brush.flatColor();
            if (color.has_value() && color->a < 1.0f) {
                layers.push_back(*color);
            }
        }
        return std::pair<std::vector<jewel::Color>, int>{layers, ripples};
    };

    const auto [itemLayers, itemRipples] =
        overlays(build(Element(jewel::ListItem("Wi-Fi")), false));
    const auto [buttonLayers, buttonRipples] = overlays(build(Element(Button("Wi-Fi")), false));
    CHECK(itemLayers.size() == buttonLayers.size());
    CHECK(itemRipples == buttonRipples);
    REQUIRE(itemLayers.size() == buttonLayers.size());
    for (std::size_t index = 0; index < itemLayers.size(); ++index) {
        INFO("hover layer " << index);
        CHECK(std::abs(itemLayers[index].a - buttonLayers[index].a) < 0.001f);
    }

    const auto [pressedLayers, pressedRipples] =
        overlays(build(Element(jewel::ListItem("Wi-Fi")), true));
    const auto [buttonPressedLayers, buttonPressedRipples] =
        overlays(build(Element(Button("Wi-Fi")), true));
    CHECK(pressedLayers.size() == buttonPressedLayers.size());
    CHECK(pressedRipples > 0);
    CHECK(pressedRipples == buttonPressedRipples);
}

namespace {

// 一棵 320 DIP 宽、400 DIP 高的树，里面只放一个控件。
struct Mounted {
    std::unique_ptr<Dispatcher> dispatcher;
    std::unique_ptr<Reconciler> reconciler;
    Ref<Widget> root;
    Ref<Widget> control;
};

Mounted mountSized(Element control, jewel::Size size = jewel::Size{320.0f, 400.0f}) {
    Mounted mounted{std::make_unique<Dispatcher>(), std::make_unique<Reconciler>()};
    mounted.root = mounted.reconciler->mount(Column().children({std::move(control)}),
                                             *mounted.dispatcher);
    REQUIRE(mounted.root);
    jewel::detail::measureWidget(*mounted.root, size);
    jewel::detail::arrangeWidget(*mounted.root, jewel::Rect{0.0f, 0.0f, size.width, size.height});
    REQUIRE(mounted.root->children().size() == 1);
    mounted.control = mounted.root->children().front();
    return mounted;
}

// 找到子树里第一个某类型的控件。
template <class T>
T* findWidget(Widget& widget) {
    if (auto* found = dynamic_cast<T*>(&widget); found != nullptr) {
        return found;
    }
    for (const Ref<Widget>& child : widget.children()) {
        if (T* found = findWidget<T>(*child); found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

// 按视觉顺序收集子树里所有某类型的控件。
template <class T>
void collectWidgets(Widget& widget, std::vector<T*>& found) {
    if (auto* match = dynamic_cast<T*>(&widget); match != nullptr) {
        found.push_back(match);
    }
    for (const Ref<Widget>& child : widget.children()) {
        collectWidgets<T>(*child, found);
    }
}

Element listItemRow(std::string text) {
    return Element(jewel::ListItem(std::move(text)));
}

} // namespace

TEST_CASE("A repeat stacks every row when no row pitch is known", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // 没有 `itemExtent` → `Auto` 落在 `Stack`：全部行实例化，纵向堆叠、横向撑满。
    jewel::ObservableCollection<std::string> notes;
    notes.add("甲");
    notes.add("乙");
    notes.add("丙");
    const Mounted mounted =
        mountSized(Element(jewel::Repeat().source(jewel::itemsSource(
            notes, [](const std::string& text, std::size_t) { return listItemRow(text); }))));
    auto* repeat = dynamic_cast<jewel::Repeat*>(mounted.control.get());
    REQUIRE(repeat != nullptr);
    CHECK(repeat->resolvedLayout() == jewel::ItemsLayout::Stack);
    CHECK(repeat->realizedFirst() == 0u);
    CHECK(repeat->realizedLast() == 3u);
    // 行住在重复器产出的 Column 里：撑满宽度、依次向下。
    Ref<Widget> strip = mounted.control->children()[0];
    REQUIRE(strip->children().size() == 3);
    CHECK(strip->children()[0]->layoutBounds().width == Catch::Approx(320.0f));
    CHECK(strip->children()[1]->layoutBounds().y == Catch::Approx(56.0f));
}

TEST_CASE("A repeat virtualizes once a row pitch and a scroll viewport are known",
          "[controls]") {
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 1000; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    // 视口 200 DIP 高、行距 40：一屏 5 行 + 半行 + 上下各 2 行缓存 → [0, 8)。
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(
            jewel::Repeat()
                .source(jewel::itemsSource(items, [](int value, std::size_t) {
                    return jewel::TextBlock("第 " + std::to_string(value) + " 行")
                        | jewel::properties::Key << std::to_string(value);
                }))
                .itemExtent(40.0f)
                .overscan(2)))),
        dispatcher);
    REQUIRE(root);
    const auto relayout = [&root, &reconciler] {
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
        // 窗口变化靠"重建请求"生效：框架在出帧前泵一次，这里手动泵同一条路。
        reconciler.pumpRebuilds(*root);
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    };
    relayout();
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    auto* repeat = findWidget<jewel::Repeat>(*root);
    REQUIRE(repeat != nullptr);
    // 行距与视口都齐了，`Auto` 自己选了虚拟化。
    CHECK(repeat->resolvedLayout() == jewel::ItemsLayout::Virtual);
    CHECK(repeat->realizedFirst() == 0u);
    CHECK(repeat->realizedLast() == 8u);
    // 滚动范围仍是全量高度：虚拟化不改可见几何。
    CHECK(viewer->scrollExtent().height == Catch::Approx(1000.0f * 40.0f));

    const auto rowsOf = [](jewel::Repeat& target) {
        std::vector<Ref<Widget>> rows;
        for (const Ref<Widget>& child : target.children()) {
            for (const Ref<Widget>& row : child->children()) {
                rows.push_back(row);
            }
        }
        return rows;
    };
    const auto findKey = [](const std::vector<Ref<Widget>>& rows,
                            std::string_view key) -> Widget* {
        for (const Ref<Widget>& row : rows) {
            if (row->key() == key) {
                return row.get();
            }
        }
        return nullptr;
    };
    const std::vector<Ref<Widget>> firstWindow = rowsOf(*repeat);
    REQUIRE(firstWindow.size() == 8u);
    // 行按绝对位置摆放：本窗口内第 5 行的 top = 5 × 40。
    CHECK(firstWindow[5]->layoutBounds().y == Catch::Approx(5.0f * 40.0f));

    // 往下滚 3 行：窗口滑到 [1, 11)，重叠的行还是**同一批控件**（key 匹配）。
    viewer->scrollTo(jewel::Point{0.0f, 3.0f * 40.0f});
    relayout();
    CHECK(repeat->realizedFirst() == 1u);
    CHECK(repeat->realizedLast() == 11u);
    const std::vector<Ref<Widget>> secondWindow = rowsOf(*repeat);
    REQUIRE(secondWindow.size() == 10u);
    Widget* kept = findKey(firstWindow, "3");
    REQUIRE(kept != nullptr);
    CHECK(findKey(secondWindow, "3") == kept);
    CHECK(findKey(secondWindow, "0") == nullptr);
    CHECK(findKey(secondWindow, "10") != nullptr);

    // 结构变更：加一条就多一行；总数变了，高度也跟着变。
    items.add(1000);
    relayout();
    CHECK(viewer->scrollExtent().height == Catch::Approx(1001.0f * 40.0f));

    // 显式换成 `Wrap`：虚拟化能力被布局换掉，全部行重新实例化。
    repeat->itemsLayout(jewel::ItemsLayout::Wrap);
    relayout();
    CHECK(repeat->resolvedLayout() == jewel::ItemsLayout::Wrap);
    CHECK(repeat->realizedCount() == 1001u);
}

TEST_CASE("A rebuild keeps a virtualizing list populated", "[controls]") {
    // 页面重建不能清掉面板在测量时生成的行，再补出相同数量也会丢失行内状态。
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 1000; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(
            jewel::Repeat()
                .source(jewel::itemsSource(items, [](int value, std::size_t) {
                    return Element(jewel::TextBlock("第 " + std::to_string(value) + " 行"));
                }))
                .itemExtent(40.0f)
                .overscan(2)))),
        dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    auto* repeat = findWidget<jewel::Repeat>(*root);
    REQUIRE(repeat != nullptr);
    const auto relayout = [&root, &reconciler] {
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
        reconciler.pumpRebuilds(*root);
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    };
    relayout();
    REQUIRE(repeat->realizedCount() == 8u);

    auto* panel = findWidget<jewel::VirtualRowsPanel>(*root);
    REQUIRE(panel != nullptr);
    REQUIRE_FALSE(panel->children().empty());
    const auto firstRow = panel->children().front();
    CHECK(Element(*repeat).children().empty());
    CHECK(Element(*panel).children().empty());

    // 与窗口无关的重建：行距在虚拟化里不参与摆放，但它会让重复器重建元素树。
    repeat->spacing(8.0f);
    relayout();
    REQUIRE(findWidget<jewel::VirtualRowsPanel>(*root) == panel);
    REQUIRE_FALSE(panel->children().empty());
    CHECK(panel->children().front().get() == firstRow.get());
    CHECK(repeat->realizedCount() == 8u);
    CHECK(repeat->realizedFirst() == 0u);

    // 滚下去之后再来一次：窗口仍是 [8, 18)，行也不该少。
    viewer->scrollTo(jewel::Point{0.0f, 400.0f});
    relayout();
    REQUIRE(repeat->realizedFirst() == 8u);
    const std::size_t before = repeat->realizedCount();
    REQUIRE(before > 0u);
    repeat->spacing(4.0f);
    relayout();
    CHECK(repeat->realizedCount() == before);
    CHECK(repeat->realizedFirst() == 8u);
}

TEST_CASE("A repeat with no data source draws nothing", "[controls]") {
    // 没有数据源：产出仍是一个（空的）容器，但它不占任何高度。
    const Mounted mounted = mountSized(Element(jewel::Repeat().itemExtent(40.0f)));
    REQUIRE(mounted.control->children().size() == 1);
    CHECK(mounted.control->children()[0]->children().empty());
    CHECK(mounted.control->desiredSize().height == Catch::Approx(0.0f));
}

TEST_CASE("A list selects rows, activates them and draws dividers between them",
          "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int activated = -1;
    jewel::List list;
    list.source(jewel::rowsSource(
        {listItemRow("收件箱"), listItemRow("已加星标"), listItemRow("草稿")}));
    list.onActivated([&activated](std::size_t index) { activated = static_cast<int>(index); });
    Ref<Widget> root = reconciler.mount(Column().children({Element(std::move(list))}), dispatcher);
    REQUIRE(root);
    const auto relayout = [&root, &reconciler] {
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 400.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 400.0f});
        reconciler.pumpRebuilds(*root);
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 400.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 400.0f});
    };
    relayout();
    auto* listControl = dynamic_cast<jewel::List*>(root->children()[0].get());
    REQUIRE(listControl != nullptr);
    // 行是重建产出的：每次重排之后重新取一遍，别留旧指针。
    const auto rows = [&root] {
        std::vector<jewel::ListItem*> found;
        collectWidgets<jewel::ListItem>(*root, found);
        return found;
    };
    REQUIRE(rows().size() == 3);

    // 默认单选、默认不选；除最后一行之外都画行底分隔线。
    CHECK(listControl->selectionMode() == jewel::SelectionMode::Single);
    CHECK(listControl->selectedIndex() == -1);
    CHECK_FALSE(rows()[0]->isSelected());
    CHECK(rows()[0]->showsDivider());
    CHECK(rows()[1]->showsDivider());
    CHECK_FALSE(rows()[2]->showsDivider());

    // 选中由控件写进各行：写入之后重建，行自己就带着选中态。
    listControl->selectedIndex(1);
    relayout();
    CHECK(listControl->isSelected(1));
    CHECK(rows()[1]->isSelected());
    CHECK_FALSE(rows()[0]->isSelected());

    // 点一行：选中它并激活（页面拿到的下标是数据里的下标）。
    InputRouter router(*root);
    const auto centreOf = [](const Widget& widget) {
        const jewel::Rect bounds = widget.layoutBounds();
        return jewel::Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
    };
    const auto click = [&router, &centreOf](Widget& row) {
        const jewel::Point at = centreOf(row);
        router.pointerDown(at);
        router.pointerUp(at);
    };
    auto* thirdRow = rows()[2];
    REQUIRE(thirdRow != nullptr);
    click(*thirdRow);
    CHECK(listControl->selectedIndex() == 2);
    CHECK(activated == 2);
    relayout();
    CHECK(rows()[2]->isSelected());
    CHECK_FALSE(rows()[1]->isSelected());

    // 多选：点一下切换那一行自己。
    listControl->selectionMode(jewel::SelectionMode::Multiple);
    listControl->selectedIndices({});
    relayout();
    click(*rows()[0]);
    click(*rows()[2]);
    REQUIRE(listControl->selectedIndices().size() == 2);
    CHECK(listControl->isSelected(0));
    CHECK(listControl->isSelected(2));
    // 再点一次取消。
    click(*rows()[0]);
    CHECK(listControl->selectedIndices().size() == 1);
    CHECK_FALSE(listControl->isSelected(0));

    // 不可选中：点一下仍然会激活，但不留下选中态。
    listControl->selectionMode(jewel::SelectionMode::None);
    relayout();
    activated = -1;
    click(*rows()[1]);
    CHECK(activated == 1);
    CHECK_FALSE(listControl->isSelected(1));
}

TEST_CASE("A list keeps its selection while the virtualized window moves", "[controls]") {
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 1000; ++index) {
        items.add(index);
    }
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return jewel::ListItem("记录 " + std::to_string(value))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(40.0f);
    list.selectedIndex(500);
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(std::move(list)))), dispatcher);
    REQUIRE(root);
    const auto relayout = [&root, &reconciler] {
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
        reconciler.pumpRebuilds(*root);
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    };
    relayout();
    auto* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    // 第 500 行还没被实例化，但选中状态已经记在控件里。
    CHECK(listControl->realizedFirst() == 0u);
    CHECK(listControl->isSelected(500));

    // 滚到它：新实例化的那一行必须直接带着选中态。
    viewer->scrollTo(jewel::Point{0.0f, 500.0f * 40.0f});
    relayout();
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*listControl, rows);
    REQUIRE_FALSE(rows.empty());
    bool sawSelected = false;
    for (jewel::ListItem* row : rows) {
        if (row->key() == std::string("500")) {
            sawSelected = row->isSelected();
        }
    }
    CHECK(sawSelected);
}

TEST_CASE("Scrolling a virtualizing list fast keeps it consistent", "[controls]") {
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 5000; ++index) {
        items.add(index);
    }
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return jewel::ListItem("记录 " + std::to_string(value))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(40.0f);
    list.selectedIndex(900);
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(std::move(list)))), dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    jewel::List* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);
    // 与 `present()` 同一条路：先泵重建（虚拟化在里面重算窗口），再走真正的布局引擎。
    jewel::LayoutEngine engine;
    const auto frame = [&root, &reconciler, &engine] {
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 240.0f});
    };
    frame();

    // 快速滚动：每帧跳几屏，而且**同一帧里**写入好几次偏移（滚轮比帧快就是这样）。
    // 窗口每一帧都要重算并重建，行控件跟着卸下/新建。
    const auto checkWindow = [&] {
        INFO("offset=" << viewer->scrollOffset().y << " window=[" << listControl->realizedFirst()
                       << "," << listControl->realizedLast() << ")");
        REQUIRE(listControl->realizedFirst() <= listControl->realizedLast());
        CHECK(listControl->realizedCount() < 60u);
        // 窗口内的行都还在树上，而且是按 key 排好序的。
        std::vector<jewel::ListItem*> rows;
        collectWidgets<jewel::ListItem>(*listControl, rows);
        CHECK(static_cast<std::size_t>(rows.size()) == listControl->realizedCount());
        for (std::size_t index = 1; index < rows.size(); ++index) {
            CHECK(std::stoul(std::string(rows[index - 1]->key())) <
                  std::stoul(std::string(rows[index]->key())));
        }
    };
    for (int step = 0; step < 120; ++step) {
        const float top = static_cast<float>(step) * 480.0f;
        viewer->scrollTo(jewel::Point{0.0f, top});
        // 同一帧里再来两次：模拟滚轮积压。
        viewer->scrollTo(jewel::Point{0.0f, top + 40.0f});
        viewer->scrollTo(jewel::Point{0.0f, top + 400.0f});
        frame();
        checkWindow();
    }
    // 再快速滚回顶部：反方向的跳动同样要收得住。
    for (int step = 119; step >= 0; --step) {
        viewer->scrollTo(jewel::Point{0.0f, static_cast<float>(step) * 480.0f});
        frame();
        checkWindow();
    }
    // 选中态不因为窗口来回挪动而丢。
    CHECK(listControl->isSelected(900));
}

TEST_CASE("A wheel burst on a virtualizing list keeps it consistent", "[controls]") {
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 5000; ++index) {
        items.add(index);
    }
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;
    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return jewel::ListItem("记录 " + std::to_string(value))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(56.0f);
    ClockedColumn host(dispatcher);
    // 线性面板按无界主轴测量子控件，滚动视口因此要自己钉一个高度，否则它拿到的视口是
    // 无限大（`LinearPanel` 从不挤压子控件）——那样既不滚动，也会把整列行都实例化。
    host.children({Element(jewel::ScrollViewer()
                               .content(Element(std::move(list)))
                               .minHeight(240.0f)
                               .maxHeight(240.0f)
                               .minWidth(320.0f)
                               .maxWidth(320.0f))});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    auto* viewer = findWidget<jewel::ScrollViewer>(*root);
    REQUIRE(viewer != nullptr);
    auto* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);
    jewel::LayoutEngine engine;
    // 与 `onFrame` 同序：推进动画（滚动跟随在这里改偏移）→ 泵重建 → 布局。
    const auto frame = [&] {
        scheduler.advance(std::chrono::milliseconds(16));
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 240.0f});
    };
    frame();
    InputRouter router(*root);
    const jewel::Point over{160.0f, 120.0f};
    // 滚轮比帧快：每帧来好几格，跟随动画被反复重定目标、又反复吸附。
    for (int step = 0; step < 150; ++step) {
        router.pointerWheel(over, -3.0f);
        router.pointerWheel(over, -3.0f);
        router.pointerWheel(over, -3.0f);
        frame();
        CHECK(listControl->realizedCount() < 60u);
        CHECK(listControl->realizedFirst() <= listControl->realizedLast());
    }
    CHECK(viewer->scrollOffset().y > 0.0f);
    for (int step = 0; step < 150; ++step) {
        router.pointerWheel(over, 3.0f);
        frame();
        CHECK(listControl->realizedFirst() <= listControl->realizedLast());
    }
    // 动画最终收尾，不会永远挂着。
    for (int step = 0; step < 120; ++step) {
        scheduler.advance(std::chrono::milliseconds(16));
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 240.0f});
    }
    CHECK(scheduler.activeCount() == 0u);
}

TEST_CASE("A repeater in an unbounded viewport still virtualizes and can scroll", "[controls]") {
    // `ScrollViewer` 直接放进 `Column`：线性面板按无界主轴测量子控件，滚动视口拿不到高度。
    // 它因此借根控件的边界当上限（= 一屏），于是仍然可滚、虚拟化仍然按真实视口工作。
    // 早先这里会长成"内容那么大"（五千行全部实例化），后来退化成一刀切 48 行——那等于
    // 截断，滚也滚不动。这条用例盯的是"能滚到最后一行"。
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 5000; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return jewel::ListItem("记录 " + std::to_string(value))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(56.0f);
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(jewel::ScrollViewer().content(Element(std::move(list))))}),
        dispatcher);
    REQUIRE(root);
    jewel::LayoutEngine engine;
    const auto frame = [&] {
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 400.0f});
    };
    for (int pass = 0; pass < 3; ++pass) {
        frame();
    }
    auto* viewer = findWidget<jewel::ScrollViewer>(*root);
    REQUIRE(viewer != nullptr);
    auto* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);
    // 视口借到了一屏高：内容全量高度照旧，只有一小部分行被实例化。
    CHECK(viewer->viewport().height == Catch::Approx(400.0f));
    CHECK(viewer->scrollExtent().height == Catch::Approx(5000.0f * 56.0f));
    CHECK(listControl->realizedFirst() == 0u);
    CHECK(listControl->realizedCount() < 20u);

    // 滚到最后：最后一行真的会出现，而不是被截在窗口之外。
    viewer->scrollTo(jewel::Point{0.0f, viewer->scrollExtent().height});
    frame();
    frame();
    CHECK(listControl->realizedLast() == 5000u);
    CHECK(listControl->realizedFirst() > 4900u);
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*listControl, rows);
    bool sawLast = false;
    for (jewel::ListItem* row : rows) {
        if (row->key() == std::string("4999")) {
            sawLast = true;
        }
    }
    CHECK(sawLast);
}

TEST_CASE("Hovering a row that scrolls out of a virtualizing list is safe", "[controls]") {
    // 这条路径曾经是释放后使用：指针停在某一行上，行随窗口滑出被销毁，路由器却还留着
    // 它的裸指针，下一次指针事件会拿这个野指针去 `invalidateInteraction()`（那里面要读
    // `parent()`）——快速滚动时整个进程会静默消失。
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 1000; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return jewel::ListItem("记录 " + std::to_string(value))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(40.0f);
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(std::move(list)))), dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    jewel::LayoutEngine engine;
    const auto frame = [&] {
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 240.0f});
    };
    frame();
    auto* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);
    InputRouter router(*root);
    const jewel::Point over{160.0f, 100.0f};

    const auto listedRowOf = [](jewel::Widget* widget) -> jewel::ListItem* {
        for (jewel::Widget* node = widget; node != nullptr; node = node->parent()) {
            if (auto* item = dynamic_cast<jewel::ListItem*>(node); item != nullptr) {
                return item;
            }
        }
        return nullptr;
    };

    // 悬停到某一行上。
    router.pointerMove(over);
    jewel::ListItem* hoveredRow = listedRowOf(router.hovered());
    REQUIRE(hoveredRow != nullptr);
    const std::string firstKey(hoveredRow->key());

    // 原地快速滚动：那一行被移出窗口，控件随即被回收（或者销毁）——而指针位置没变。
    for (int step = 0; step < 40; ++step) {
        viewer->scrollTo(jewel::Point{0.0f, static_cast<float>(step) * 400.0f});
        frame();
        // 指针原地抖一下（真实滚轮也会带出移动事件）：这一步以前会拿野指针去失效。
        router.pointerMove(over);
        router.pointerWheel(over, -1.0f);
    }
    frame();
    router.pointerMove(over);
    // 原来的行已经不在树上了；悬停目标换成现在压在指针下面的那一行。回收池会让同一个
    // 控件对象换个下标重新上岗，所以这里认的是"哪一行"（键），不是控件的地址。
    jewel::ListItem* hovered = listedRowOf(router.hovered());
    REQUIRE(hovered != nullptr);
    CHECK(hovered->key() != firstKey);
    const jewel::Rect hoveredBounds = hovered->boundsInRoot();
    CHECK(hoveredBounds.y <= over.y);
    CHECK(hoveredBounds.bottom() >= over.y);
    CHECK(listControl->realizedFirst() > 0u);
}

TEST_CASE("A pooled virtual row disconnects its descendants until reuse", "[controls]") {
    jewel::ObservableCollection<int> items;
    for (int i = 0; i < 200; ++i) {
        items.add(i);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Property<float> opacity{0.25f};
    jewel::Repeat repeat;
    repeat.source(jewel::itemsSource(items, [&](int, std::size_t) {
        return Element(Border().children({
            TextBlock("row") | jewel::properties::Opacity << jewel::bind(opacity)}));
    })).itemExtent(40.0f).overscan(0);
    auto root = reconciler.mount(Element(jewel::ScrollViewer().content(Element(repeat))), dispatcher);
    REQUIRE(root);
    jewel::detail::WidgetAccess::setLoaded(*root, true);
    auto& viewer = dynamic_cast<jewel::ScrollViewer&>(*root);
    jewel::LayoutEngine engine;
    const auto scroll = [&](float y) {
        viewer.scrollTo({0, y});
        for (int i = 0; i < 2; ++i) {
            reconciler.pumpRebuilds(*root);
            engine.layout(*root, jewel::Size{320, 160});
        }
    };
    scroll(0);
    auto* panel = findWidget<jewel::VirtualRowsPanel>(*root);
    REQUIRE(panel);
    REQUIRE_FALSE(panel->children().empty());
    const auto row = panel->children().front();
    REQUIRE(row->children().size() == 1);
    const auto child = row->children().front();
    CHECK(child->isLoaded());
    scroll(1600);
    REQUIRE(row->parent() == nullptr);
    CHECK_FALSE(child->isLoaded());
    opacity.set(0.75f);
    CHECK(child->opacity() == 0.25f);
    scroll(3200);
    REQUIRE(row->parent() == panel);
    CHECK(child->isLoaded());
    CHECK(child->opacity() == 0.75f);
    opacity.set(0.5f);
    CHECK(child->opacity() == 0.5f);
    jewel::detail::WidgetAccess::setLoaded(*root, false);
}

TEST_CASE("A recycled row shows its own data", "[controls]") {
    // 回收池会把控件交给不同的下标：重新绑定必须把内容也换掉，否则滚过去之后就是
    // "顺序乱了、内容全是重复的"。
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 500; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return jewel::ListItem("记录 " + std::to_string(value))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(40.0f);
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(std::move(list)))), dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    jewel::LayoutEngine engine;
    const auto frame = [&] {
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 240.0f});
    };
    frame();
    // 第一帧还是"堆叠"（挂载那一刻控件没有父节点，`build()` 看不到视口），第二帧才换成
    // 行面板。
    frame();
    auto* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);

    const auto checkRows = [&](std::string_view where) {
        INFO("at " << where);
        std::vector<jewel::ListItem*> rows;
        collectWidgets<jewel::ListItem>(*listControl, rows);
        REQUIRE_FALSE(rows.empty());
        CHECK(rows.size() == listControl->realizedCount());
        for (std::size_t offset = 0; offset < rows.size(); ++offset) {
            const std::size_t index = listControl->realizedFirst() + offset;
            INFO("slot " << offset << " index " << index << " text " << rows[offset]->text());
            CHECK(rows[offset]->text() == "记录 " + std::to_string(index));
            CHECK(rows[offset]->key() == std::to_string(index));
            // 位置也必须按自己的下标摆：第 index 行的 top 就是 index × 行距。
            CHECK(rows[offset]->layoutBounds().y == Catch::Approx(static_cast<float>(index) * 40.0f));
        }
    };
    checkRows("top");

    // 半步、整屏、跨好几屏地滚，专挑"复用旧控件"的路径。
    for (const float step : {40.0f, 37.0f, 400.0f, -120.0f, 1200.0f, -37.0f}) {
        for (int pass = 0; pass < 12; ++pass) {
            const float next = viewer->scrollOffset().y + step;
            viewer->scrollTo(jewel::Point{0.0f, next});
            frame();
            checkRows(std::to_string(static_cast<int>(viewer->scrollOffset().y)));
        }
    }
}

TEST_CASE("A list inside a fixed grid row keeps its content in order", "[controls]") {
    // 画廊里的形状：无界的 `Column` → `Grid`（固定 240 行）→ `ScrollViewer` → 列表。
    // `Grid` 按无界约束测量子控件、排的时候才给固定行高，视口因此会经历"借来的尺寸 →
    // 真实盒子"的切换。这条用例盯的是切换途中每一行仍然显示自己的下标。
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 5000; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::List list;
    list.source(jewel::itemsSource(items, [](int value, std::size_t) {
        return Element(
                   jewel::ListItem("记录 " + std::to_string(value)).trailingText("虚拟化"))
            | jewel::properties::Key << std::to_string(value);
    }));
    list.itemExtent(56.0f);
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(jewel::Grid().rows({jewel::GridLength::pixels(240.0f)}).children(
            {Element(jewel::ScrollViewer().content(Element(std::move(list))))}))}),
        dispatcher);
    REQUIRE(root);
    auto* viewer = findWidget<jewel::ScrollViewer>(*root);
    REQUIRE(viewer != nullptr);
    jewel::LayoutEngine engine;
    const auto frame = [&] {
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 780.0f});
    };
    for (int pass = 0; pass < 3; ++pass) {
        frame();
    }
    CHECK(viewer->viewport().height == Catch::Approx(240.0f));
    auto* listControl = findWidget<jewel::List>(*root);
    REQUIRE(listControl != nullptr);

    const auto checkRows = [&](std::string_view where) {
        INFO("at " << where);
        std::vector<jewel::ListItem*> rows;
        collectWidgets<jewel::ListItem>(*listControl, rows);
        REQUIRE_FALSE(rows.empty());
        for (std::size_t offset = 0; offset < rows.size(); ++offset) {
            const std::size_t index = listControl->realizedFirst() + offset;
            INFO("slot " << offset << " index " << index << " text " << rows[offset]->text());
            CHECK(rows[offset]->text() == "记录 " + std::to_string(index));
            CHECK(rows[offset]->layoutBounds().y ==
                  Catch::Approx(static_cast<float>(index) * 56.0f));
        }
    };
    checkRows("top");
    for (int pass = 0; pass < 40; ++pass) {
        viewer->scrollTo(jewel::Point{0.0f, static_cast<float>(pass) * 53.0f});
        frame();
        checkRows(std::to_string(pass));
    }
}

TEST_CASE("A virtualizing repeater never shows the same widget twice", "[controls]") {
    // 回收池里同一个控件只能出现一次。曾经有过两条回收路径：换行类型时当场回收一次，
    // 收尾的循环又回收一次——同一个控件于是被两个槽位同时取走，画面上就是"顺序乱了、
    // 内容重复"。混合行类型专门去踩换类型那条分支。
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 400; ++index) {
        items.add(index);
    }
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::Repeat repeat;
    repeat.source(jewel::itemsSource(items, [](int value, std::size_t) -> Element {
        const std::string key = std::to_string(value);
        if (value % 2 == 0) {
            return jewel::ListItem("记录 " + key) | jewel::properties::Key << key;
        }
        jewel::Border row;
        row.minHeight(40.0f);
        return Element(row) | jewel::properties::Key << key;
    }));
    repeat.itemExtent(40.0f);
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(std::move(repeat)))), dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    auto* host = findWidget<jewel::Repeat>(*root);
    REQUIRE(host != nullptr);
    jewel::LayoutEngine engine;
    const auto frame = [&] {
        reconciler.pumpRebuilds(*root);
        engine.layout(*root, jewel::Size{320.0f, 240.0f});
    };
    frame();
    frame();

    const auto checkWindow = [&](std::string_view where) {
        INFO("at " << where);
        auto* panel = findWidget<jewel::VirtualRowsPanel>(*root);
        REQUIRE(panel != nullptr);
        const std::vector<Ref<Widget>> rows(panel->children().begin(), panel->children().end());
        REQUIRE_FALSE(rows.empty());
        // 同一批里不能有重复的控件：那意味着同一个控件被摆在了两个位置上。
        std::vector<const Widget*> unique;
        for (const Ref<Widget>& row : rows) {
            unique.push_back(row.get());
        }
        std::sort(unique.begin(), unique.end());
        CHECK(std::adjacent_find(unique.begin(), unique.end()) == unique.end());
        // 每一行都得是自己的下标（键由数据下标来）。
        for (std::size_t offset = 0; offset < rows.size(); ++offset) {
            const std::size_t index = panel->realizedFirst() + offset;
            INFO("slot " << offset << " key " << rows[offset]->key());
            CHECK(rows[offset]->key() == std::to_string(index));
            CHECK(rows[offset]->layoutBounds().y ==
                  Catch::Approx(static_cast<float>(index) * 40.0f));
        }
    };
    checkWindow("top");
    for (int pass = 0; pass < 60; ++pass) {
        viewer->scrollTo(jewel::Point{0.0f, static_cast<float>(pass) * 37.0f});
        frame();
        checkWindow(std::to_string(pass));
    }
    CHECK(host->realizedCount() < 20u);
}

TEST_CASE("A list roams focus with the arrow keys", "[controls]") {
    jewel::List list;
    list.source(jewel::rowsSource({listItemRow("一"), listItemRow("二"), listItemRow("三")}));
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root =
        reconciler.mount(Column().children({Element(std::move(list))}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 400.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 400.0f});
    jewel::List* listControl = dynamic_cast<jewel::List*>(root->children()[0].get());
    REQUIRE(listControl != nullptr);
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*listControl, rows);
    REQUIRE(rows.size() == 3);

    InputRouter router(*root);
    jewel::FocusManager& focus = router.focus();
    REQUIRE(focus.focus(*rows[0]));
    CHECK(router.keyDown(jewel::KeyCode::Down));
    CHECK(focus.focused() == rows[1]);
    CHECK(router.keyDown(jewel::KeyCode::Down));
    CHECK(focus.focused() == rows[2]);
    // 已经是最后一行：这一下不归列表，事件继续往上冒（外层还能用它滚动）。
    router.keyDown(jewel::KeyCode::Down);
    CHECK(focus.focused() == rows[2]);
    CHECK(router.keyDown(jewel::KeyCode::Up));
    CHECK(focus.focused() == rows[1]);
    CHECK(router.keyDown(jewel::KeyCode::Home));
    CHECK(focus.focused() == rows[0]);
    CHECK(router.keyDown(jewel::KeyCode::End));
    CHECK(focus.focused() == rows[2]);
}

TEST_CASE("A scroll viewer scrolls the focused row into view", "[controls]") {    // 视口 200 DIP 高，内容 6 行 × 56 = 336：最后一行在视口之外。滚动视口必须拿到
    // 有界的高度（窗口直接量它），因此这里让它自己当根控件。
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 6; ++index) {
        items.add(index);
    }
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(jewel::Repeat().source(
            jewel::itemsSource(items, [](int value, std::size_t) {
                return Element(jewel::ListItem("第 " + std::to_string(value) + " 行"));
            }))))),
        dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    REQUIRE(viewer->viewport().height == Catch::Approx(200.0f));
    REQUIRE(viewer->scrollExtent().height > viewer->viewport().height);
    CHECK(viewer->scrollOffset().y == Catch::Approx(0.0f));

    // 键盘把焦点送到视口外的行：滚动视口要把它滚进来。
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*root, rows);
    REQUIRE(rows.size() == 6);
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*rows.back()));
    CHECK(viewer->scrollOffset().y > 0.0f);
    // 最后一行刚好露全：偏移 = 内容高 - 视口高。
    CHECK(viewer->scrollOffset().y ==
          Catch::Approx(viewer->scrollExtent().height - viewer->viewport().height));
}

TEST_CASE("Focusing a control already in view does not scroll the page", "[controls]") {
    // 正文容器把内容整体平移了 `-offset`：沿父链累加出来的位置是**视口坐标**。拿它
    // 直接和滚动偏移比较，等于把两个坐标系混着算——最常见的后果是"焦点一进来，页面
    // 往顶部猛跳一段"。这里从非零偏移开始，验三件事：已经露全的不动、在上面的滚到顶边
    // 对齐、以及滚动量是"刚好露全"而不是回到起点。
    Dispatcher dispatcher;
    Reconciler reconciler;
    jewel::ObservableCollection<int> items;
    for (int index = 0; index < 20; ++index) {
        items.add(index);
    }
    Ref<Widget> root = reconciler.mount(
        Element(jewel::ScrollViewer().content(Element(jewel::Repeat().source(
            jewel::itemsSource(items, [](int value, std::size_t) {
                return Element(jewel::ListItem("第 " + std::to_string(value) + " 行"));
            }))))),
        dispatcher);
    REQUIRE(root);
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
    REQUIRE(viewer != nullptr);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    std::vector<jewel::ListItem*> rows;
    collectWidgets<jewel::ListItem>(*root, rows);
    REQUIRE(rows.size() == 20);
    const float rowHeight = viewer->scrollExtent().height / 20.0f;
    REQUIRE(rowHeight > 0.0f);
    REQUIRE(viewer->scrollExtent().height - viewer->viewport().height > 400.0f);
    InputRouter router(*root);
    // 真实的帧里，滚动之后紧跟一次排布：正文容器会把内容整体平移 `-offset`，子控件的
    // `layoutBounds()` 因此已经是"视口坐标"。这个用例必须把这一步做出来，否则量出来的
    // 还是滚动前的排布，两个坐标系恰好重合，bug 就藏起来了。
    const auto frame = [&root] {
        jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    };

    // 滚到第 5 行开头，让第 7 行（下标 6）整行都在视口里：焦点落到它身上，一点都不该动。
    viewer->scrollTo(jewel::Point{0.0f, 4.0f * rowHeight});
    frame();
    REQUIRE(viewer->scrollOffset().y == Catch::Approx(4.0f * rowHeight));
    REQUIRE(router.focus().focus(*rows[6]));
    CHECK(viewer->scrollOffset().y == Catch::Approx(4.0f * rowHeight));

    // 第 3 行在上面看不见了：滚到它顶边对齐，而不是回到 0。
    REQUIRE(router.focus().focus(*rows[2]));
    CHECK(viewer->scrollOffset().y == Catch::Approx(2.0f * rowHeight));
    frame();

    // 再往下滚一段，已经露全的那一行仍然不该把页面拽走。
    viewer->scrollTo(jewel::Point{0.0f, 6.0f * rowHeight});
    frame();
    REQUIRE(viewer->scrollOffset().y == Catch::Approx(6.0f * rowHeight));
    REQUIRE(router.focus().focus(*rows[8]));
    CHECK(viewer->scrollOffset().y == Catch::Approx(6.0f * rowHeight));

    // 焦点跑到上面去：目标偏移就是那一行的顶边。
    REQUIRE(router.focus().focus(*rows[4]));
    CHECK(viewer->scrollOffset().y == Catch::Approx(4.0f * rowHeight));
}

TEST_CASE("Rows of Repeat and List fill the width they are given", "[controls]") {
    jewel::ObservableCollection<std::string> notes;
    notes.add("甲");
    notes.add("乙");
    // 全量布局：行由 Column 摆开，天然撑满。
    {
        const Mounted mounted = mountSized(Element(jewel::Repeat().source(jewel::itemsSource(
            notes, [](const std::string& text, std::size_t) { return listItemRow(text); }))));
        Ref<Widget> strip = mounted.control->children()[0];
        REQUIRE(strip->children().size() == 2);
        CHECK(strip->children()[0]->layoutBounds().width == Catch::Approx(320.0f));
        CHECK(strip->children()[1]->layoutBounds().width == Catch::Approx(320.0f));
    }
    // 虚拟化布局：行放在画布上（绝对定位，画布从不拉伸子元素），宽度仍要跟着视口走。
    {
        jewel::ObservableCollection<int> items;
        for (int index = 0; index < 100; ++index) {
            items.add(index);
        }
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<Widget> root = reconciler.mount(
            Element(jewel::ScrollViewer().content(Element(
                jewel::Repeat()
                    .source(jewel::itemsSource(items, [](int value, std::size_t) {
                        return jewel::ListItem("记录 " + std::to_string(value))
                            | jewel::properties::Key << std::to_string(value);
                    }))
                    .itemExtent(56.0f)))),
            dispatcher);
        REQUIRE(root);
        // 滚动条出现会改变视口宽度（可见性在测量之后才定），因此要跑到稳定。
        for (int pass = 0; pass < 3; ++pass) {
            jewel::detail::measureWidget(*root, jewel::Size{400.0f, 400.0f});
            jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 400.0f, 400.0f});
            reconciler.pumpRebuilds(*root);
        }
        jewel::detail::measureWidget(*root, jewel::Size{400.0f, 400.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 400.0f, 400.0f});
        auto* viewer = dynamic_cast<jewel::ScrollViewer*>(root.get());
        REQUIRE(viewer != nullptr);
        auto* panel = findWidget<jewel::VirtualRowsPanel>(*root);
        REQUIRE(panel != nullptr);
        REQUIRE_FALSE(panel->children().empty());
        for (const Ref<Widget>& row : panel->children()) {
            INFO("row " << row->key());
            CHECK(row->layoutBounds().width == Catch::Approx(viewer->viewport().width));
        }
    }
}

TEST_CASE("Buttons measure mounted content rather than the declaration prototype", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const Element content = Border().minWidth(160.0f).minHeight(72.0f);
    Ref<Widget> root;
    SECTION("button") {
        root = reconciler.mount(Element(Button(content)), dispatcher);
    }
    SECTION("toggle button") {
        ToggleButton prototype;
        prototype.content(content);
        root = reconciler.mount(Element(prototype), dispatcher);
    }
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    const auto size = jewel::detail::measureWidget(*root, {320.0f, 160.0f});
    CHECK(root->children().front()->measureCount() == 1);
    CHECK(size.width >= 160.0f);
    CHECK(size.height >= 72.0f);
}

TEST_CASE("A toggle declaration snapshots the click handler once and keeps both callbacks",
          "[controls]") {
    struct Click {
        int& copies;
        int& calls;
        Click(int& copies, int& calls) : copies(copies), calls(calls) {}
        Click(const Click& other) : copies(other.copies), calls(other.calls) { ++copies; }
        void operator()(const jewel::RoutedEventArgs&) const { ++calls; }
    };
    int copies = 0;
    int clicks = 0;
    int toggles = 0;
    ToggleButton prototype("Pin");
    prototype.onClick(Click(copies, clicks));
    prototype.checked(true).onToggled([&](bool) { ++toggles; });
    CHECK(prototype.stateGroup() == ToggleButton::CheckState::Checked);
    copies = 0;
    const Element declaration = prototype;
    CHECK(copies == 1);
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto root = reconciler.mount(declaration, dispatcher);
    auto* toggle = dynamic_cast<ToggleButton*>(root.get());
    REQUIRE(toggle != nullptr);
    REQUIRE(toggle->checked());
    CHECK(toggles == 0);
    const auto version = toggle->paintVersion();
    toggle->performClick();
    CHECK(toggle->paintVersion() > version);
    CHECK(toggle->stateGroup() == ToggleButton::CheckState::Unchecked);
    CHECK(clicks == 1);
    CHECK(toggles == 1);
}

TEST_CASE("Changing a button variant refreshes a fixed-size display list", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Reconciler reconciler;
    auto root = reconciler.mount(Element(Button("Save").variant("filled")), dispatcher);
    auto* button = dynamic_cast<Button*>(root.get());
    REQUIRE(button != nullptr);
    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    const auto build = [&] {
        jewel::detail::measureWidget(*button, options.viewport);
        jewel::detail::arrangeWidget(*button, {0.0f, 0.0f, 240.0f, 80.0f});
        return composer.build(*button, options);
    };
    const auto filled = build();
    const auto bounds = button->layoutBounds();
    button->variant("text");
    const auto text = build();
    REQUIRE(button->layoutBounds() == bounds);
    CHECK(text.items.size() < filled.items.size());
}

TEST_CASE("Each button variant paints the container, label and elevation its tokens name",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;
    using jewel::style::ElevationLevel;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 一个变体一棵树：只放一只按钮，场景里的条目就全是它的。
    const auto build = [&](std::string variant, bool enabled) {
        Ref<Widget> root = reconciler.mount(
            Column().children({Button("保存")
                                   | jewel::properties::Variant << variant
                                   | jewel::properties::Enabled << enabled}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto fills = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::render::ShapeItem> items;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill) {
                items.push_back(item);
            }
        }
        return items;
    };
    const auto has = [](const jewel::render::SceneSnapshot& scene, ShapePaint paint) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == paint) {
                return true;
            }
        }
        return false;
    };
    const auto sameColor = [](const jewel::Brush& brush, const jewel::Color& expected) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() && std::abs(flat->r - expected.r) < 0.001f &&
               std::abs(flat->g - expected.g) < 0.001f &&
               std::abs(flat->b - expected.b) < 0.001f;
    };

    // 填充式：primary 容器，无轮廓、无阴影。
    const auto filled = fills(build(std::string("filled"), true));
    REQUIRE(filled.size() == 1);
    CHECK(sameColor(filled.front().brush, theme.color(ColorRole::Primary)));
    CHECK_FALSE(has(build(std::string("filled"), true), ShapePaint::Border));
    CHECK_FALSE(has(build(std::string("filled"), true), ShapePaint::Shadow));

    // 色调式：secondary-container 容器。
    const auto tonal = fills(build(std::string("tonal"), true));
    REQUIRE(tonal.size() == 1);
    CHECK(sameColor(tonal.front().brush, theme.color(ColorRole::SecondaryContainer)));

    // 描边式：没有容器，只有 1 DIP 轮廓。
    const auto outlinedScene = build(std::string("outlined"), true);
    CHECK(fills(outlinedScene).empty());
    CHECK(has(outlinedScene, ShapePaint::Border));

    // 纯文字：既没有容器也没有轮廓。
    const auto textScene = build(std::string("text"), true);
    CHECK(fills(textScene).empty());
    CHECK_FALSE(has(textScene, ShapePaint::Border));
    CHECK_FALSE(has(textScene, ShapePaint::Shadow));

    // 抬升式：surface-container-low 容器 + level1 阴影。
    const auto elevatedScene = build(std::string("elevated"), true);
    const auto elevated = fills(elevatedScene);
    REQUIRE(elevated.size() == 1);
    CHECK(sameColor(elevated.front().brush, theme.color(ColorRole::SurfaceContainerLow)));
    REQUIRE(has(elevatedScene, ShapePaint::Shadow));
    // 阴影强度就是主题 level1 的：比 level0（空）亮、比 level2 弱。
    const jewel::ShadowStyle level1 = theme.elevation(ElevationLevel::Level1).toShadow();
    for (const jewel::render::ShapeItem& item : elevatedScene.items) {
        if (item.paint == ShapePaint::Shadow) {
            CHECK(std::abs(item.brush.flatColor()->a - level1.color.a) < 0.02f);
        }
    }

    // 禁用：容器变成 on-surface 的 12%，且没有阴影。
    const auto disabled = fills(build(std::string("elevated"), false));
    REQUIRE(disabled.size() == 1);
    const std::optional<jewel::Color> disabledColor = disabled.front().brush.flatColor();
    REQUIRE(disabledColor.has_value());
    CHECK(std::abs(disabledColor->a - 0.12f) < 0.01f);
    CHECK_FALSE(has(build(std::string("elevated"), false), ShapePaint::Shadow));

    // 样式名归包解释：空字符串与不认识的名字都落到包的默认样式，而不是画不出东西。
    const auto fallback = fills(build(std::string{}, true));
    REQUIRE(fallback.size() == 1);
    CHECK(sameColor(fallback.front().brush, theme.color(ColorRole::Primary)));
    const auto unknown = fills(build(std::string("no-such-style"), true));
    REQUIRE(unknown.size() == 1);
    CHECK(sameColor(unknown.front().brush, theme.color(ColorRole::Primary)));
}

TEST_CASE("A toggle button paints the button's outlined and tonal palettes", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;
    using jewel::style::ColorRole;

    const jewel::Theme theme = jewel::Theme::light();
    Dispatcher dispatcher;
    Reconciler reconciler;

    // 两个状态各建一棵树：场景里的填充条目就全是这只切换按钮的。
    const auto build = [&](bool checked) {
        Ref<Widget> root = reconciler.mount(
            Column().children({ToggleButton("收藏")
                                   | jewel::properties::IsChecked << checked}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto fills = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::render::ShapeItem> items;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill) {
                items.push_back(item);
            }
        }
        return items;
    };
    const auto has = [](const jewel::render::SceneSnapshot& scene, ShapePaint paint) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == paint) {
                return true;
            }
        }
        return false;
    };
    const auto sameColor = [](const jewel::Brush& brush, const jewel::Color& expected) {
        const std::optional<jewel::Color> flat = brush.flatColor();
        return flat.has_value() && std::abs(flat->r - expected.r) < 0.001f &&
               std::abs(flat->g - expected.g) < 0.001f &&
               std::abs(flat->b - expected.b) < 0.001f;
    };

    // 未选中 = 按钮的描边式：没有容器（透明），只有 1 DIP `outline` 轮廓。
    // 这几条期望值跟着按钮走，不是切换按钮自己的一套——它已经不再自绘了。
    const auto unselected = build(false);
    CHECK(fills(unselected).empty());
    REQUIRE(has(unselected, ShapePaint::Border));
    for (const jewel::render::ShapeItem& item : unselected.items) {
        if (item.paint == ShapePaint::Border) {
            CHECK(sameColor(item.border.top.brush, theme.color(ColorRole::Outline)));
        }
    }

    // 选中 = 按钮的色调式：`secondary-container` 容器，没有轮廓。
    const auto selected = build(true);
    const auto selectedFills = fills(selected);
    REQUIRE(selectedFills.size() == 1);
    CHECK(sameColor(selectedFills.front().brush, theme.color(ColorRole::SecondaryContainer)));
    CHECK_FALSE(has(selected, ShapePaint::Border));

    // 样式名由勾选状态挑选：调用方显式写的 `"filled"` 不参与，否则未选中与选中会画成
    // 同一个容器，点一下什么都看不见（取舍写在 `toggle_button_visual.cpp` 里）。
    Ref<Widget> named = reconciler.mount(
        Column().children({ToggleButton("收藏")
                               | jewel::properties::Variant << "filled"
                               | jewel::properties::IsChecked << true}),
        dispatcher);
    REQUIRE(named);
    jewel::detail::measureWidget(*named, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*named, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    jewel::detail::SceneBuildOptions namedOptions;
    namedOptions.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer namedComposer;
    const auto namedFills = fills(namedComposer.build(*named, namedOptions));
    REQUIRE(namedFills.size() == 1);
    CHECK(sameColor(namedFills.front().brush, theme.color(ColorRole::SecondaryContainer)));
}

// 切换按钮的外观是从按钮实现转发的，因此同一状态、同一变体下两边的条目必须逐条相同：
// 悬停蒙版、按下的水波纹与形变、轮廓与标签色都只有一份实现。
TEST_CASE("A toggle button shares the button's hover and press feedback", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    // 把形状条目压成"种类 + 颜色"：纯色填充给一个颜色，水波纹这种渐变给全部 stop，
    // 轮廓给四条边，阴影给自己的颜色。逐条相等就说明是同一份实现画的。
    enum class Kind { Fill, Ripple, Border, Shadow };
    struct Entry {
        Kind kind = Kind::Fill;
        std::vector<jewel::Color> colors;
        bool operator==(const Entry&) const = default;
    };
    const auto entries = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<Entry> result;
        for (const jewel::render::ShapeItem& item : scene.items) {
            Entry entry;
            switch (item.paint) {
            case ShapePaint::Border:
                entry.kind = Kind::Border;
                for (const jewel::BorderEdge edge : {jewel::BorderEdge::Top,
                                                    jewel::BorderEdge::Right,
                                                    jewel::BorderEdge::Bottom,
                                                    jewel::BorderEdge::Left}) {
                    entry.colors.push_back(
                        item.border.edge(edge).brush.flatColor().value_or(jewel::Color{}));
                }
                break;
            case ShapePaint::Shadow:
                entry.kind = Kind::Shadow;
                entry.colors.push_back(item.shadow.color);
                break;
            default: {
                if (const jewel::RadialGradientBrush* gradient = item.brush.asRadialGradient()) {
                    entry.kind = Kind::Ripple;
                    for (const jewel::GradientStop& stop : gradient->stops) {
                        entry.colors.push_back(stop.color);
                    }
                } else {
                    entry.colors.push_back(item.brush.flatColor().value_or(jewel::Color{}));
                }
                break;
            }
            }
            result.push_back(std::move(entry));
        }
        return result;
    };
    const auto glyphColors = [](const jewel::render::SceneSnapshot& scene) {
        std::vector<jewel::Color> colors;
        for (const jewel::render::GlyphItem& run : scene.glyphs) {
            for (const jewel::render::GlyphQuad& quad : run.glyphs) {
                colors.push_back(quad.color);
            }
        }
        return colors;
    };

    // 同一套布局、同一套指针输入，只把控件换成"按钮 + 样式名"或"切换按钮 + 勾选"。
    const auto build = [](Element control, bool pressed) {
        Dispatcher dispatcher;
        Reconciler reconciler;
        Ref<Widget> root = reconciler.mount(Column().children({control}), dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
        jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
        REQUIRE(root->children().size() == 1);
        const jewel::Rect box = root->children().front()->layoutBounds();
        InputRouter router(*root);
        const jewel::Point centre{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
        router.pointerMove(centre);
        if (pressed) {
            router.pointerDown(centre);
        }
        jewel::detail::SceneBuildOptions options;
        options.viewport = {240.0f, 80.0f};
        jewel::detail::SceneComposer composer;
        return composer.build(*root, options);
    };
    const auto sameAsButton = [&](const char* what, const Element& button,
                                  const Element& toggle, bool pressed) {
        const jewel::render::SceneSnapshot buttonScene = build(button, pressed);
        const jewel::render::SceneSnapshot toggleScene = build(toggle, pressed);
        INFO(what);
        CHECK(entries(toggleScene) == entries(buttonScene));
        // 标签色同样由按钮实现决定：描边式 `primary`、色调式 `on-secondary-container`。
        REQUIRE_FALSE(glyphColors(buttonScene).empty());
        CHECK(glyphColors(toggleScene) == glyphColors(buttonScene));
    };

    const std::string outlined = "outlined";
    const std::string tonal = "tonal";
    for (const bool pressed : {false, true}) {
        sameAsButton(pressed ? "unchecked pressed" : "unchecked hovered",
                     Button("收藏") | jewel::properties::Variant << outlined,
                     ToggleButton("收藏")
                         | jewel::properties::IsChecked << false,
                     pressed);
        sameAsButton(pressed ? "checked pressed" : "checked hovered",
                     Button("收藏") | jewel::properties::Variant << tonal,
                     ToggleButton("收藏")
                         | jewel::properties::IsChecked << true,
                     pressed);
    }
}

TEST_CASE("Pressing a button morphs its shape and grows a ripple from the press point",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({Button("保存") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    REQUIRE(root->children().size() == 1);
    Widget* button = root->children().front().get();
    const jewel::Rect box = button->layoutBounds();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    const auto gradientFills = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            // 水波纹是径向渐变（软边），状态蒙版与容器都是纯色——用它区分两者。
            if (item.paint == ShapePaint::Fill && item.brush.asRadialGradient() != nullptr) {
                ++count;
            }
        }
        return count;
    };
    const auto containerRadius = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill && item.brush.flatColor().has_value()) {
                return jewel::detail::describeShape(item.shape).radii.topLeft;
            }
        }
        return 0.0f;
    };

    const auto idle = composer.build(*root, options);
    REQUIRE(gradientFills(idle) == 0);
    const float idleRadius = containerRadius(idle);

    // 按下：圆角收紧（M3 Expressive 的形状变形），并且长出一层水波纹填充。
    InputRouter router(*root);
    const jewel::Point press{box.x + 12.0f, box.y + box.height * 0.5f};
    router.pointerDown(press);
    const auto pressed = composer.build(*root, options);
    const float pressedRadius = containerRadius(pressed);
    CHECK(pressedRadius < idleRadius);
    CHECK(gradientFills(pressed) == 1);

    // 松开：水波纹淡出，圆角回到药丸。
    router.pointerUp(press);
    const auto released = composer.build(*root, options);
    CHECK(gradientFills(released) == 0);
    CHECK(containerRadius(released) == Catch::Approx(idleRadius));
}

TEST_CASE("A cancelled press puts the button back without clicking", "[controls]") {
    using jewel::render::ShapePaint;

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({Button("保存") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    REQUIRE(root->children().size() == 1);
    auto* button = dynamic_cast<Button*>(root->children().front().get());
    REQUIRE(button != nullptr);
    int clicks = 0;
    button->onClick([&clicks](const jewel::RoutedEventArgs&) { ++clicks; });
    const jewel::Rect box = button->layoutBounds();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    const auto gradientFills = [](const jewel::render::SceneSnapshot& scene) {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill && item.brush.asRadialGradient() != nullptr) {
                ++count;
            }
        }
        return count;
    };
    const auto containerRadius = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill && item.brush.flatColor().has_value()) {
                return jewel::detail::describeShape(item.shape).radii.topLeft;
            }
        }
        return 0.0f;
    };

    const jewel::render::SceneSnapshot idle = composer.build(*root, options);
    const float idleRadius = containerRadius(idle);

    InputRouter router(*root);
    const jewel::Point press{box.x + 12.0f, box.y + box.height * 0.5f};
    router.pointerDown(press);
    CHECK(gradientFills(composer.build(*root, options)) == 1);

    // 按下的这一次没等到抬起就结束了（松手在窗口外、捕获被系统收走）：按下态收回去、
    // 水波纹退掉，而且不算一次点击。
    router.pointerCancel(press);
    const jewel::render::SceneSnapshot cancelled = composer.build(*root, options);
    CHECK(gradientFills(cancelled) == 0);
    CHECK(containerRadius(cancelled) == Catch::Approx(idleRadius));
    CHECK(clicks == 0);

    // 取消之后才到的抬起同样不算点击。
    router.pointerUp(press);
    CHECK(clicks == 0);
}

TEST_CASE("A ripple grows from the press point toward the centre", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Button>(Button::typeTag(), "Button");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({Button("保存") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    REQUIRE(root->children().size() == 1);
    const jewel::Rect box = root->children().front()->layoutBounds();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    // 水波纹是唯一带径向渐变的填充；它的相对中心与半径就是"长到哪里"。
    const auto ripple = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint != ShapePaint::Fill) {
                continue;
            }
            if (const jewel::RadialGradientBrush* brush = item.brush.asRadialGradient();
                brush != nullptr) {
                return *brush;
            }
        }
        return jewel::RadialGradientBrush{};
    };

    // 按在按钮左端而不是正中：波纹的圆心应当从那里出发，再向按钮中心收。
    InputRouter router(*root);
    const jewel::Point press{box.x + 8.0f, box.y + box.height * 0.5f};
    router.pointerDown(press);
    scheduler.advance(std::chrono::milliseconds(60));
    const jewel::RadialGradientBrush early = ripple(composer.build(*root, options));
    REQUIRE_FALSE(early.stops.empty());
    REQUIRE(early.stops.size() == 3);
    CHECK(early.center.x < 0.5f);

    scheduler.advance(std::chrono::milliseconds(240));
    const jewel::RadialGradientBrush later = ripple(composer.build(*root, options));
    REQUIRE_FALSE(later.stops.empty());
    CHECK(later.center.x > early.center.x);
    CHECK(later.radius.width > early.radius.width);
    CHECK(later.radius.height > early.radius.height);
}

TEST_CASE("A tap that ends in the same frame still shows a ripple", "[controls]") {
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Button>(Button::typeTag(), "Button");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({Button("保存") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    REQUIRE(root->children().size() == 1);
    const jewel::Rect box = root->children().front()->layoutBounds();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    const auto alpha = [&composer, &options, &root]() {
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint != jewel::render::ShapePaint::Fill) {
                continue;
            }
            if (const jewel::RadialGradientBrush* brush = item.brush.asRadialGradient();
                brush != nullptr && !brush->stops.empty()) {
                return brush->stops.front().color.a;
            }
        }
        return 0.0f;
    };

    // 按下与松开落在同一帧里（消息合并、脚本化点击都会这样）：一帧都不能白过。
    InputRouter router(*root);
    const jewel::Point press{box.x + box.width * 0.5f, box.y + box.height * 0.5f};
    router.pointerDown(press);
    router.pointerUp(press);

    float peak = 0.0f;
    for (int frame = 0; frame < 40; ++frame) {
        peak = (std::max)(peak, alpha());
        scheduler.advance(std::chrono::milliseconds(10));
    }
    // 松手后仍应看到接近满强度的波纹再淡出。
    CHECK(peak > 0.08f);
    // 淡出之后必须彻底消失，不能留在画面上。
    scheduler.advance(std::chrono::milliseconds(600));
    CHECK(alpha() == 0.0f);
}

namespace {

// 一帧里画出的水波纹：径向渐变所在的形状、控件本地坐标下的圆心与圆心处的 alpha。
// 状态蒙版与容器都是纯色，只有水波纹用径向渐变，因此它在一张绘制列表里是唯一的。
struct RippleSample {
    bool found = false;  ///< 这一帧有没有画出水波纹。
    jewel::Rect box;     ///< 径向渐变所在形状的本地矩形：按钮是整个容器，分段按钮是某一段。
    jewel::Point centre; ///< 换算到控件本地坐标的圆心。
    float alpha = 0.0f;  ///< 圆心处的 alpha（`kPressAlpha` × 淡入进度）。
};

RippleSample sampleRipple(jewel::Widget& control) {
    RippleSample sample;
    jewel::PaintContext context{
        jewel::Size{control.localBounds().width, control.localBounds().height}};
    jewel::detail::paintWidget(control, context);
    const jewel::DisplayList list = context.finish();
    for (std::size_t index = 0; index < list.size(); ++index) {
        const jewel::PaintCommand& command = list[index];
        if (command.kind != jewel::PaintCommandKind::Shape || command.stroked ||
            command.brush.isNone()) {
            continue;
        }
        const jewel::RadialGradientBrush* gradient = command.brush.asRadialGradient();
        if (gradient == nullptr) {
            continue;
        }
        sample.found = true;
        sample.box = jewel::detail::describeShape(command.shape).localBounds;
        // 渐变画刷的圆心是形状本地坐标下的比例，乘回矩形的尺寸就是 DIP。
        sample.centre = jewel::Point{sample.box.x + gradient->center.x * sample.box.width,
                                     sample.box.y + gradient->center.y * sample.box.height};
        sample.alpha = gradient->stops.empty() ? 0.0f : gradient->stops.front().color.a;
        break;
    }
    return sample;
}

// 按钮、芯片、图标按钮与分段按钮挂在同一棵带时钟的树上：四者共用同一份交互反馈实现，
// 测试也就用同一棵树、同一个路由器按下去，逐项对齐。
Ref<Widget> mountFeedbackScene(Dispatcher& dispatcher, Reconciler& reconciler,
                               ClockedColumn& host) {
    host.children({
        Button("Save") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left,
        Chip("Assist") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left,
        SegmentedButton()
            | jewel::properties::Items << std::vector<std::string>{"Day", "Week", "Month"},
        IconButton() | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left,
    });
    return reconciler.mount(host, dispatcher);
}

// 布局会被选中段的对勾重新分配宽度（段宽变了），每次按下/松开之后都要重排一次。
void layoutFeedbackScene(Widget& root) {
    jewel::detail::measureWidget(root, jewel::Size{360.0f, 240.0f});
    jewel::detail::arrangeWidget(root, jewel::Rect{0.0f, 0.0f, 360.0f, 240.0f});
}

} // namespace

TEST_CASE("A ripple starts at the press point on a button, a chip, an icon button and every "
          "segment",
          "[controls]") {
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Button>(Button::typeTag(), "Button");
    registry.add<Chip>(Chip::typeTag(), "Chip");
    registry.add<SegmentedButton>(SegmentedButton::typeTag(), "SegmentedButton");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    Ref<Widget> root = mountFeedbackScene(dispatcher, reconciler, host);
    REQUIRE(root);
    layoutFeedbackScene(*root);
    REQUIRE(root->children().size() == 4);
    Widget* button = root->children()[0].get();
    Widget* chip = root->children()[1].get();
    auto* segmented = dynamic_cast<SegmentedButton*>(root->children()[2].get());
    REQUIRE(segmented != nullptr);
    Widget* iconButton = root->children()[3].get();

    InputRouter router(*root);
    // 按在左边缘往内 6 DIP 处：圆心若被算到容器中心，这里会差出半个容器宽（几十 DIP）。
    // 1 ms 之后取样：圆心朝容器中心挪了不到 1% 的距离，量到的就是按点本身。
    const auto pressAndSample = [&](Widget& control, jewel::Point point) {
        router.pointerMove(point);
        router.pointerDown(point);
        scheduler.advance(std::chrono::milliseconds(1));
        const RippleSample sample = sampleRipple(control);
        router.pointerUp(point);
        // 让这一下彻底淡完，下一次取样才不会被上一段的波纹抢先。
        scheduler.advance(std::chrono::milliseconds(600));
        layoutFeedbackScene(*root);
        return sample;
    };
    const auto checkCentre = [](const RippleSample& sample, jewel::Point expected) {
        REQUIRE(sample.found);
        CHECK(sample.centre.x == Catch::Approx(expected.x).margin(0.6f));
        CHECK(sample.centre.y == Catch::Approx(expected.y).margin(0.6f));
    };

    // 按钮与芯片是参照：按点就是圆心。
    const jewel::Rect buttonBox = button->layoutBounds();
    INFO("button");
    checkCentre(pressAndSample(*button, jewel::Point{buttonBox.x + 6.0f,
                                                     buttonBox.y + buttonBox.height * 0.5f}),
                jewel::Point{6.0f, buttonBox.height * 0.5f});
    const jewel::Rect chipBox = chip->layoutBounds();
    INFO("chip");
    checkCentre(pressAndSample(*chip, jewel::Point{chipBox.x + 6.0f,
                                                   chipBox.y + chipBox.height * 0.5f}),
                jewel::Point{6.0f, chipBox.height * 0.5f});
    // 图标按钮同样是整块容器一个按点，边缘按下时圆心也在边缘。
    const jewel::Rect iconBox = iconButton->layoutBounds();
    INFO("icon button");
    checkCentre(pressAndSample(*iconButton, jewel::Point{iconBox.x + 6.0f,
                                                         iconBox.y + iconBox.height * 0.5f}),
                jewel::Point{6.0f, iconBox.height * 0.5f});

    // 分段按钮逐段来一遍：波纹必须落在被按下的那一段里，圆心是这一段本地坐标下的按点。
    const jewel::Rect segBox = segmented->layoutBounds();
#if defined(JEWEL_DESIGN_IS_EVERYDAY)
    const float segmentWidth = segBox.width / 3.0f;
    REQUIRE(segmentWidth > 0.0f);
    for (int index = 0; index < 3; ++index) {
        const float segmentX = static_cast<float>(index) * segmentWidth;
        const jewel::Point press{segBox.x + segmentX + 6.0f,
                                 segBox.y + segBox.height * 0.5f};
        const RippleSample sample = pressAndSample(*segmented, press);
        INFO("segment " << index);
        REQUIRE(sample.found);
        CHECK(sample.box.x == Catch::Approx(segmentX).margin(0.5f));
        CHECK(sample.centre.x == Catch::Approx(segmentX + 6.0f).margin(0.6f));
        CHECK(sample.centre.y == Catch::Approx(segBox.height * 0.5f).margin(0.6f));
    }
#else
    for (int index = 0; index < 3; ++index) {
        const std::vector<jewel::Rect> boxes = segmentBoxes(*segmented);
        REQUIRE(boxes.size() == 3);
        const jewel::Rect& segment = boxes[static_cast<std::size_t>(index)];
        const jewel::Point press{segBox.x + segment.x + 6.0f,
                                 segBox.y + segment.height * 0.5f};
        const RippleSample sample = pressAndSample(*segmented, press);
        INFO("segment " << index);
        REQUIRE(sample.found);
        CHECK(sample.box.x == Catch::Approx(segment.x).margin(0.5f));
        CHECK(sample.centre.x == Catch::Approx(segment.x + 6.0f).margin(0.6f));
        CHECK(sample.centre.y == Catch::Approx(segment.height * 0.5f).margin(0.6f));
    }
#endif
}

TEST_CASE("A press starts the ripple on the press frame for a button, a chip, an icon button "
          "and a segmented button",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Button>(Button::typeTag(), "Button");
    registry.add<Chip>(Chip::typeTag(), "Chip");
    registry.add<SegmentedButton>(SegmentedButton::typeTag(), "SegmentedButton");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    Ref<Widget> root = mountFeedbackScene(dispatcher, reconciler, host);
    REQUIRE(root);
    layoutFeedbackScene(*root);
    REQUIRE(root->children().size() == 4);
    Widget* button = root->children()[0].get();
    Widget* chip = root->children()[1].get();
    auto* segmented = dynamic_cast<SegmentedButton*>(root->children()[2].get());
    REQUIRE(segmented != nullptr);
    Widget* iconButton = root->children()[3].get();

    InputRouter router(*root);
    // 按下这一帧 `InteractionFeedback::pressed()` 就把两条水波纹动画交给了时钟（涨满与
    // 淡入）——它不需要等下一次状态变化或绘制。共享的 Material 曲线在 0 处是透明的，
    // 所以按下那一帧的像素还是空的；再过 1 ms，淡入量必须正好是 1/105——如果动画被推迟
    // 到下一帧才启动，这里读到的仍然是 0。16 ms（一帧）后同理是 16/105。
    const auto checkPressFrame = [&](Widget& control, jewel::Point point) {
        router.pointerMove(point);
        router.pointerDown(point);
        CHECK_FALSE(sampleRipple(control).found);
        scheduler.advance(std::chrono::milliseconds(1));
        const RippleSample oneMillisecond = sampleRipple(control);
        router.pointerUp(point);
        scheduler.advance(std::chrono::milliseconds(600));
        layoutFeedbackScene(*root);
        return oneMillisecond;
    };
    const float fadeAtOneMillisecond = 0.12f * 1.0f / 105.0f;
    const auto checkTimeline = [fadeAtOneMillisecond](const RippleSample& sample,
                                                      jewel::Point press) {
        REQUIRE(sample.found);
        CHECK(sample.alpha == Catch::Approx(fadeAtOneMillisecond).margin(0.0002f));
        // 圆心就在按点上（1 ms 里朝容器中心挪了不到 1%）。
        CHECK(sample.centre.x == Catch::Approx(press.x).margin(0.6f));
    };

    const jewel::Rect buttonBox = button->layoutBounds();
    INFO("button");
    checkTimeline(checkPressFrame(*button, jewel::Point{buttonBox.x + 6.0f,
                                                        buttonBox.y + buttonBox.height * 0.5f}),
                  jewel::Point{6.0f, buttonBox.height * 0.5f});
    const jewel::Rect chipBox = chip->layoutBounds();
    INFO("chip");
    checkTimeline(checkPressFrame(*chip, jewel::Point{chipBox.x + 6.0f,
                                                      chipBox.y + chipBox.height * 0.5f}),
                  jewel::Point{6.0f, chipBox.height * 0.5f});
    const jewel::Rect iconFrameBox = iconButton->layoutBounds();
    INFO("icon button");
    checkTimeline(checkPressFrame(*iconButton,
                                  jewel::Point{iconFrameBox.x + 6.0f,
                                               iconFrameBox.y + iconFrameBox.height * 0.5f}),
                  jewel::Point{6.0f, iconFrameBox.height * 0.5f});
    const std::vector<jewel::Rect> boxes = segmentBoxes(*segmented);
    REQUIRE(boxes.size() == 3);
    const jewel::Rect segBox = segmented->layoutBounds();
    INFO("segment 0");
    checkTimeline(checkPressFrame(*segmented, jewel::Point{segBox.x + boxes[0].x + 6.0f,
                                                           segBox.y + boxes[0].height * 0.5f}),
                  jewel::Point{boxes[0].x + 6.0f, boxes[0].height * 0.5f});
}

TEST_CASE("A tap on a segmented button still shows its ripple in the pressed segment",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<SegmentedButton>(SegmentedButton::typeTag(), "SegmentedButton");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({SegmentedButton()
                       | jewel::properties::Items << std::vector<std::string>{"Day", "Week", "Month"}});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    layoutFeedbackScene(*root);
    REQUIRE(root->children().size() == 1);
    auto* segmented = dynamic_cast<SegmentedButton*>(root->children()[0].get());
    REQUIRE(segmented != nullptr);
    const std::vector<jewel::Rect> boxes = segmentBoxes(*segmented);
    REQUIRE(boxes.size() == 3);

    // 按下与松开落在同一帧里（消息合并、脚本化点击都会这样）：波纹不属于"按着的那一段"
    // 这一刻的 `pressedIndex`，松开后它还要在原处补到满强度再淡出，否则快速点击什么都看不到。
    InputRouter router(*root);
    const jewel::Rect segBox = segmented->layoutBounds();
    const jewel::Point press{segBox.x + boxes[1].x + 10.0f,
                             segBox.y + boxes[1].height * 0.5f};
    router.pointerDown(press);
    router.pointerUp(press);

    float peak = 0.0f;
    jewel::Rect rippleBox;
    for (int frame = 0; frame < 40; ++frame) {
        const RippleSample sample = sampleRipple(*segmented);
        if (sample.found && sample.alpha > peak) {
            peak = sample.alpha;
            rippleBox = sample.box;
        }
        scheduler.advance(std::chrono::milliseconds(10));
    }
    // 松手后仍应看到接近满强度的波纹再淡出。
    CHECK(peak > 0.08f);
    // 波纹留在按下时那一段里：松手换了选中段、段宽重新分配（对勾挪到第 2 段），但波纹
    // 只跟着"第 2 段"这块几何走，不会跳到第一段或整条控件上。
    const std::vector<jewel::Rect> afterTap = segmentBoxes(*segmented);
    REQUIRE(afterTap.size() == 3);
    CHECK(rippleBox.x == Catch::Approx(afterTap[1].x).margin(0.5f));
    // 淡出之后必须彻底消失，不能留在画面上。
    scheduler.advance(std::chrono::milliseconds(600));
    CHECK_FALSE(sampleRipple(*segmented).found);
}

TEST_CASE("Losing focus mid-pulse removes the ring instead of leaving it behind",
          "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    jewel::anim::AnimationScheduler scheduler;
    gScheduler = &scheduler;
    struct ClockGuard {
        ~ClockGuard() { gScheduler = nullptr; }
    } guard;

    Dispatcher dispatcher;
    jewel::detail::WidgetFactoryRegistry registry;
    registry.add<Button>(Button::typeTag(), "Button");
    registry.add<ToggleSwitch>(ToggleSwitch::typeTag(), "ToggleSwitch");
    registry.add<ClockedColumn>(ClockedColumn::typeTag(), "ClockedColumn");
    Reconciler reconciler(registry);
    ClockedColumn host(dispatcher);
    host.children({Element(Button("保存")), Element(ToggleSwitch())});
    Ref<Widget> root = reconciler.mount(host, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 160.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 160.0f});
    REQUIRE(root->children().size() == 2);
    Widget* button = root->children()[0].get();
    Widget* toggle = root->children()[1].get();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 160.0f};
    jewel::detail::SceneComposer composer;
    // 场景里的描边只有焦点环一种（填充按钮没有轮廓，开关的轮廓走 Border）。
    const auto ringCount = [&composer, &options, &root]() {
        std::size_t count = 0;
        for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
            if (item.paint == ShapePaint::Stroke) {
                ++count;
            }
        }
        return count;
    };

    // 焦点环的出现是一段几百毫秒的脉冲：在它跑完之前就失焦，那条动画不能留在队列里
    // 把刚清零的进度又推回去——否则环会一直停在画面上（tab 快速掠过时最明显）。
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*button));
    scheduler.advance(std::chrono::milliseconds(80));
    CHECK(ringCount() == 1);

    router.focus().clear();
    CHECK(ringCount() == 0);
    // 关键：脉冲跑完也不能把环画回来。
    scheduler.advance(std::chrono::seconds(1));
    CHECK(ringCount() == 0);

    // 开关同一套：脉冲中途把焦点交给别的控件，它的环同样必须消失。
    REQUIRE(router.focus().focus(*toggle));
    scheduler.advance(std::chrono::milliseconds(80));
    CHECK(ringCount() == 1);
    REQUIRE(router.focus().focus(*button));
    scheduler.advance(std::chrono::seconds(1));
    // 只剩按钮自己的环。
    CHECK(ringCount() == 1);
    router.focus().clear();
    scheduler.advance(std::chrono::seconds(1));
    CHECK(ringCount() == 0);

    // 禁用时也不该留下环：焦点可能还挂在控件上（它刚被禁用），但禁用控件不该再显示
    // 键盘焦点指示。
    REQUIRE(router.focus().focus(*button));
    scheduler.advance(std::chrono::seconds(1));
    CHECK(ringCount() == 1);
    static_cast<Button*>(button)->enabled(false);
    CHECK(ringCount() == 0);
}

TEST_CASE("A focused button draws the MD3 focus ring outside its container", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    using jewel::render::ShapePaint;

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().children({Button("保存") | jewel::properties::HorizontalAlignment << jewel::HorizontalAlignment::Left}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{240.0f, 80.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 240.0f, 80.0f});
    REQUIRE(root->children().size() == 1);
    Widget* button = root->children().front().get();

    jewel::detail::SceneBuildOptions options;
    options.viewport = {240.0f, 80.0f};
    jewel::detail::SceneComposer composer;
    const auto ring = [](const jewel::render::SceneSnapshot& scene)
        -> std::optional<jewel::render::ShapeItem> {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Stroke) {
                return item;
            }
        }
        return std::nullopt;
    };

    CHECK_FALSE(ring(composer.build(*root, options)).has_value());

    // 聚焦：环就是容器那一条轮廓，靠描边自己的外扩偏移落在外面——不改几何、不做变换，
    // 所以距离场始终是解析的，边缘不会因为 CPU 展宽而长出锯齿。
    InputRouter router(*root);
    REQUIRE(router.focus().focus(*button));
    const std::optional<jewel::render::ShapeItem> focused = ring(composer.build(*root, options));
    REQUIRE(focused.has_value());
    CHECK(focused->stroke.offset == Catch::Approx(3.5f));
    CHECK(focused->stroke.width == Catch::Approx(3.0f));
    // 容器自身的条目也是从场景里取的：两处用同一套坐标，不受布局盒与局部坐标差异影响。
    const auto containerBounds = [](const jewel::render::SceneSnapshot& scene) {
        for (const jewel::render::ShapeItem& item : scene.items) {
            if (item.paint == ShapePaint::Fill) {
                return item.shape.bounds();
            }
        }
        return jewel::Rect{};
    };
    const jewel::Rect box = containerBounds(composer.build(*root, options));
    CHECK(focused->shape.bounds().width == Catch::Approx(box.width));
    CHECK(focused->shape.bounds().height == Catch::Approx(box.height));
    // 描边带的外沿确实伸出去了（偏移 3.5 + 半线宽 1.5）。
    CHECK(focused->stroke.outerExtent() == Catch::Approx(5.0f));

    // 失焦：环消失。
    router.focus().clear();
    CHECK_FALSE(ring(composer.build(*root, options)).has_value());
}


TEST_CASE("A text button keeps the narrower MD3 horizontal padding", "[controls]") {
    JEWEL_SKIP_UNLESS_MD3();
    // MD3 的 text button 是 12 DIP 的 leading/trailing space，其余变体 24 DIP。
    // 同一个标签因此更窄，差值正好是两侧各 12 DIP。
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto width = [&](std::string variant) {
        // 标签要足够长，否则两种变体都被 `kMinWidth` 夹到同一个下限，差值就看不出来。
        Ref<Widget> root = reconciler.mount(
            Column().children({Button("A label wide enough to measure")
                                   | jewel::properties::Variant << variant}),
            dispatcher);
        REQUIRE(root);
        jewel::detail::measureWidget(*root, jewel::Size{400.0f, 80.0f});
        return root->desiredSize().width;
    };
    const float filled = width(std::string("filled"));
    const float text = width(std::string("text"));
    CHECK(std::abs((filled - text) - 24.0f) < 0.5f);
}

TEST_CASE("An image control measures to its bitmap and relayouts only on a new bitmap",
          "[controls]") {
    const std::vector<std::uint8_t> pixels(8 * 4 * 4, 255);
    const jewel::Bitmap bitmap = jewel::Bitmap::fromPixels(jewel::Size{8.0f, 4.0f}, pixels);
    REQUIRE_FALSE(bitmap.isEmpty());

    // 位图构造默认自动：放得下保持原尺寸，放不下等比缩小。
    jewel::Image image{bitmap};
    CHECK(image.naturalSize() == (jewel::Size{8.0f, 4.0f}));
    CHECK(image.source().stretch == jewel::Stretch::Auto);

    const std::uint64_t measure = image.measureVersion();
    const std::uint64_t paint = image.paintVersion();

    // 拉伸、平铺与色调都是画刷的字段：改它们只重绘，不重新测量。
    jewel::ImageBrush brush = image.source();
    brush.stretch = jewel::Stretch::Uniform;
    brush.tile = jewel::TileMode::Mirror;
    image.source(brush);
    CHECK(image.paintVersion() > paint);
    CHECK(image.measureVersion() == measure);

    // 换一张尺寸不同的位图才需要重新测量。
    const std::vector<std::uint8_t> larger(16 * 8 * 4, 255);
    brush.image = jewel::Bitmap::fromPixels(jewel::Size{16.0f, 8.0f}, larger);
    image.source(brush);
    CHECK(image.measureVersion() > measure);
    CHECK(image.naturalSize() == (jewel::Size{16.0f, 8.0f}));
}

TEST_CASE("Content property mounts and updates through the content host", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto findKey = [](const auto& self, const Widget& widget,
                            std::string_view key) -> const Widget* {
        if (std::string_view(widget.key()) == key) {
            return &widget;
        }
        for (const Ref<Widget>& child : widget.children()) {
            if (child != nullptr) {
                if (const Widget* found = self(self, *child, key); found != nullptr) {
                    return found;
                }
            }
        }
        return nullptr;
    };
    const Element first = TextBlock("first") | jewel::properties::Key << "first";
    const Element viewerElement = jewel::ScrollViewer() | jewel::properties::Content
        << (Column() | jewel::properties::Children << jewel::Elements{first});
    auto root = reconciler.mount(viewerElement, dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{320.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 320.0f, 200.0f});
    CHECK(findKey(findKey, *root, "first") != nullptr);
    CHECK(dynamic_cast<jewel::ScrollViewer&>(*root).scrollExtent().height > 0.0f);

    const Element second = TextBlock("second") | jewel::properties::Key << "second";
    reconciler.reconcile(jewel::ScrollViewer() | jewel::properties::Content
                             << (Column() | jewel::properties::Children
                                 << jewel::Elements{second}),
                         *root);
    CHECK(findKey(findKey, *root, "first") == nullptr);
    CHECK(findKey(findKey, *root, "second") != nullptr);

    auto card = reconciler.mount(Card() | jewel::properties::Content << first, dispatcher);
    REQUIRE(card);
    REQUIRE(card->children().size() == 1);
    CHECK(card->children().front()->key() == "first");
    reconciler.reconcile(Card() | jewel::properties::Content << second, *card);
    REQUIRE(card->children().size() == 1);
    CHECK(card->children().front()->key() == "second");
}
