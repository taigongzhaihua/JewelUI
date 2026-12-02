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

/// Control that records everything the router delivers and can consume events.
class InputProbe : public Control {
public:
    explicit InputProbe(Dispatcher& dispatcher) : Control(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<InputProbe>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    std::vector<PointerRecord> pointers;
    std::vector<KeyCode> keys;
    std::vector<bool> focus;
    std::vector<char> text;
    /// Pointer actions this probe consumes at the target phase.
    std::vector<PointerAction> consume;
    /// Key codes this probe consumes.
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

/// Stacks children in its own box, so hit testing and routing have a real tree.
/// Panels are not focusable, mirroring the built-in containers.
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

/// Arranges `root` over a 100x100 box, which every case uses as the window.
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
    // Capture phase at the root, then the target, then bubble back to the root.
    CHECK(root->pointers[0].action == PointerAction::Down);
    CHECK(root->pointers[0].phase == RoutingPhase::Capture);
    CHECK(root->pointers[0].target == root.get());
    CHECK(root->pointers[0].position == (Point{10.0f, 20.0f}));

    CHECK(child->pointers[0].phase == RoutingPhase::Target);
    CHECK(child->pointers[0].target == child.get());
    CHECK(child->pointers[0].position == (Point{10.0f, 20.0f}));

    CHECK(root->pointers[1].phase == RoutingPhase::Bubble);
    CHECK(root->pointers[1].target == root.get());

    // Down captures the hit target, so the release reaches it even off-target.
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

    // The capture handler consumed the press, so neither the target nor the bubble
    // phase ran.
    CHECK(root->pointers.size() == 1);
    CHECK(root->pointers[0].phase == RoutingPhase::Capture);
    CHECK(child->pointers.empty());

    // A target handler stops the bubble but still lets the event reach the target.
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

    // Outside the widget: the move still goes to the capture target, with negative
    // local coordinates.
    router.pointerMove(Point{150.0f, 105.0f});
    REQUIRE(child->pointers.size() == 1);
    CHECK(child->pointers[0].action == PointerAction::Move);
    CHECK(child->pointers[0].position == (Point{150.0f, 105.0f}));

    // Hover does not change while captured: the moves bubble through the panel
    // twice (capture and bubble leg) instead of reaching another target.
    CHECK_FALSE(root->pointers.empty());
    root->clearLog();
    router.pointerMove(Point{140.0f, 100.0f});
    CHECK(root->pointers.size() == 2);

    // Releasing anywhere ends the capture.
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

    // Moving inside the same widget only produces moves.
    child->clearLog();
    router.pointerMove(Point{20.0f, 20.0f});
    REQUIRE(child->pointers.size() == 1);
    CHECK(child->pointers[0].action == PointerAction::Move);

    // Leaving the widget for the panel's own surface reports the exit.
    child->clearLog();
    router.pointerMove(Point{80.0f, 80.0f});
    CHECK(router.hovered() == root.get());
    REQUIRE_FALSE(child->pointers.empty());
    CHECK(child->pointers[0].action == PointerAction::Leave);

    // Leaving the window ends hover entirely.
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

    // A drag that leaves the window keeps its capture and gets no spurious leave.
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
    // `focusable()` is the property; enablement is what makes it ineffective.
    CHECK(child->isFocusable());

    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(child->pointers.empty());
    REQUIRE(root->pointers.size() == 1);
    CHECK(root->pointers[0].phase == RoutingPhase::Target);
    CHECK(router.captured() == root.get());

    // A disabled control cannot take focus either.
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
    // The widget paints 50 px to the right, so its original spot no longer hits it.
    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(child->pointers.empty());
    router.pointerUp(Point{10.0f, 10.0f});

    // Where it is drawn now, the local coordinate is the un-transformed one.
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

    // Tab is consumed by the framework and moves focus to the first entry.
    CHECK(router.keyDown(KeyCode::Tab));
    CHECK(focus.focused() == third.get());
    CHECK(third->isFocused());
    REQUIRE(third->focus.size() == 1);
    CHECK(third->focus[0]);
    // Focus changes bubble, so the container sees its descendant take focus on the
    // capture and the bubble leg.
    REQUIRE(root->focus.size() == 2);
    CHECK(root->focus[0]);
    CHECK(root->focus[1]);

    // The next Tab advances and tells the previous widget it lost focus.
    CHECK(router.keyDown(KeyCode::Tab));
    CHECK(focus.focused() == first.get());
    CHECK_FALSE(third->isFocused());
    REQUIRE(third->focus.size() == 2);
    CHECK_FALSE(third->focus[1]);

    // Shift+Tab goes back.
    CHECK(router.keyDown(KeyCode::Tab, Modifier::Shift));
    CHECK(focus.focused() == third.get());

    // A handler that consumes Tab keeps the focus where it is.
    third->consumeKeys = {KeyCode::Tab};
    CHECK(router.keyDown(KeyCode::Tab));
    CHECK(focus.focused() == third.get());
    third->consumeKeys.clear();

    focus.clear();
    CHECK(focus.focused() == nullptr);
    CHECK_FALSE(third->isFocused());
}

TEST_CASE("Pressing a focusable control focuses it", "[input]") {
    Dispatcher dispatcher;
    Ref<InputPanel> root(new InputPanel(dispatcher));
    Ref<InputProbe> child(new InputProbe(dispatcher));
    root->add(child);
    layout(*root);

    InputRouter router(*root);
    CHECK(router.focus().focused() == nullptr);

    router.pointerDown(Point{10.0f, 10.0f});
    CHECK(router.focus().focused() == child.get());
    CHECK(child->isFocused());
    router.pointerUp(Point{10.0f, 10.0f});
    // Focus is logical: it survives the release.
    CHECK(child->isFocused());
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

    // Keys fall back to the root so shortcuts still work.
    root->clearLog();
    router.keyDown(KeyCode::A);
    CHECK(root->keys.size() == 1);
    CHECK(root->keys[0] == KeyCode::A);
}
