// 行为（设计 05 §7.5）：行为按确定的顺序先于其控件看到路由事件，并决定控件
// 是否仍要处理这些事件。句柄即挂载本身，因此创建它的作用域负责其生命周期。

#include <jewel/core/ref.hpp>
#include <jewel/ui/behaviors/activation_behavior.hpp>
#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/properties.hpp>

#include <catch_amalgamated.hpp>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "ui/behaviors/behavior_collection.hpp"
#include "ui/input_internal.hpp"
#include "ui/reconciler.hpp"

using jewel::Behavior;
using jewel::BehaviorHandle;
using jewel::Control;
using jewel::Dispatcher;
using jewel::FocusEventArgs;
using jewel::KeyEventArgs;
using jewel::PointerAction;
using jewel::PointerButton;
using jewel::PointerEventArgs;
using jewel::Ref;
using jewel::TextInputEventArgs;
using jewel::TypeId;

namespace {

std::vector<std::string> g_log;

class ProbeControl final : public Control {
public:
    explicit ProbeControl(Dispatcher& dispatcher) : Control(dispatcher) {}

    TypeId typeId() const noexcept override { return TypeId(&s_tag); }

    int handled = 0;

protected:
    void onPointerEvent(PointerEventArgs& args) override {
        ++handled;
        g_log.push_back("control");
        args.handled = true;
    }

    void onKeyEvent(KeyEventArgs& args) override {
        ++handled;
        g_log.push_back("control");
        args.handled = true;
    }

    void onFocusChanged(FocusEventArgs& args) override {
        ++handled;
        g_log.push_back("control");
        (void)args;
    }

private:
    static inline const char s_tag = 0;
};

// 以 `name` 记录事件。标签让每个配置各自成为一种类型，这点很重要，
// 因为同一种行为*类型*在每个控件上只能挂载一次。
template <class Tag, int Priority, bool Suppress = false, bool Stop = false>
class Recorder final : public Behavior {
public:
    explicit Recorder(std::string name) : name_(std::move(name)) {}

    int priority() const override { return Priority; }

    bool suppressDefault() const override { return Suppress; }

    void onAttached(Control& control) override {
        (void)control;
        g_log.push_back(name_ + ":attach");
    }

    void onDetached(Control& control) override {
        (void)control;
        g_log.push_back(name_ + ":detach");
    }

    void onPointerEvent(Control& control, PointerEventArgs& args) override {
        (void)control;
        g_log.push_back(name_);
        if constexpr (Stop) {
            args.handled = true;
        }
    }

    void onKeyEvent(Control& control, KeyEventArgs& args) override {
        (void)control;
        g_log.push_back(name_);
        if constexpr (Stop) {
            args.handled = true;
        }
    }

    void onFocusChanged(Control& control, FocusEventArgs& args) override {
        (void)control;
        g_log.push_back(name_);
        if constexpr (Stop) {
            args.handled = true;
        }
    }

private:
    std::string name_;
};

struct LowTag;
struct HighTag;
struct SameTag;
struct FirstTag;
struct SecondTag;
struct SwallowTag;
struct DupTag;
struct ChildTag;

template <class C, class B, class... Args>
concept AcceptsBehavior = requires(C&& host, Args&&... args) {
    std::move(host) | jewel::behavior<B>(std::forward<Args>(args)...);
};

static_assert(!AcceptsBehavior<jewel::Widget, Recorder<LowTag, 0>, std::string>);
static_assert(!AcceptsBehavior<jewel::Button, int>);
static_assert(!AcceptsBehavior<jewel::Button, jewel::ActivationBehavior, int>);
static_assert(!AcceptsBehavior<jewel::Button, Recorder<LowTag, 0>>);
struct OwnedTag;
struct LateTag;

class Mutator final : public Behavior {
public:
    explicit Mutator(std::function<void(Control&, PointerEventArgs&)> action)
        : action_(std::move(action)) {}
    ~Mutator() override { g_log.push_back("destroy"); }
    bool suppressDefault() const override { return true; }
    void onDetached(Control&) override { g_log.push_back("detach"); }
    void onPointerEvent(Control& control, PointerEventArgs& args) override {
        const auto action = action_;
        action(control, args);
        g_log.push_back("return");
    }
private:
    std::function<void(Control&, PointerEventArgs&)> action_;
};

// 在 `onAttached` 中挂载另一个行为，然后再尝试挂载自身一次。
class ChainBehavior final : public Behavior {
public:
    void onAttached(Control& control) override {
        // 子句柄必须活过 `onAttached`：句柄一旦丢弃就会再次解除挂载。
        child = control.attach<Recorder<ChildTag, 0>>("child");
        attachedChild = child.isValid();
        attachedSelf = control.attach<ChainBehavior>().isValid();
    }

