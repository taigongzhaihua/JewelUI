// 状态机（设计 05 §10，里程碑 S6.3）。
//
// 示例不创建窗口：信号可以从任意线程送入，由归属调度器线程按到达顺序处理；进入动作里
// 启动的动画挂在同一个调度器上，由 `advance()` 推进。真实应用在消息循环里调用
// `Dispatcher::runPending()`，在帧回调里调用 `advance()`；控件卸载时调用 `dispose()`
// 即可一次性丢弃待处理信号、取消动画并释放伴生资源。

#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/state_machine.hpp>

#include <chrono>
#include <iostream>
#include <thread>

using namespace std::chrono_literals;

namespace {

enum class Phase { Idle, Loading, Ready, Error };
enum class Signal { Load, Loaded, Failed, Reset };

using Loader = jewel::StateMachine<Phase, Signal>;

const char* name(Phase phase) {
    switch (phase) {
    case Phase::Idle:
        return "Idle";
    case Phase::Loading:
        return "Loading";
    case Phase::Ready:
        return "Ready";
    case Phase::Error:
        return "Error";
    }
    return "?";
}

const char* name(Signal signal) {
    switch (signal) {
    case Signal::Load:
        return "Load";
    case Signal::Loaded:
        return "Loaded";
    case Signal::Failed:
        return "Failed";
    case Signal::Reset:
        return "Reset";
    }
    return "?";
}

} // namespace

namespace {

// 并行区域：一个按钮同时具备"指针 / 焦点 / 勾选"三组正交状态。
enum class Visual { Idle, Hover, Press, Unfocused, Focused, Off, On };
enum class Gesture { Enter, Leave, Down, Up, Focus, Blur, Toggle, Disable };

const char* name(Visual value) {
    switch (value) {
    case Visual::Idle:
        return "Idle";
    case Visual::Hover:
        return "Hover";
    case Visual::Press:
        return "Press";
    case Visual::Unfocused:
        return "Unfocused";
    case Visual::Focused:
        return "Focused";
    case Visual::Off:
        return "Off";
    case Visual::On:
        return "On";
    }
    return "?";
}

void printRegions(const jewel::ParallelStateMachine<Visual, Gesture>& machine) {
    std::cout << "  ";
    for (std::size_t index = 0; index < machine.regionCount(); ++index) {
        const std::string_view region = machine.regionName(index);
        std::cout << region << "=" << name(machine.currentState(region)) << "  ";
    }
    std::cout << "\n";
}

int parallelDemo() {
    std::cout << "\n并行区域：一条信号广播给所有区域\n";
    int joined = 0;
    auto visuals = jewel::ParallelStateMachine<Visual, Gesture>::builder("Button")
                       .region("pointer", Visual::Idle)
                       .on(Visual::Idle, Gesture::Enter, Visual::Hover)
                       .on(Visual::Hover, Gesture::Leave, Visual::Idle)
                       .on(Visual::Hover, Gesture::Down, Visual::Press)
                       .on(Visual::Press, Gesture::Up, Visual::Hover)
                       .region("focus", Visual::Unfocused)
                       .on(Visual::Unfocused, Gesture::Focus, Visual::Focused)
                       .on(Visual::Focused, Gesture::Blur, Visual::Unfocused)
                       .region("checked", Visual::Off)
                       .on(Visual::Off, Gesture::Toggle, Visual::On)
                       .on(Visual::On, Gesture::Toggle, Visual::Off)
                       .join("悬停且聚焦",
                             [](std::span<const Visual> states) {
                                 return states[0] == Visual::Hover &&
                                        states[1] == Visual::Focused;
                             },
                             [&joined] {
                                 ++joined;
                                 std::cout << "  汇合条件成立：悬停且聚焦\n";
                             })
                       .unhandled(jewel::UnhandledPolicy::Ignore)
                       .build();
    printRegions(visuals);

    for (const Gesture gesture :
         {Gesture::Enter, Gesture::Focus, Gesture::Down, Gesture::Toggle}) {
        std::cout << "广播信号 " << static_cast<int>(gesture) << "\n";
        visuals.send(gesture);
        printRegions(visuals);
    }
    // 没有任何区域认识 Disable：整条信号按未处理计数一次。
    std::cout << "广播信号 Disable\n";
    visuals.send(Gesture::Disable);
    std::cout << "  没有区域接受 Disable，未处理累计 " << visuals.unhandledCount()
              << " 条，汇合触发 " << joined << " 次\n";
    return 0;
}

} // namespace

int main() {
    jewel::Dispatcher dispatcher;
    jewel::anim::AnimationScheduler scheduler;
    jewel::Ref<jewel::Border> card(new jewel::Border(dispatcher));
    card->setProperty(jewel::Widget::OpacityKey, 0.0f);

    // 进入动作要访问状态机自身，所以先留一个指针，`build()` 之后再填。
    Loader* self = nullptr;
    auto machine = Loader::builder(Phase::Idle)
                       .label("Loader")
                       .on(Phase::Idle, Signal::Load, Phase::Loading)
                       .on(Phase::Loading, Signal::Loaded, Phase::Ready)
                       .on(Phase::Loading, Signal::Failed, Phase::Error)
                       .on(Phase::Error, Signal::Reset, Phase::Idle)
                       .onEnter(Phase::Loading, [&] {
                           std::cout << "  淡入：启动 200ms 不透明度动画\n";
                           self->play(jewel::anim::tween(
                               (*card)[jewel::Widget::OpacityKey], 1.0f, 200ms));
                       })
                       .onTransition([](const Loader::transition_type& info) {
                           std::cout << "  " << name(info.from) << " --" << name(info.signal)
                                     << "--> " << name(info.to) << "\n";
                       })
                       .build(dispatcher);
    self = &machine;
    machine.attachScheduler(scheduler);
    machine.onDispose([] { std::cout << "  dispose：释放绑定与计时器\n"; });

    std::cout << "初始状态：" << name(machine.currentState()) << "\n";

    // 工作线程只负责送信号，处理发生在归属线程（这里用 runPending() 模拟消息循环）。
    std::thread worker([&machine] { machine.send(Signal::Load); });
    worker.join();
    std::cout << "收到 Load，待处理 " << machine.pendingCount() << " 条\n";
    dispatcher.runPending();
    std::cout << "状态：" << name(machine.currentState()) << "，动画 " << machine.animationCount()
              << " 个\n";

    // 动画走完一半时再送下一条信号：动画与状态机互不阻塞。
    scheduler.advance(100ms);
    std::cout << "推进 100ms，不透明度 " << card->getProperty(jewel::Widget::OpacityKey) << "\n";
    machine.send(Signal::Loaded);
    std::cout << "状态：" << name(machine.currentState()) << "\n";
    scheduler.advance(100ms);
    std::cout << "动画完成，不透明度 " << card->getProperty(jewel::Widget::OpacityKey)
              << "，活动动画 " << scheduler.activeCount() << " 个\n";

    // 从 Ready 送 Failed 没有转移：按未处理信号记录一条告警。
    machine.send(Signal::Failed);
    std::cout << "未处理信号累计 " << machine.unhandledCount() << " 条\n";

    // 卸载：丢弃待处理信号、取消动画、执行销毁钩子。
    machine.dispose();
    std::cout << "销毁后：已销毁=" << (machine.isDisposed() ? "是" : "否") << "，动画 "
              << machine.animationCount() << " 个，send 返回 "
              << (machine.send(Signal::Reset) ? "true" : "false") << "\n";

    return parallelDemo();
}
