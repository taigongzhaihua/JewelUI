// 状态机（设计 05 §10，S6.3）：转移表、守卫、进入/退出动作、跨线程次序与销毁清理。
//
// 线程部分用真实 `Dispatcher`：工作线程只负责 `send()`，抽取发生在归属线程，和窗口
// 消息循环里的情形一致。

#include <catch_amalgamated.hpp>

#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/state_machine.hpp>

#include <chrono>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "support/assert_sink.hpp"

using namespace std::chrono_literals;

using jewel::anim::AnimationScheduler;
using jewel::anim::PlayState;
using jewel::Border;
using jewel::Dispatcher;
using jewel::Ref;
using jewel::State;
using jewel::StateMachine;
using jewel::Transition;
using jewel::UnhandledPolicy;
using jewel::Widget;

namespace {

enum class Phase { Idle, Loading, Ready, Error };
enum class Signal { Load, Loaded, Failed, Reset, Reload };
enum class Step { One, Two };
enum class Tick { A, B, C, D };

using Loader = StateMachine<Phase, Signal>;
using Recorder = StateMachine<Step, Tick>;
using LoaderTransition = Transition<Phase, Signal>;

// 记录转移次序，便于断言"先退出、再进入、最后通知"这类顺序问题。
struct Journal {
    std::vector<std::string> events;
    std::vector<LoaderTransition> transitions;

    void add(std::string text) { events.push_back(std::move(text)); }
};

} // namespace

TEST_CASE("A state machine starts in its initial state", "[statemachine]") {
    auto machine = Loader::builder(Phase::Loading).build();

    CHECK(machine.currentState() == Phase::Loading);
    CHECK(machine.stateProperty().get() == Phase::Loading);
    CHECK(machine.pendingCount() == 0);
    CHECK(machine.unhandledCount() == 0);
    CHECK(machine.unhandledPolicy() == UnhandledPolicy::Log);
    CHECK_FALSE(machine.isDisposed());
    CHECK_FALSE(machine.canSend(Signal::Load));
}

TEST_CASE("An empty state machine ignores every signal", "[statemachine]") {
    Loader machine;

    CHECK_FALSE(machine.send(Signal::Load));
    CHECK(machine.currentState() == Phase::Idle);
    CHECK(machine.isDisposed());
    CHECK(machine.stateProperty().get() == Phase::Idle);

    // 订阅占位属性不崩溃，也不会收到通知。
    int notified = 0;
    auto subscription = machine.subscribe([&notified](const Phase&) { ++notified; });
    CHECK_FALSE(machine.send(Signal::Load));
    CHECK(notified == 0);
}

TEST_CASE("Signals follow the transition table", "[statemachine]") {
    auto machine = Loader::builder(Phase::Idle)
                       .on(Phase::Idle, Signal::Load, Phase::Loading)
                       .on(Phase::Loading, Signal::Loaded, Phase::Ready)
                       .on(Phase::Loading, Signal::Failed, Phase::Error)
                       .on(Phase::Error, Signal::Reset, Phase::Idle)
                       .label("Loader")
                       .build();

    CHECK(machine.canSend(Signal::Load));
    CHECK(machine.send(Signal::Load));
    CHECK(machine.currentState() == Phase::Loading);

    CHECK(machine.send(Signal::Loaded));
    CHECK(machine.currentState() == Phase::Ready);

    // Ready 没有出口：信号按未处理处理，状态不变。
    CHECK_FALSE(machine.canSend(Signal::Load));
    CHECK(machine.send(Signal::Load));
    CHECK(machine.currentState() == Phase::Ready);
    CHECK(machine.unhandledCount() == 1);
}

TEST_CASE("Transitions notify subscribers before observers", "[statemachine]") {
    Journal journal;
    auto machine = Loader::builder(Phase::Idle)
                       .on(Phase::Idle, Signal::Load, Phase::Loading)
                       .onTransition([&journal](const LoaderTransition& info) {
                           journal.transitions.push_back(info);
                           journal.add("observer");
                       })
                       .build();

    auto subscription = machine.subscribe([&journal](const Phase& state) {
        journal.add(state == Phase::Loading ? "property Loading" : "property other");
    });

    REQUIRE(machine.send(Signal::Load));
    CHECK(journal.events == std::vector<std::string>{"property Loading", "observer"});
    REQUIRE(journal.transitions.size() == 1);
    CHECK(journal.transitions[0].from == Phase::Idle);
    CHECK(journal.transitions[0].to == Phase::Loading);
    CHECK(journal.transitions[0].signal == Signal::Load);
}