    static inline BehaviorHandle child;
    static inline bool attachedChild = false;
    static inline bool attachedSelf = false;
};

PointerEventArgs press() {
    PointerEventArgs args;
    args.action = PointerAction::Down;
    args.button = PointerButton::Left;
    return args;
}

std::string joined() {
    std::string text;
    for (const std::string& entry : g_log) {
        if (!text.empty()) {
            text += ",";
        }
        text += entry;
    }
    return text;
}

struct Fixture {
    Fixture() { g_log.clear(); }

    ~Fixture() { g_log.clear(); }

    Dispatcher dispatcher;
    Ref<ProbeControl> control{new ProbeControl(dispatcher)};
};

} // namespace

TEST_CASE("Activation observes a gesture before the button's default action", "[behavior]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    std::string order;
    const auto declaration = jewel::Button("Save")
        | jewel::properties::OnCommand << [&] { order += 'B'; }
        | jewel::behavior<jewel::ActivationBehavior>([&] { order += 'A'; });
    auto button = reconciler.mount(declaration, dispatcher);
    REQUIRE(button);
    jewel::detail::measureWidget(*button, {120.0f, 40.0f});
    jewel::detail::arrangeWidget(*button, {0.0f, 0.0f, 120.0f, 40.0f});
    jewel::InputRouter router(*button);
    const jewel::Point inside{50.0f, 20.0f};
    router.pointerDown(inside);
    router.pointerCancel(inside);
    router.pointerDown(inside);
    router.pointerUp({200.0f, 20.0f});
    router.pointerDown(inside, PointerButton::Right);
    router.pointerUp(inside, PointerButton::Right);
    CHECK(order.empty());
    router.pointerDown(inside);
    router.pointerUp(inside);
    CHECK(order == "AB");
    REQUIRE(router.focus().focus(*button));
    CHECK(router.keyDown(jewel::KeyCode::Space));
    router.keyUp(jewel::KeyCode::Space);
    CHECK(router.keyDown(jewel::KeyCode::Enter));
    CHECK(order == "ABABAB");
}

TEST_CASE("Activation requires a matching target press and leaves routing untouched", "[behavior]") {
    Fixture fixture;
    auto& control = *fixture.control;
    jewel::detail::arrangeWidget(control, {0.0f, 0.0f, 80.0f, 40.0f});
    int calls = 0;
    auto handle = control.attach<jewel::ActivationBehavior>([&] { ++calls; });
    REQUIRE(handle);
    auto down = press();
    down.position = {10.0f, 10.0f};
    auto up = down;
    up.action = PointerAction::Up;
    using jewel::detail::BehaviorAccess;
    BehaviorAccess::dispatchPointer(control, up);
    BehaviorAccess::dispatchPointer(control, down);
    up.pointerId = 1;
    BehaviorAccess::dispatchPointer(control, up);
    CHECK(calls == 0);
    KeyEventArgs key;
    key.code = jewel::KeyCode::Enter;
    key.phase = jewel::RoutingPhase::Bubble;
    BehaviorAccess::dispatchKey(control, key);
    key.phase = jewel::RoutingPhase::Target;
    control.enabled(false);
    BehaviorAccess::dispatchKey(control, key);
    CHECK(calls == 0);
    control.enabled(true);
    CHECK_FALSE(BehaviorAccess::dispatchKey(control, key));
    CHECK_FALSE(key.handled);
    CHECK(calls == 1);
    up.pointerId = down.pointerId;
    BehaviorAccess::dispatchPointer(control, down);
    CHECK_FALSE(BehaviorAccess::dispatchPointer(control, up));
    CHECK_FALSE(up.handled);
    CHECK(calls == 2);
}

