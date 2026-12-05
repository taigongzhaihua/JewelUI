// 控件交互状态（设计 05 §7.1、设计 08 §5.5）：Normal / PointerOver / Pressed / Focused /
// Disabled 的判定顺序、禁用态对所有指针状态的压制，以及状态变化必须让画面失效。
//
// 状态由路由器推出（悬停与捕获）而不是控件自己记录，因此用例通过真实的路由事件来驱动，
// 不新增测试专用后门。

#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "ui/animation_internal.hpp"
#include "ui/reconciler.hpp"

using jewel::Button;
using jewel::Column;
using jewel::ControlState;
using jewel::Dispatcher;
using jewel::Element;
using jewel::InputRouter;
using jewel::Point;
using jewel::Ref;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

// 两个上下排列的按钮。`root` 是唯一所有者，按钮用裸指针借用：`Ref<T>(T*)` 会接管
// 所有权，用 `get()` 出来的指针再包一层会重复释放。
struct StatePage {
    Ref<Widget> root;
    Button* top = nullptr;
    Button* bottom = nullptr;
};

StatePage mountButtons(Dispatcher& dispatcher, Reconciler& reconciler) {
    const Element tree = Column().spacing(0.0f).children({Element(Button("A")), Element(Button("B"))});
    StatePage page;
    page.root = reconciler.mount(tree, dispatcher);
    REQUIRE(page.root);
    jewel::detail::measureWidget(*page.root, jewel::Size{200.0f, 200.0f});
    jewel::detail::arrangeWidget(*page.root, jewel::Rect{0.0f, 0.0f, 200.0f, 200.0f});

    REQUIRE(page.root->children().size() == 2);
    page.top = dynamic_cast<Button*>(page.root->children()[0].get());
    page.bottom = dynamic_cast<Button*>(page.root->children()[1].get());
    REQUIRE(page.top != nullptr);
    REQUIRE(page.bottom != nullptr);
    return page;
}

Point centerOf(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return Point{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f};
}

} // namespace

TEST_CASE("Pointer states drive the control state in order", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    // 关掉焦点，用例只看指针阶梯；焦点在下一个用例里单独覆盖。
    page.top->focusable(false);
    page.bottom->focusable(false);
    InputRouter router(*page.root);
    CHECK(page.top->controlState() == ControlState::Normal);

    // 悬停：指针进入按钮范围。
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->isPointerOver());
    CHECK(page.top->controlState() == ControlState::PointerOver);

    // 按下：捕获目标就是被按下的控件，状态优先于悬停。
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->isPressed());
    CHECK(page.top->controlState() == ControlState::Pressed);

    // 抬起后回到悬停态。
    router.pointerUp(centerOf(*page.top));
    CHECK_FALSE(page.top->isPressed());
    CHECK(page.top->controlState() == ControlState::PointerOver);

    // 离开到另一个按钮：前者归零，后者悬停。
    router.pointerMove(centerOf(*page.bottom));
    CHECK_FALSE(page.top->isPointerOver());
    CHECK(page.top->controlState() == ControlState::Normal);
    CHECK(page.bottom->controlState() == ControlState::PointerOver);
}

TEST_CASE("Focus is the fallback state when no pointer state applies", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 键盘/程序化焦点：按钮亮起焦点环，与指针无关。
    REQUIRE(router.focus().focus(*page.bottom));
    CHECK(page.bottom->isFocused());
    CHECK(page.bottom->controlState() == ControlState::Focused);

    // 悬停压过焦点。
    router.pointerMove(centerOf(*page.bottom));
    CHECK(page.bottom->controlState() == ControlState::PointerOver);
    router.pointerMove(Point{190.0f, 190.0f});
    CHECK(page.bottom->controlState() == ControlState::Focused);

    // 按下压过悬停；鼠标点击既不夺走也不给按钮键盘焦点，焦点因此留在这里。
    router.pointerDown(centerOf(*page.bottom));
    CHECK(page.bottom->controlState() == ControlState::Pressed);
    CHECK(page.bottom->isFocused());
    router.pointerUp(centerOf(*page.bottom));
    CHECK(page.bottom->controlState() == ControlState::PointerOver);

    // 移开指针后露出底下的焦点态：点击没有把它弄丢。
    router.pointerMove(Point{190.0f, 190.0f});
    CHECK(page.bottom->isFocused());
    CHECK(page.bottom->controlState() == ControlState::Focused);
}

