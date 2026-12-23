// 视觉状态组（设计 05 §10.5，WPF 状态组语义）：每组一个枚举、组名是字符串、主动切换、
// 事件订阅驱动行为、线程与生命周期。
//
// 与 `state_machine_tests.cpp` 的分工：那边测"信号 × 转移表"的逻辑状态机，这边测外观
// 状态组——控件自己决定什么时候切到哪里，框架只保证顺序、通知与清理。

#include <catch_amalgamated.hpp>

#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/state_machine.hpp>
#include <jewel/ui/visual_states.hpp>
#include <jewel/ui/widget.hpp>

#include <chrono>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

using jewel::anim::AnimationScheduler;
using jewel::Border;
using jewel::Dispatcher;
using jewel::Ref;
using jewel::StateGroupDecl;
using jewel::UnhandledPolicy;
using jewel::VisualStateManager;
using jewel::Widget;

namespace {

// 三组互斥状态，每组一个枚举：自定义控件可以声明自己的状态，不必改共享枚举。
enum class Common { Normal, PointerOver, Pressed, Disabled };
enum class Focus { Unfocused, Focused };
enum class Check { Off, On, Indeterminate };

const char* name(Common state) {
    switch (state) {
    case Common::Normal:
        return "Normal";
    case Common::PointerOver:
        return "PointerOver";
    case Common::Pressed:
        return "Pressed";
    case Common::Disabled:
        return "Disabled";
    }
    return "?";
}

// 一组一组的声明，写法与 `State<>(...)` 一致。
VisualStateManager::Builder buttonStates() {
    return VisualStateManager::builder("Button")
        .group(StateGroupDecl<Common>("CommonStates", Common::Normal).names(
            [](Common state) { return std::string(name(state)); }))
        .group(StateGroupDecl<Focus>("FocusStates", Focus::Unfocused))
        .group(StateGroupDecl<Check>("CheckStates", Check::Off));
}

// 记录状态变化，便于断言顺序。
struct Journal {
    std::vector<std::string> events;

    void add(std::string text) { events.push_back(std::move(text)); }
};

} // namespace

TEST_CASE("A visual state manager declares one group per state enum", "[visualstates]") {
    auto states = buttonStates().build();

    REQUIRE(states.groupCount() == 3);
    CHECK(states.groupName(0) == "CommonStates");
    CHECK(states.groupName(1) == "FocusStates");
    CHECK(states.groupName(2) == "CheckStates");

    // 组按枚举类型定位，组名只用于诊断与工具。
    CHECK(states.hasGroup<Common>());
    CHECK(states.hasGroup("CommonStates"));
    CHECK(states.hasGroup<Check>());
    CHECK_FALSE(states.hasGroup("SelectionStates"));

    // 每组停在声明的初始状态，且初始状态不执行进入动作。
    CHECK(states.currentState<Common>() == Common::Normal);
    CHECK(states.currentState<Focus>() == Focus::Unfocused);
    CHECK(states.currentState<Check>() == Check::Off);
    // 诊断名来自 `names()`；没设的组退回枚举数值。
    CHECK(states.currentStateName("CommonStates") == "Normal");
}

TEST_CASE("goToState switches one group at a time", "[visualstates]") {
    auto states = buttonStates().build();

    REQUIRE(states.goToState(Common::PointerOver));
    CHECK(states.currentState<Common>() == Common::PointerOver);
    // 其他组不动：状态组是并行的，不是互斥的。
    CHECK(states.currentState<Focus>() == Focus::Unfocused);

    REQUIRE(states.goToState(Focus::Focused));
    REQUIRE(states.goToState(Check::On));
    CHECK(states.currentState<Common>() == Common::PointerOver);
    CHECK(states.currentState<Focus>() == Focus::Focused);
    CHECK(states.currentState<Check>() == Check::On);

    // 切到当前状态是空操作：入队但什么都不做。
    CHECK(states.goToState(Focus::Focused));
    CHECK(states.currentState<Focus>() == Focus::Focused);
    CHECK(states.unhandledCount() == 0);
}