TEST_CASE("Behavior pipes own configurations and isolate declaration branches", "[behavior]") {
    using First = Recorder<FirstTag, 0>;
    using Second = Recorder<SecondTag, 0>;
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    g_log.clear();
    const auto log = jewel::behavior<First>(std::string("A"));
    const auto base = jewel::Button() | log | jewel::properties::Text << "Save"
        | jewel::behavior<Second>(std::string("B"));
    const auto branch = base | jewel::behavior<First>(std::string("C"));
    CHECK(g_log.empty());
    auto one = reconciler.mount(branch, dispatcher);
    auto two = reconciler.mount(base, dispatcher);
    REQUIRE(one);
    REQUIRE(two);
    CHECK(joined() == "C:attach,B:attach,A:attach,B:attach");
    g_log.clear();
    reconciler.reconcile(base | log, *two);
    reconciler.reconcile(base | jewel::behavior<First>(std::string("A")), *two);
    CHECK(g_log.empty());
    const jewel::Element frozen = base;
    const auto updated = frozen | jewel::as<jewel::Button> | jewel::behavior<First>(std::string("C"));
    reconciler.reconcile(updated, *two);
    CHECK(joined() == "A:detach,C:attach");
    g_log.clear();
    reconciler.reconcile(jewel::Button(), *one);
    CHECK(joined() == "C:detach,B:detach");
    g_log.clear();
    auto args = press();
    jewel::detail::BehaviorAccess::dispatchPointer(dynamic_cast<Control&>(*two), args);
    CHECK(joined() == "B,C");
}

TEST_CASE("Declarative behaviors reconcile by type and constructor configuration", "[behavior]") {
    using First = Recorder<struct FirstTag, 1>;
    using Second = Recorder<struct SecondTag, 2>;
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    const jewel::Element plain = jewel::Button("Save");
    const jewel::Element initial = plain | jewel::as<jewel::Button> | jewel::behavior<First>("ignored")
                             | jewel::behavior<First>(std::string("A"))
                             | jewel::behavior<Second>(std::string("B"));
    g_log.clear();
    auto widget = reconciler.mount(initial, dispatcher);
    REQUIRE(widget);
    CHECK(g_log == std::vector<std::string>{"A:attach", "B:attach"});
    g_log.clear();
    reconciler.reconcile(initial, *widget);
    reconciler.reconcile(plain | jewel::as<jewel::Button> | jewel::behavior<First>(std::string("A"))
                             | jewel::behavior<Second>(std::string("B")), *widget);
    CHECK(g_log.empty());
    reconciler.reconcile(initial | jewel::as<jewel::Button> | jewel::behavior<First>(std::string("C")), *widget);
    CHECK(g_log == std::vector<std::string>{"A:detach", "C:attach"});
    g_log.clear();
    reconciler.reconcile(plain, *widget);
    CHECK(g_log == std::vector<std::string>{"B:detach", "C:detach"});
}

TEST_CASE("Manual attachments win until released and declarations survive snapshots", "[behavior]") {
    using Log = Recorder<struct LogTag, 0>;
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    const jewel::Element plain = jewel::Button("Save");
    const auto declared = jewel::Button("Save") | jewel::behavior<Log>("declared");
    auto widget = reconciler.mount(plain, dispatcher);
    auto& control = dynamic_cast<Control&>(*widget);
    g_log.clear();
    auto manual = control.attach<Log>("manual");
    reconciler.reconcile(declared, control);
    reconciler.reconcile(plain, control);
    reconciler.reconcile(declared, control);
    CHECK(g_log == std::vector<std::string>{"manual:attach"});
    control.detach(std::move(manual));
    reconciler.reconcile(declared, control);
    CHECK(g_log.back() == "declared:attach");
    g_log.clear();
    {
        const jewel::Element snapshot = control;
        auto copy = reconciler.mount(snapshot, dispatcher);
        CHECK(g_log == std::vector<std::string>{"declared:attach"});
    }
    CHECK(g_log.back() == "declared:detach");
    PointerEventArgs args{};
    jewel::detail::BehaviorAccess::dispatchPointer(control, args);
    CHECK(g_log.back() == "declared");
}

