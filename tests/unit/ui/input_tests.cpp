#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cmath>
#include <utility>
#include <vector>

using jewel::Control;
using jewel::Dispatcher;
using jewel::FocusManager;
using jewel::InputRouter;
using jewel::KeyCode;
using jewel::Modifier;
using jewel::Point;
using jewel::PointerAction;
using jewel::PointerButton;
using jewel::Rect;
using jewel::Ref;
using jewel::RoutingPhase;
using jewel::Size;
using jewel::TypeId;
using jewel::Widget;

namespace {

struct PointerRecord {
    PointerAction action = PointerAction::Move;
    RoutingPhase phase = RoutingPhase::Target;
    const Widget* target = nullptr;
    Point position;
    float wheel = 0.0f;
};

// 记录路由器投递的一切、并能消费事件的控件。
class InputProbe : public Control {
public:
    explicit InputProbe(Dispatcher& dispatcher) : Control(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<InputProbe>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    std::vector<PointerRecord> pointers;
    std::vector<KeyCode> keys;
    std::vector<bool> focus;
    std::vector<char> text;
    // 该探针在目标阶段消费的指针动作。
    std::vector<PointerAction> consume;
    // 该探针消费的键码。
    std::vector<KeyCode> consumeKeys;

    void clearLog() {
        pointers.clear();
        keys.clear();
        focus.clear();
        text.clear();
    }

    bool received(PointerAction action) const {
        return std::any_of(pointers.begin(), pointers.end(), [action](const PointerRecord& entry) {
            return entry.action == action;
        });
    }

protected:
    void onPointerEvent(jewel::PointerEventArgs& args) override {
        pointers.push_back(
            PointerRecord{args.action, args.phase, args.target, args.position, args.wheelDelta});
        if (std::find(consume.begin(), consume.end(), args.action) != consume.end()) {
            args.handled = true;
        }
    }

    void onKeyEvent(jewel::KeyEventArgs& args) override {
        keys.push_back(args.code);
        if (std::find(consumeKeys.begin(), consumeKeys.end(), args.code) != consumeKeys.end()) {
            args.handled = true;
        }
    }

    void onTextInput(jewel::TextInputEventArgs& args) override {
        text.insert(text.end(), args.text.begin(), args.text.end());
    }

    void onFocusChanged(jewel::FocusEventArgs& args) override { focus.push_back(args.focused); }
};

// 在自己的盒子里堆叠子控件，让命中测试与路由面对一棵真实的树。
// 面板不可获得焦点，与内置容器保持一致。
class InputPanel : public InputProbe {
public:
    explicit InputPanel(Dispatcher& dispatcher) : InputProbe(dispatcher) { focusable(false); }

    static TypeId panelTag() noexcept { return typeIdOf<InputPanel>(); }

    TypeId typeId() const noexcept override { return panelTag(); }

    InputPanel& add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
        return *this;
    }

    void removeAll() { setChildren({}); }

protected:
    void arrange(Rect finalRect) override {
        const Rect local{0.0f, 0.0f, finalRect.width, finalRect.height};
        for (const Ref<Widget>& child : children()) {
            jewel::detail::arrangeWidget(*child, local);
        }
    }
};

// 把 `root` 排列到 100x100 的盒子上，各用例都以它作为窗口。
void layout(Widget& root) {
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, 100.0f, 100.0f});
}

} // namespace