TEST_CASE("Exit and enter actions bracket the state change", "[statemachine]") {
    Journal journal;
    Phase seenByEnter = Phase::Error;
    Phase seenByExit = Phase::Error;
    const Loader* self = nullptr;

    auto machine = Loader::builder(Phase::Idle)
                       .on(Phase::Idle, Signal::Load, Phase::Loading)
                       .onExit(Phase::Idle, [&journal, &seenByExit, &self] {
                           seenByExit = self->currentState();
                           journal.add("exit Idle");
                       })
                       .onEnter(Phase::Loading, [&journal, &seenByEnter, &self] {
                           seenByEnter = self->currentState();
                           journal.add("enter Loading");
                       })
                       .build();
    self = &machine;

    REQUIRE(machine.send(Signal::Load));
    CHECK(journal.events == std::vector<std::string>{"exit Idle", "enter Loading"});
    CHECK(seenByExit == Phase::Idle);
    CHECK(seenByEnter == Phase::Loading);
}

TEST_CASE("State declarations carry the enter and exit actions", "[statemachine]") {
    Journal journal;
    auto machine =
        Loader::builder(Phase::Idle)
            .state(State<Phase>(Phase::Loading)
                       .onEnter([&journal] { journal.add("enter Loading"); })
                       .onExit([&journal] { journal.add("exit Loading"); }))
            .on(Phase::Idle, Signal::Load, Phase::Loading)
            .on(Phase::Loading, Signal::Failed, Phase::Error)
            .build();

    REQUIRE(machine.send(Signal::Load));
    REQUIRE(machine.send(Signal::Failed));
    CHECK(journal.events == std::vector<std::string>{"enter Loading", "exit Loading"});
}

TEST_CASE("A self transition reruns exit and enter", "[statemachine]") {
    Journal journal;
    int notifications = 0;
    auto machine = Loader::builder(Phase::Ready)
                       .on(Phase::Ready, Signal::Reload, Phase::Ready)
                       .onEnter(Phase::Ready, [&journal] { journal.add("enter"); })
                       .onExit(Phase::Ready, [&journal] { journal.add("exit"); })
                       .onTransition([&journal](const LoaderTransition&) { journal.add("notify"); })
                       .build();
    auto subscription = machine.subscribe([&notifications](const Phase&) { ++notifications; });

    REQUIRE(machine.send(Signal::Reload));
    // 状态值没变，属性不通知；动作与观察者照常执行。
    CHECK(notifications == 0);
    CHECK(journal.events == std::vector<std::string>{"exit", "enter", "notify"});
    CHECK(machine.currentState() == Phase::Ready);
}

TEST_CASE("Guards pick the first permissive transition", "[statemachine]") {
    bool allowLoading = false;
    auto machine = Loader::builder(Phase::Idle)
                       .on(Phase::Idle, Signal::Load, Phase::Loading,
                           [&allowLoading](Signal) { return allowLoading; })
                       .on(Phase::Idle, Signal::Load, Phase::Error)
                       .on(Phase::Error, Signal::Reset, Phase::Idle)
                       .build();

    CHECK(machine.canSend(Signal::Load));
    REQUIRE(machine.send(Signal::Load));
    CHECK(machine.currentState() == Phase::Error);

    REQUIRE(machine.send(Signal::Reset));
    allowLoading = true;
    CHECK(machine.canSend(Signal::Load));
    REQUIRE(machine.send(Signal::Load));
    CHECK(machine.currentState() == Phase::Loading);
}

TEST_CASE("Rejected guards leave the signal unhandled", "[statemachine]") {
    auto machine = Loader::builder(Phase::Idle)
                       .on(Phase::Idle, Signal::Load, Phase::Loading, [](Signal) { return false; })
                       .unhandled(UnhandledPolicy::Ignore)
                       .build();

    CHECK_FALSE(machine.canSend(Signal::Load));
    CHECK(machine.send(Signal::Load));
    CHECK(machine.currentState() == Phase::Idle);
    CHECK(machine.unhandledCount() == 1);
}

TEST_CASE("Unhandled signals can assert", "[statemachine]") {
#if !defined(NDEBUG)
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);
#endif
    auto machine =
        Loader::builder(Phase::Idle).unhandled(UnhandledPolicy::Assert).label("Strict").build();

    CHECK(machine.unhandledPolicy() == UnhandledPolicy::Assert);
    CHECK(machine.send(Signal::Reset));
    CHECK(machine.unhandledCount() == 1);
    CHECK(machine.currentState() == Phase::Idle);
