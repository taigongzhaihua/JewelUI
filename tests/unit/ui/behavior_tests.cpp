// Behaviors (design 05 §7.5): a behavior sees routed events before its control, in a
// deterministic order, and decides whether the control still acts on them. The handle
// is the attachment, so the scope that created it owns the lifetime.

#include <jewel/core/ref.hpp>
#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/control.hpp>

#include <catch_amalgamated.hpp>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ui/behaviors/behavior_collection.hpp"
#include "ui/input_internal.hpp"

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

/// Logs events under `name`. The tag makes each configuration its own type, which
/// matters because one behavior *type* may only attach once per control.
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
struct OwnedTag;
struct LateTag;

/// Attaches another behavior from onAttached, then tries to attach itself again.
class ChainBehavior final : public Behavior {
public:
    void onAttached(Control& control) override {
        // The child handle has to outlive onAttached: a dropped handle detaches again.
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

TEST_CASE("Behaviors see a routed event in priority order", "[behavior]") {
    Fixture fixture;
    BehaviorHandle low = fixture.control->attach<Recorder<LowTag, 1>>("low");
    BehaviorHandle high = fixture.control->attach<Recorder<HighTag, 10>>("high");
    BehaviorHandle same = fixture.control->attach<Recorder<SameTag, 1>>("same");

    PointerEventArgs args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);

    // Higher priority first, equal priorities in attach order, the control last.
    CHECK(joined() == "low:attach,high:attach,same:attach,high,low,same,control");
    CHECK(fixture.control->handled == 1);
}

TEST_CASE("A handled event skips the later behaviors", "[behavior]") {
    Fixture fixture;
    BehaviorHandle first = fixture.control->attach<Recorder<FirstTag, 10, false, true>>("first");
    BehaviorHandle second = fixture.control->attach<Recorder<SecondTag, 1>>("second");

    PointerEventArgs args = press();
    jewel::detail::InputAccess::dispatchPointer(*fixture.control, args);

    // "first" handled it without suppressing the control, so "second" never ran while
    // the control still did.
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

    // Key and focus events take the same route.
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
    // The child attach succeeded; the self attach hit the duplicate rule, which is what
    // stops an onAttached cycle.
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
    // Leaving the scope detached it.
    CHECK(fixture.control->behaviorCount() == 0);
    CHECK(joined() == "owned:attach,owned:detach");

    // An explicit detach consumes the handle, so its destructor has nothing left to do.
    g_log.clear();
    BehaviorHandle explicitHandle = fixture.control->attach<Recorder<OwnedTag, 0>>("again");
    const std::uint64_t id = explicitHandle.id();
    fixture.control->detach(std::move(explicitHandle));
    CHECK(joined() == "again:attach,again:detach");
    CHECK_FALSE(explicitHandle.isValid());

    // A late detach of the same id is a no-op.
    CHECK_NOTHROW(fixture.control->detachById(id));
}

TEST_CASE("Destroying the control detaches the remaining behaviors", "[behavior]") {
    Fixture fixture;
    BehaviorHandle handle = fixture.control->attach<Recorder<LateTag, 0>>("late");
    REQUIRE(handle.isValid());
    fixture.control = nullptr;
    CHECK(joined() == "late:attach,late:detach");
    // The handle outlived its control: it stays valid but inert.
    CHECK(handle.isValid());
}

TEST_CASE("A control carries an accessible name without invalidating", "[behavior]") {
    Fixture fixture;
    fixture.control->name("Save");
    CHECK(fixture.control->name() == "Save");
    // Presentation and automation only: nothing laid out or painted depends on it.
    CHECK(fixture.control->measureVersion() == 0);
}