TEST_CASE("Pointer input runs capture, target and bubble", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    router.pointerDown(Point{10.0f, 20.0f});

    REQUIRE(child->pointers.size() == 1);
    REQUIRE(root->pointers.size() == 2);
    // 先在根上执行捕获阶段，再到目标，然后冒泡回根。
    CHECK(root->pointers[0].action == PointerAction::Down);
    CHECK(root->pointers[0].phase == RoutingPhase::Capture);
    CHECK(root->pointers[0].target == root.get());
    CHECK(root->pointers[0].position == (Point{10.0f, 20.0f}));

    CHECK(child->pointers[0].phase == RoutingPhase::Target);
    CHECK(child->pointers[0].target == child.get());
    CHECK(child->pointers[0].position == (Point{10.0f, 20.0f}));

    CHECK(root->pointers[1].phase == RoutingPhase::Bubble);
    CHECK(root->pointers[1].target == root.get());

    // Down 捕获命中的目标，因此指针移出目标后抬起事件仍会送达它。
    CHECK(router.captured() == child.get());
    CHECK(child->hasPointerCapture());
    child->clearLog();
    root->clearLog();

    router.pointerUp(Point{80.0f, 80.0f});
    REQUIRE(child->pointers.size() == 1);
    CHECK(child->pointers[0].action == PointerAction::Up);
    CHECK(child->pointers[0].position == (Point{80.0f, 80.0f}));
    CHECK(router.captured() == nullptr);
}

TEST_CASE("A handled event stops the route", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    root->consume = {PointerAction::Down};
    router.pointerDown(Point{10.0f, 10.0f});

    // 捕获阶段的处理函数消费了按下事件，因此目标阶段与冒泡阶段都没有运行。
    CHECK(root->pointers.size() == 1);
    CHECK(root->pointers[0].phase == RoutingPhase::Capture);
    CHECK(child->pointers.empty());

    // 目标阶段的处理函数会终止冒泡，但事件仍会先到达目标。
    root->consume.clear();
    child->consume = {PointerAction::Down};
    root->clearLog();
    child->clearLog();
    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(root->pointers.size() == 1);
    CHECK(child->pointers.size() == 1);
    CHECK(child->pointers[0].phase == RoutingPhase::Target);
}

TEST_CASE("Moves and the release follow the pointer capture", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    router.pointerDown(Point{50.0f, 50.0f});
    REQUIRE(child->hasPointerCapture());
    child->clearLog();

    // 位于控件之外：移动事件仍送往捕获目标，并带有负的局部坐标。
    router.pointerMove(Point{150.0f, 105.0f});
    REQUIRE(child->pointers.size() == 1);
    CHECK(child->pointers[0].action == PointerAction::Move);
    CHECK(child->pointers[0].position == (Point{150.0f, 105.0f}));

    // 捕获期间悬停对象不变：移动事件两次经过面板（捕获段与冒泡段），
    // 而不会送到另一个目标。
    CHECK_FALSE(root->pointers.empty());
    root->clearLog();
    router.pointerMove(Point{140.0f, 100.0f});
    CHECK(root->pointers.size() == 2);

    // 在任意位置抬起都会结束捕获。
    router.pointerUp(Point{150.0f, 105.0f});
    CHECK_FALSE(child->hasPointerCapture());
    CHECK(router.captured() == nullptr);
}

TEST_CASE("Hover enters and leaves as the pointer moves", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    jewel::detail::measureWidget(*root, Size{100.0f, 100.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 100.0f, 100.0f});
    jewel::detail::arrangeWidget(*child, Rect{0.0f, 0.0f, 50.0f, 50.0f});

    InputRouter router(*root);
    CHECK(router.hovered() == nullptr);

    router.pointerMove(Point{10.0f, 10.0f});
    CHECK(router.hovered() == child.get());
    REQUIRE(child->pointers.size() == 2);
    CHECK(child->pointers[0].action == PointerAction::Enter);
    CHECK(child->pointers[1].action == PointerAction::Move);

    // 在同一控件内部移动只会产生移动事件。
    child->clearLog();
    router.pointerMove(Point{20.0f, 20.0f});
    REQUIRE(child->pointers.size() == 1);
    CHECK(child->pointers[0].action == PointerAction::Move);

    // 离开该控件进入面板自身的表面会报告离开事件。
    child->clearLog();
    router.pointerMove(Point{80.0f, 80.0f});
    CHECK(router.hovered() == root.get());
    REQUIRE_FALSE(child->pointers.empty());
    CHECK(child->pointers[0].action == PointerAction::Leave);

    // 离开窗口会彻底结束悬停。
    child->clearLog();
    router.pointerMove(Point{300.0f, 300.0f});
    CHECK(router.hovered() == nullptr);
    CHECK_FALSE(root->pointers.empty());
}