TEST_CASE("Callback behavior replacements take effect on the next event", "[behavior]") {
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    const jewel::Element plain = jewel::Button("Save");
    const jewel::Element replacement = plain | jewel::as<jewel::Button> | jewel::behavior<Mutator>([](Control&, PointerEventArgs&) { g_log.push_back("new"); });
    const jewel::Element initial = plain | jewel::as<jewel::Button> | jewel::behavior<Mutator>([&](Control& control, PointerEventArgs&) {
        reconciler.reconcile(replacement, control);
        g_log.push_back("old");
    });
    auto widget = reconciler.mount(initial, dispatcher);
    auto& control = dynamic_cast<Control&>(*widget);
    g_log.clear();
    reconciler.reconcile(initial, control);
    CHECK(g_log.empty());
    PointerEventArgs args{};
    jewel::detail::BehaviorAccess::dispatchPointer(control, args);
    CHECK(g_log == std::vector<std::string>{"detach", "old", "return", "destroy"});
    g_log.clear();
    jewel::detail::BehaviorAccess::dispatchPointer(control, args);
    CHECK(g_log == std::vector<std::string>{"new", "return"});
}

TEST_CASE("Behaviors see a routed event in priority order", "[behavior]") {
    Fixture fixture;
    BehaviorHandle low = fixture.control->attach<Recorder<LowTag, 1>>("low");
    BehaviorHandle high = fixture.control->attach<Recorder<HighTag, 10>>("high");
    BehaviorHandle same = fixture.control->attach<Recorder<SameTag, 1>>("same");

    PointerEventArgs args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);

    // 优先级高的先执行，同级按挂载顺序，控件最后。
    CHECK(joined() == "low:attach,high:attach,same:attach,high,low,same,control");
    CHECK(fixture.control->handled == 1);
}

TEST_CASE("Replacing a pending behavior only affects subsequent dispatches", "[behavior]") {
    Fixture fixture;
    BehaviorHandle pending;
    bool changed = false;
    auto mutator = fixture.control->attach<Mutator>([&](Control& control, PointerEventArgs&) {
        if (!changed) {
            changed = true;
            control.detach(std::move(pending));
            pending = control.attach<Recorder<LateTag, 0>>("new");
        }
    });
    pending = fixture.control->attach<Recorder<LateTag, 0>>("old");
    auto args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);
    CHECK(joined() == "old:attach,old:detach,new:attach,return,control");
    g_log.clear();
    args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);
    CHECK(joined() == "return,new,control");
}

TEST_CASE("Self-detach keeps the active behavior alive through suppression", "[behavior]") {
    Fixture fixture;
    BehaviorHandle self;
    self = fixture.control->attach<Mutator>([&](Control& control, PointerEventArgs& args) {
        control.detach(std::move(self));
        args.handled = true;
    });
    BehaviorHandle other;
    SECTION("single behavior") {}
    SECTION("another behavior shifts into its slot") {
        other = fixture.control->attach<Recorder<LowTag, -1>>("other");
        g_log.clear();
    }
    auto args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);
    CHECK(joined() == "detach,return,destroy");
    CHECK(fixture.control->handled == 0);
    CHECK(fixture.control->behaviorCount() == (other ? 1 : 0));
}

TEST_CASE("Control teardown detaches the original set once even under reentry", "[behavior]") {
    struct Cleanup final : Behavior {
        explicit Cleanup(std::uint64_t& id) : other(id) {}
        void onDetached(Control& control) override {
            control.detachById(other);
            if (control.attach<Recorder<ChildTag, 0>>("unexpected")) {
                g_log.push_back("attached");
            }
            g_log.push_back("cleanup");
        }
        std::uint64_t& other;
    };
    std::uint64_t id = 0;
    Fixture fixture;
    auto cleanup = fixture.control->attach<Cleanup>(id);
    id = fixture.control->attach<Recorder<LateTag, 0>>("late").release();
    fixture.control = nullptr;
    CHECK(joined() == "late:attach,cleanup,late:detach");
}