#if !defined(NDEBUG)
    CHECK(recorder.count.load() == 1);
#endif
}

TEST_CASE("Signals sent from callbacks queue behind the current transition", "[statemachine]") {
    Journal journal;
    Loader* self = nullptr;
    auto machine = Loader::builder(Phase::Idle)
                       .on(Phase::Idle, Signal::Load, Phase::Loading)
                       .on(Phase::Loading, Signal::Loaded, Phase::Ready)
                       .onEnter(Phase::Loading, [&journal, &self] {
                           journal.add("enter Loading");
                           // 进入动作里再送信号：不插队，等本次转移收尾之后再处理。
                           CHECK(self->send(Signal::Loaded));
                       })
                       .onEnter(Phase::Ready, [&journal] { journal.add("enter Ready"); })
                       .onTransition([&journal](const LoaderTransition& info) {
                           journal.add(info.to == Phase::Loading ? "-> Loading" : "-> Ready");
                       })
                       .build();
    self = &machine;

    REQUIRE(machine.send(Signal::Load));
    CHECK(journal.events ==
          std::vector<std::string>{"enter Loading", "-> Loading", "enter Ready", "-> Ready"});
    CHECK(machine.currentState() == Phase::Ready);
    CHECK(machine.pendingCount() == 0);
}

TEST_CASE("Signals from worker threads are drained on the dispatcher", "[statemachine]") {
    Dispatcher dispatcher;
    std::vector<Tick> applied;
    auto machine = Recorder::builder(Step::One)
                       .on(Step::One, Tick::A, Step::One)
                       .on(Step::One, Tick::B, Step::One)
                       .on(Step::One, Tick::C, Step::One)
                       .on(Step::One, Tick::D, Step::One)
                       .onTransition([&applied](const Transition<Step, Tick>& info) {
                           applied.push_back(info.signal);
                       })
                       .build(dispatcher);

    std::thread first([&machine] {
        machine.send(Tick::A);
        machine.send(Tick::B);
    });
    first.join();

    // 工作线程只入队：抽取还留在调度器队列里。
    CHECK(applied.empty());
    CHECK(machine.pendingCount() == 2);
    CHECK(dispatcher.pendingCount() == 1);

    CHECK(dispatcher.runPending() == 1);
    CHECK(applied == std::vector<Tick>{Tick::A, Tick::B});

    // 归属线程自己送信号时就地处理，不经过队列。
    CHECK(machine.send(Tick::C));
    CHECK(applied == std::vector<Tick>{Tick::A, Tick::B, Tick::C});
    CHECK(machine.pendingCount() == 0);

    std::thread second([&machine] {
        machine.send(Tick::D);
        machine.send(Tick::A);
    });
    second.join();
    CHECK(applied == std::vector<Tick>{Tick::A, Tick::B, Tick::C});
    CHECK(dispatcher.runPending() == 1);
    CHECK(applied == std::vector<Tick>{Tick::A, Tick::B, Tick::C, Tick::D, Tick::A});
    CHECK(machine.currentState() == Step::One);
}

TEST_CASE("Signals from worker threads serialize without a dispatcher", "[statemachine]") {
    std::vector<Tick> applied;
    auto machine = Recorder::builder(Step::One)
                       .on(Step::One, Tick::A, Step::One)
                       .on(Step::One, Tick::B, Step::One)
                       .onTransition([&applied](const Transition<Step, Tick>& info) {
                           applied.push_back(info.signal);
                       })
                       .build();

    std::thread worker([&machine] {
        for (int index = 0; index < 4; ++index) {
            machine.send(Tick::A);
            machine.send(Tick::B);
        }
    });
    worker.join();

    REQUIRE(applied.size() == 8);
    for (std::size_t index = 0; index < applied.size(); index += 2) {
        CHECK(applied[index] == Tick::A);
        CHECK(applied[index + 1] == Tick::B);
    }
    CHECK(machine.pendingCount() == 0);
}