TEST_CASE("Leaving the window clears hover but keeps a capture", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    router.pointerMove(Point{10.0f, 10.0f});
    CHECK(router.hovered() == child.get());

    router.pointerLeave();
    CHECK(router.hovered() == nullptr);
    CHECK(child->received(PointerAction::Leave));

    // 拖拽离开窗口时捕获保持不变，也不会收到多余的离开事件。
    router.pointerDown(Point{10.0f, 10.0f});
    REQUIRE(router.captured() == child.get());
    child->clearLog();
    router.pointerLeave();
    CHECK(router.captured() == child.get());
    CHECK_FALSE(child->received(PointerAction::Leave));
}

TEST_CASE("Disabled controls are transparent to input", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    child->enabled(false);
    // `focusable()` 只是属性；真正让它失效的是可用性状态。
    CHECK(child->isFocusable());

    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(child->pointers.empty());
    REQUIRE(root->pointers.size() == 1);
    CHECK(root->pointers[0].phase == RoutingPhase::Target);
    CHECK(router.captured() == root.get());

    // 禁用的控件同样无法获得焦点。
    CHECK_FALSE(router.focus().focus(*child));
}

TEST_CASE("Hit testing and routing undo render transforms", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    child->transformOrigin(jewel::TransformOrigin::topLeft());
    child->transform(jewel::Transform2D::translation({50.0f, 0.0f}));

    InputRouter router(*root);
    // 控件绘制时右移 50 px，因此它原来的位置不再命中它。
    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(child->pointers.empty());
    router.pointerUp(Point{10.0f, 10.0f});

    // 在它现在绘制的位置，局部坐标是未经变换的那个值。
    child->clearLog();
    router.pointerDown(Point{60.0f, 10.0f});
    REQUIRE(child->pointers.size() == 1);
    CHECK(child->pointers[0].position == (Point{10.0f, 10.0f}));
}

TEST_CASE("Tab walks the focus chain and focus events bubble", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> first(new InputProbe(dispatcher));
    Ref<InputProbe> second(new InputProbe(dispatcher));
    Ref<InputProbe> third(new InputProbe(dispatcher));
    first->tabIndex(1);
    second->tabIndex(2);
    third->tabIndex(0);
    root->add(first).add(second).add(third);
    layout(*root);

    InputRouter router(*root);
    FocusManager& focus = router.focus();

    const std::vector<Ref<Widget>> chain = focus.tabChain();
    REQUIRE(chain.size() == 3);
    CHECK(chain[0].get() == third.get());
    CHECK(chain[1].get() == first.get());
    CHECK(chain[2].get() == second.get());

    // 框架消费 Tab，并把焦点移到链上的第一个条目。
    CHECK(router.keyDown(KeyCode::Tab));
    CHECK(focus.focused() == third.get());
    CHECK(third->isFocused());
    REQUIRE(third->focus.size() == 1);
    CHECK(third->focus[0]);
    // 焦点变化事件会冒泡，因此容器在捕获段与冒泡段都能看到后代获得焦点。
    REQUIRE(root->focus.size() == 2);
    CHECK(root->focus[0]);
    CHECK(root->focus[1]);

    // 下一次 Tab 前进，并通知上一个控件它失去了焦点。
    CHECK(router.keyDown(KeyCode::Tab));
    CHECK(focus.focused() == first.get());
    CHECK_FALSE(third->isFocused());
    REQUIRE(third->focus.size() == 2);
    CHECK_FALSE(third->focus[1]);

    // Shift+Tab 反向移动。
    CHECK(router.keyDown(KeyCode::Tab, Modifier::Shift));
    CHECK(focus.focused() == third.get());

    // 消费 Tab 的处理函数会把焦点留在原处。
    third->consumeKeys = {KeyCode::Tab};
    CHECK(router.keyDown(KeyCode::Tab));
    CHECK(focus.focused() == third.get());
    third->consumeKeys.clear();

    focus.clear();
    CHECK(focus.focused() == nullptr);
    CHECK_FALSE(third->isFocused());
}