TEST_CASE("Only input controls take focus from a pointer press", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Column().spacing(0.0f).children({Element(jewel::TextBox()), Element(Button("Go"))}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{200.0f, 200.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 200.0f, 200.0f});
    REQUIRE(root->children().size() == 2);
    auto* box = dynamic_cast<jewel::TextBox*>(root->children()[0].get());
    auto* button = dynamic_cast<Button*>(root->children()[1].get());
    REQUIRE(box != nullptr);
    REQUIRE(button != nullptr);
    InputRouter router(*root);

    // 输入控件：点击就聚焦，否则没法打字。
    CHECK(box->isFocusOnPress());
    router.pointerDown(centerOf(*box));
    CHECK(box->isFocused());
    router.pointerUp(centerOf(*box));

    // 按钮不接管鼠标焦点，但点击别处会结束正在进行的编辑。
    CHECK_FALSE(button->isFocusOnPress());
    router.pointerDown(centerOf(*button));
    CHECK_FALSE(button->isFocused());
    CHECK_FALSE(box->isFocused());
    CHECK(router.focus().focused() == nullptr);
    router.pointerUp(centerOf(*button));
}

TEST_CASE("A disabled control ignores every pointer state", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->controlState() == ControlState::PointerOver);

    page.top->enabled(false);
    // 禁用压过悬停与按下：即便指针仍在上面，状态也只有一个答案。
    CHECK(page.top->controlState() == ControlState::Disabled);
    // 禁用控件对输入透明，按下命中的是父级并产生捕获；必须释放，否则悬停会被冻结在
    // 捕获目标上（路由器的既有语义）。
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->controlState() == ControlState::Disabled);
    router.pointerUp(centerOf(*page.top));

    // 禁用的控件也拿不到焦点。
    CHECK_FALSE(router.focus().focus(*page.top));

    page.top->enabled(true);
    // 禁用期间指针命中的是父级，所以恢复启用后要先重新悬停。
    CHECK(page.top->controlState() == ControlState::Normal);
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->controlState() == ControlState::PointerOver);
}

TEST_CASE("State changes invalidate the paint channel", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 悬停由路由器通知失效：控件本身没有 setter 可以忘记这件事。
    const std::uint64_t beforeHover = page.top->paintVersion();
    router.pointerMove(centerOf(*page.top));
    CHECK(page.top->paintVersion() > beforeHover);

    const std::uint64_t beforePress = page.top->paintVersion();
    router.pointerDown(centerOf(*page.top));
    CHECK(page.top->paintVersion() > beforePress);

    // 启用状态走属性键，只失效绘制。
    const std::uint64_t beforeDisable = page.top->paintVersion();
    const std::uint64_t measureBefore = page.top->measureVersion();
    page.top->enabled(false);
    CHECK(page.top->paintVersion() > beforeDisable);
    CHECK(page.top->measureVersion() == measureBefore);
}

TEST_CASE("The state layer fades in and out instead of jumping", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);
    const float hover = page.top->theme().stateLayerOpacity(jewel::style::StateLayer::Hover);

    // 对齐目标：绘制时才把目标切到"悬停"，此时过渡从 0 开始。
    router.pointerMove(centerOf(*page.top));
    page.top->updateStateLayerTarget();
    CHECK(page.top->isStateLayerAnimating());
    CHECK(page.top->stateLayerOpacity() == Catch::Approx(0.0f));

    // 推进一小段：既没到目标，也不该还停在 0。
    jewel::detail::advanceControlAnimations(0.05f);
    const float midway = page.top->stateLayerOpacity();
    CHECK(midway > 0.0f);
    CHECK(midway < hover);
    CHECK(page.top->isStateLayerAnimating());

    // 推进到底：停在主题 token 上，并且不再要求下一帧。
    jewel::detail::advanceControlAnimations(1.0f);
    CHECK(page.top->stateLayerOpacity() == Catch::Approx(hover));
    CHECK_FALSE(page.top->isStateLayerAnimating());
    CHECK_FALSE(jewel::detail::hasActiveControlAnimations());

    // 指针离开后反向过渡，终点回到 0。
    router.pointerMove(Point{190.0f, 190.0f});
    page.top->updateStateLayerTarget();
    CHECK(page.top->isStateLayerAnimating());
    jewel::detail::advanceControlAnimations(1.0f);
    CHECK(page.top->stateLayerOpacity() == Catch::Approx(0.0f));
}

TEST_CASE("Hit testing follows the rounded surface, not its box", "[controlstate]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const StatePage page = mountButtons(dispatcher, reconciler);
    InputRouter router(*page.root);

    // 药丸按钮的左上角落在圆角之外：那一小块属于矩形但不属于画面。
    const jewel::Rect bounds = page.top->layoutBounds();
    const Point corner{bounds.x + 1.0f, bounds.y + 1.0f};
    CHECK_FALSE(page.top->hitTest(corner).inside);
    router.pointerDown(corner);
    CHECK_FALSE(page.top->isPressed());
    CHECK_FALSE(router.isCaptured(*page.top));

    // 标签区域的中心仍然命中。
    CHECK(page.top->hitTest(centerOf(*page.top)).inside);
    router.pointerUp(corner);
}