TEST_CASE("Dispose drops pending signals and runs hooks in reverse", "[statemachine]") {
    Dispatcher dispatcher;
    std::vector<Tick> applied;
    std::vector<std::string> hooks;
    auto machine = Recorder::builder(Step::One)
                       .on(Step::One, Tick::A, Step::One)
                       .onTransition([&applied](const Transition<Step, Tick>& info) {
                           applied.push_back(info.signal);
                       })
                       .build(dispatcher);

    machine.onDispose([&hooks] { hooks.emplace_back("first"); });
    machine.onDispose([&hooks] { hooks.emplace_back("second"); });

    std::thread worker([&machine] { machine.send(Tick::A); });
    worker.join();
    REQUIRE(machine.pendingCount() == 1);

    machine.dispose();
    CHECK(machine.isDisposed());
    CHECK(machine.pendingCount() == 0);
    CHECK(hooks == std::vector<std::string>{"second", "first"});

    // 已经投递的抽取任务什么都不做，信号不会在销毁之后被应用。
    CHECK(dispatcher.runPending() == 1);
    CHECK(applied.empty());
    CHECK(machine.currentState() == Step::One);

    CHECK_FALSE(machine.send(Tick::B));
    machine.onDispose([&hooks] { hooks.emplace_back("late"); });
    CHECK(hooks.back() == "late");

    // 重复销毁只有第一次生效。
    machine.dispose();
    CHECK(hooks.size() == 3);
}

TEST_CASE("Animations started by the machine stop when it is disposed", "[statemachine]") {
    Dispatcher dispatcher;
    AnimationScheduler scheduler;
    Ref<Border> card(new Border(dispatcher));
    card->setProperty(Widget::OpacityProperty, 1.0f);

    auto machine = Loader::builder(Phase::Idle).label("Loader").build();
    machine.attachScheduler(scheduler);
    REQUIRE(machine.scheduler() == &scheduler);

    // 没有关联调度器时 play() 是空操作这一点由下一个用例覆盖。
    auto handle = machine.play(
        jewel::anim::tween((*card)[Widget::OpacityProperty], 0.0f, 1.0f, 100ms));
    REQUIRE(handle.isValid());
    CHECK(machine.animationCount() == 1);

    scheduler.advance(50ms);
    CHECK(handle.isRunning());
    CHECK(card->getProperty(Widget::OpacityProperty) == Catch::Approx(0.5f));

    machine.dispose();
    CHECK(handle.state() == PlayState::Stopped);
    CHECK(machine.animationCount() == 0);
    CHECK(scheduler.activeCount() == 0);

    // 取消而不是回退：停在被打断时的取值。
    scheduler.advance(50ms);
    CHECK(card->getProperty(Widget::OpacityProperty) == Catch::Approx(0.5f));

    // 销毁之后不再接受新的动画。
    CHECK_FALSE(machine.play(jewel::anim::tween((*card)[Widget::OpacityProperty], 1.0f, 100ms))
                    .isValid());
}

TEST_CASE("A machine without a scheduler rejects animations", "[statemachine]") {
    Dispatcher dispatcher;
    AnimationScheduler scheduler;
    Ref<Border> card(new Border(dispatcher));
    card->setProperty(Widget::OpacityProperty, 1.0f);

    auto machine = Loader::builder(Phase::Idle).build();
    CHECK(machine.scheduler() == nullptr);
    CHECK_FALSE(
        machine.play(jewel::anim::tween((*card)[Widget::OpacityProperty], 0.0f, 100ms)).isValid());
    CHECK(machine.animationCount() == 0);
    CHECK(scheduler.handleCount() == 0);
}

TEST_CASE("Moved-from state machines are inert", "[statemachine]") {
    auto machine = Loader::builder(Phase::Error)
                       .on(Phase::Error, Signal::Reset, Phase::Idle)
                       .build();

    Loader moved = std::move(machine);
    CHECK(moved.currentState() == Phase::Error);
    REQUIRE(moved.send(Signal::Reset));
    CHECK(moved.currentState() == Phase::Idle);

    CHECK_FALSE(machine.send(Signal::Reset));
    CHECK(machine.currentState() == Phase::Idle);
    CHECK(machine.isDisposed());

    // 移动赋值同样接管：旧配置先被销毁。
    auto other = Loader::builder(Phase::Ready).build();
    other = std::move(moved);
    CHECK(other.currentState() == Phase::Idle);
    CHECK(moved.isDisposed());
}

TEST_CASE("Unhandled policy names are readable", "[statemachine]") {
    CHECK(jewel::toString(UnhandledPolicy::Ignore) == "Ignore");
    CHECK(jewel::toString(UnhandledPolicy::Log) == "Log");
    CHECK(jewel::toString(UnhandledPolicy::Assert) == "Assert");
}