TEST_CASE("A pointer press focuses only controls that ask for it", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    CHECK(router.focus().focused() == nullptr);

    // 普通控件默认不接管鼠标焦点：点击按钮不会点亮焦点环。
    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(router.focus().focused() == nullptr);
    CHECK_FALSE(child->isFocused());
    router.pointerUp(Point{10.0f, 10.0f});

    // 输入型控件把自己标记为 `focusOnPress`，点击才把焦点交给它。
    child->focusOnPress(true);
    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(router.focus().focused() == child.get());
    CHECK(child->isFocused());
    router.pointerUp(Point{10.0f, 10.0f});
    // 焦点是逻辑状态：抬起事件之后依然保留。
    CHECK(child->isFocused());

    // 点击别处（包括没有命中任何控件）结束编辑。
    router.pointerDown(Point{500.0f, 500.0f});
    CHECK(router.focus().focused() == nullptr);
    CHECK_FALSE(child->isFocused());
}

TEST_CASE("Escape drops a pointer capture", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    router.pointerDown(Point{10.0f, 10.0f});
    REQUIRE(child->hasPointerCapture());

    CHECK_FALSE(router.keyDown(KeyCode::Escape));
    CHECK(router.captured() == nullptr);
    CHECK_FALSE(child->hasPointerCapture());
    // 抬起不会再来了：捕获取消而不是"松开"，按下它的控件因此能收回去（不算点击）。
    CHECK(child->received(PointerAction::Cancel));
    CHECK_FALSE(child->received(PointerAction::Up));
}

TEST_CASE("Cancel ends a press that lost its release", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    router.pointerDown(Point{10.0f, 10.0f});
    REQUIRE(child->hasPointerCapture());
    child->clearLog();

    // 鼠标捕获被系统收走（松手在窗口外、切到别的窗口）：捕获者收到 Cancel，捕获与悬停
    // 一并清掉，指针位置按平台报来的最后位置（可以在窗外）算。
    router.pointerCancel(Point{150.0f, 120.0f});
    CHECK(child->received(PointerAction::Cancel));
    CHECK_FALSE(child->received(PointerAction::Up));
    CHECK_FALSE(child->hasPointerCapture());
    CHECK(router.captured() == nullptr);
    CHECK(router.hovered() == nullptr);

    // 取消之后才到的抬起什么也不做：它不是一次点击。
    child->clearLog();
    router.pointerUp(Point{10.0f, 10.0f});
    CHECK_FALSE(child->received(PointerAction::Up));
    CHECK_FALSE(child->hasPointerCapture());
}

TEST_CASE("Text input goes to the focused widget only", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    router.textInput("ignored");
    CHECK(child->text.empty());

    REQUIRE(router.focus().focus(*child));
    router.textInput("A中");
    CHECK(std::string(child->text.begin(), child->text.end()) == "A中");
    CHECK(root->text.empty());
}

TEST_CASE("Focus and hover are dropped when the widget leaves the tree", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    REQUIRE(router.focus().focus(*child));
    router.pointerMove(Point{10.0f, 10.0f});
    CHECK(router.hovered() == child.get());

    root->removeAll();
    CHECK(router.focus().focused() == nullptr);
    CHECK(router.hovered() == nullptr);

    // 按键回落到根，快捷键因此仍然可用。
    root->clearLog();
    router.keyDown(KeyCode::A);
    CHECK(root->keys.size() == 1);
    CHECK(root->keys[0] == KeyCode::A);
}