TEST_CASE("Enter and exit actions bracket the change", "[visualstates]") {
    Journal journal;
    auto states = VisualStateManager::builder("Button")
                      .group(StateGroupDecl<Common>("CommonStates", Common::Normal)
                                 .onEnter(Common::PointerOver, [&journal] {
                                     journal.add("enter over");
                                 })
                                 .onExit(Common::PointerOver, [&journal] {
                                     journal.add("exit over");
                                 })
                                 .onEnter(Common::Pressed, [&journal] {
                                     journal.add("enter pressed");
                                 }))
                      .build();

    REQUIRE(states.goToState(Common::PointerOver));
    CHECK(journal.events == std::vector<std::string>{"enter over"});

    REQUIRE(states.goToState(Common::Pressed));
    CHECK(journal.events ==
          std::vector<std::string>{"enter over", "exit over", "enter pressed"});

    // 自切换不重跑动作。
    REQUIRE(states.goToState(Common::Pressed));
    CHECK(journal.events.size() == 3);
}

TEST_CASE("Subscribers see the whole state change", "[visualstates]") {
    auto states = buttonStates().build();

    Journal journal;
    std::vector<std::pair<Focus, Focus>> focusChanges;
    auto anyGroup = states.subscribe([&journal](const VisualStateManager::StateChange& info) {
        journal.add(std::string(info.group) + " " + info.from + "->" + info.to);
    });
    auto focusOnly = states.subscribe<Focus>(
        [&focusChanges](Focus from, Focus to) { focusChanges.emplace_back(from, to); });

    REQUIRE(states.goToState(Common::PointerOver));
    CHECK(journal.events == std::vector<std::string>{"CommonStates Normal->PointerOver"});
    CHECK(focusChanges.empty());

    REQUIRE(states.goToState(Focus::Focused));
    REQUIRE(focusChanges.size() == 1);
    CHECK(focusChanges[0].first == Focus::Unfocused);
    CHECK(focusChanges[0].second == Focus::Focused);
    // 诊断名默认是枚举的数值（Focus 组没设 namer）。
    CHECK(journal.events.size() == 2);

    // 撤销订阅只影响自己。
    focusOnly.unsubscribe();
    REQUIRE(states.goToState(Focus::Unfocused));
    CHECK(focusChanges.size() == 1);
    CHECK(anyGroup.active());
}

TEST_CASE("A subscriber can drive behaviour from the change", "[visualstates]") {
    // 订阅 → 启动动画：状态变化本身就是行为链条的起点。
    Dispatcher dispatcher;
    AnimationScheduler scheduler;
    Ref<Border> card(new Border(dispatcher));
    card->setProperty(Widget::OpacityProperty, 0.0f);

    auto states = buttonStates().build(dispatcher);
    states.attachScheduler(scheduler);
    auto subscription = states.subscribe<Common>(
        [&](Common, Common to) {
            if (to == Common::PointerOver) {
                states.play(jewel::anim::tween((*card)[Widget::OpacityProperty], 1.0f, 100ms));
            }
        });

    REQUIRE(states.goToState(Common::PointerOver));
    dispatcher.runPending();
    CHECK(states.currentState<Common>() == Common::PointerOver);
    CHECK(states.animationCount() == 1);

    scheduler.advance(100ms);
    CHECK(card->getProperty(Widget::OpacityProperty) == Catch::Approx(1.0f));
    CHECK(states.animationCount() == 0);
}

TEST_CASE("A worker thread only queues visual state changes", "[visualstates]") {
    Dispatcher dispatcher;
    auto states = buttonStates().build(dispatcher);

    std::thread worker([&states] {
        states.goToState(Common::PointerOver);
        states.goToState(Focus::Focused);
    });
    worker.join();

    CHECK(states.pendingCount() == 2);
    CHECK(states.currentState<Common>() == Common::Normal);

    CHECK(dispatcher.runPending() == 1);
    CHECK(states.currentState<Common>() == Common::PointerOver);
    CHECK(states.currentState<Focus>() == Focus::Focused);
}

TEST_CASE("A visual state manager disposes like the other machines", "[visualstates]") {
    auto states = buttonStates().unhandled(UnhandledPolicy::Ignore).build();
    int disposed = 0;
    states.onDispose([&disposed] { ++disposed; });

    states.dispose();
    CHECK(disposed == 1);
    CHECK(states.isDisposed());
    CHECK_FALSE(states.goToState(Common::Pressed));
    CHECK(states.currentState<Common>() == Common::Normal);
}

TEST_CASE("Moved-from visual state managers are inert", "[visualstates]") {
    auto states = buttonStates().build();
    VisualStateManager moved = std::move(states);
    CHECK(moved.goToState(Check::On));
    CHECK(moved.currentState<Check>() == Check::On);

    CHECK_FALSE(states.goToState(Check::Off));
    CHECK(states.isDisposed());
}