TEST_CASE("A handled event skips the later behaviors", "[behavior]") {
    Fixture fixture;
    BehaviorHandle first = fixture.control->attach<Recorder<FirstTag, 10, false, true>>("first");
    BehaviorHandle second = fixture.control->attach<Recorder<SecondTag, 1>>("second");

    PointerEventArgs args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);

    // "first" 处理了事件但未抑制控件，因此 "second" 没有运行，控件仍然运行了。
    CHECK(joined() == "first:attach,second:attach,first,control");
    CHECK(fixture.control->handled == 1);
}

TEST_CASE("suppressDefault decides whether the control still acts", "[behavior]") {
    Fixture fixture;
    BehaviorHandle suppressing =
        fixture.control->attach<Recorder<SwallowTag, 10, true, true>>("swallow");

    PointerEventArgs args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);
    CHECK(joined() == "swallow:attach,swallow");
    CHECK(fixture.control->handled == 0);

    // 键盘事件与焦点事件走同一条路径。
    g_log.clear();
    KeyEventArgs key;
    jewel::detail::InputAccess::dispatchKey(*fixture.control, key);
    CHECK(joined() == "swallow");
    CHECK(fixture.control->handled == 0);

    g_log.clear();
    FocusEventArgs focus;
    jewel::detail::InputAccess::dispatchFocus(*fixture.control, focus);
    CHECK(joined() == "swallow");
    CHECK(fixture.control->handled == 0);
}

TEST_CASE("One instance of a behavior type attaches at a time", "[behavior]") {
    Fixture fixture;
    BehaviorHandle first = fixture.control->attach<Recorder<DupTag, 0>>("first");
    REQUIRE(first.isValid());

    BehaviorHandle second = fixture.control->attach<Recorder<DupTag, 0>>("second");
    CHECK_FALSE(second.isValid());
    CHECK(fixture.control->behaviorCount() == 1);
    CHECK(joined() == "first:attach");
}

TEST_CASE("A behavior may attach another type, but not itself again", "[behavior]") {
    Fixture fixture;
    ChainBehavior::attachedChild = false;
    ChainBehavior::attachedSelf = false;

    BehaviorHandle chain = fixture.control->attach<ChainBehavior>();
    REQUIRE(chain.isValid());
    // 子行为的挂载成功了；自挂载被去重规则拦下，正是它阻止了 `onAttached`
    // 形成循环。
    CHECK(ChainBehavior::attachedChild);
    CHECK_FALSE(ChainBehavior::attachedSelf);
    CHECK(fixture.control->behaviorCount() == 2);
}

TEST_CASE("The handle owns the attachment", "[behavior]") {
    Fixture fixture;
    {
        BehaviorHandle handle = fixture.control->attach<Recorder<OwnedTag, 0>>("owned");
        CHECK(handle.isValid());
        CHECK(fixture.control->behaviorCount() == 1);
    }
    // 离开作用域即解除挂载。
    CHECK(fixture.control->behaviorCount() == 0);
    CHECK(joined() == "owned:attach,owned:detach");

    // 显式解除挂载会消耗句柄，因此它的析构函数无事可做。
    g_log.clear();
    BehaviorHandle explicitHandle = fixture.control->attach<Recorder<OwnedTag, 0>>("again");
    const std::uint64_t id = explicitHandle.id();
    fixture.control->detach(std::move(explicitHandle));
    CHECK(joined() == "again:attach,again:detach");
    CHECK_FALSE(explicitHandle.isValid());

    // 用同一 id 延迟解除挂载是空操作。
    CHECK_NOTHROW(fixture.control->detachById(id));
}

TEST_CASE("Destroying the control detaches the remaining behaviors", "[behavior]") {
    Fixture fixture;
    BehaviorHandle handle = fixture.control->attach<Recorder<LateTag, 0>>("late");
    REQUIRE(handle.isValid());
    fixture.control = nullptr;
    CHECK(joined() == "late:attach,late:detach");
    // 句柄比控件活得更久：它仍然有效，但不再起作用。
    CHECK(handle.isValid());
}

TEST_CASE("A control carries an accessible name without invalidating", "[behavior]") {
    Fixture fixture;
    fixture.control->name("Save");
    CHECK(fixture.control->name() == "Save");
    // 只用于呈现与自动化：布局与绘制都不依赖它。
    CHECK(fixture.control->measureVersion() == 0);
}
