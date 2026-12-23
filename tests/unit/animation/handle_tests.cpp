// 播放控制（设计 05 §11.4，S6.2）：状态机、回调、替换与调度器推进。
//
// 断言同时覆盖"状态怎么变"与"属性被写成什么"：句柄不只是计时器，它必须把值落在目标上。

#include <catch_amalgamated.hpp>

#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/core/dispatcher.hpp>

#include <chrono>
#include <string>
#include <vector>

using namespace std::chrono_literals;

using jewel::anim::AnimationHandle;
using jewel::anim::AnimationOptions;
using jewel::anim::AnimationScheduler;
using jewel::anim::FillMode;
using jewel::anim::PlaybackDirection;
using jewel::anim::PlayState;
using jewel::anim::Repeat;
using jewel::anim::StopReason;
using jewel::Control;
using jewel::Dispatcher;
using jewel::Ref;

namespace {

class Probe final : public Control {
public:
    explicit Probe(Dispatcher& dispatcher) : Control(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return jewel::TypeId(&s_type); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    float amount() const noexcept { return amount_; }

    // 属性键要取访问器的地址，因此访问器先声明，键后声明。
private:
    void writeAmount(float value) {
        amount_ = value;
        invalidatePaint();
    }

    float amountValue() const { return amount_; }

public:
    static inline const jewel::PropertyDescriptor<float> AmountProperty =
        jewel::detail::makeProperty<float, Probe, &Probe::writeAmount, &Probe::amountValue>(
            "Probe.Amount", jewel::Invalidation::Paint);

private:
    static inline const char s_type = 0;

    float amount_ = 0.0f;
};

// 记录回调顺序，便于断言"谁先谁后、各触发几次"。
struct Journal {
    std::vector<std::string> events;

    void add(std::string text) { events.push_back(std::move(text)); }
};

} // namespace

TEST_CASE("A handle starts idle until played", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationOptions options;
    options.autoStart = false;
    AnimationHandle handle = scheduler.start(
        jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms), options);

    CHECK(handle.isValid());
    CHECK(handle.state() == PlayState::Idle);
    CHECK(scheduler.handleCount() == 1);
    CHECK(scheduler.activeCount() == 0);

    scheduler.advance(50ms);
    CHECK(handle.state() == PlayState::Idle);
    CHECK(probe->amount() == 0.0f);

    handle.play();
    CHECK(handle.state() == PlayState::Running);
    CHECK(scheduler.activeCount() == 1);
    // 起点值在开始播放的那一次采样里就写下去了。
    CHECK(probe->amount() == Catch::Approx(0.0f));

    scheduler.advance(50ms);
    CHECK(probe->amount() == Catch::Approx(5.0f));
    CHECK(handle.currentTime() == 50ms);
}

TEST_CASE("Starting an animation wakes the frame driver", "[handle]") {
    // 调度器不产帧：宿主只在收到节拍时推进它。所以动画一开始就得有人被叫醒去排下一帧，
    // 否则控件已经把偏移写好了，画面要等下一次输入才动（"滚轮没反应，鼠标一动又动了"）。
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    int wakes = 0;
    scheduler.onAnimationStarted([&wakes] { ++wakes; });

    scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    CHECK(wakes == 1);

    // 不自动播放的那次不算"开始播放"：它还在等 `play()`。
    AnimationOptions manual;
    manual.autoStart = false;
    scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 20.0f, 100ms), manual);
    CHECK(wakes == 1);
}

TEST_CASE("Pause and resume keep the position", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    scheduler.advance(40ms);
    CHECK(probe->amount() == Catch::Approx(4.0f));

    handle.pause();
    CHECK(handle.isPaused());
    scheduler.advance(30ms);
    CHECK(probe->amount() == Catch::Approx(4.0f));
    CHECK(handle.currentTime() == 40ms);

    handle.resume();
    CHECK(handle.isRunning());
    scheduler.advance(30ms);
    CHECK(probe->amount() == Catch::Approx(7.0f));
    CHECK(handle.currentTime() == 70ms);
}

TEST_CASE("Completion fires the callbacks once", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;
    Journal journal;

    AnimationOptions options;
    options.fill = FillMode::Forwards;
    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms), options);
    handle.onCompleted([&journal] { journal.add("completed"); });
    handle.onStopped([&journal](StopReason reason) {
        journal.add(reason == StopReason::Completed ? "stopped:completed" : "stopped:other");
    });

    scheduler.advance(60ms);
    CHECK(handle.isRunning());
    scheduler.advance(40ms);
    CHECK(handle.state() == PlayState::Completed);
    CHECK(probe->amount() == Catch::Approx(10.0f));
    REQUIRE(journal.events.size() == 2);
    CHECK(journal.events[0] == "stopped:completed");
    CHECK(journal.events[1] == "completed");

    // 完成之后不再推进，也就不会重复触发回调。
    scheduler.advance(100ms);
    CHECK(journal.events.size() == 2);
    CHECK(handle.isFinished());
}

TEST_CASE("Stop reverts while cancel keeps the value", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    probe->setProperty(Probe::AmountProperty, 3.0f);
    AnimationHandle stopHandle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 13.0f, 100ms));
    scheduler.advance(50ms);
    CHECK(probe->amount() == Catch::Approx(8.0f));
    stopHandle.stop();
    CHECK(stopHandle.state() == PlayState::Stopped);
    // 默认填充不含"向后"，因此回到动画创建时记录的起点值。
    CHECK(probe->amount() == Catch::Approx(3.0f));

    probe->setProperty(Probe::AmountProperty, 3.0f);
    AnimationHandle cancelHandle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 13.0f, 100ms));
    scheduler.advance(50ms);
    cancelHandle.cancel();
    CHECK(cancelHandle.state() == PlayState::Stopped);
    CHECK(probe->amount() == Catch::Approx(8.0f));
}

TEST_CASE("Backwards fill decides what stop restores", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    probe->setProperty(Probe::AmountProperty, 2.0f);
    AnimationOptions options;
    options.fill = FillMode::Backwards;
    // 起点写 5，因此"回退到动画起点值"应该是 5 而不是创建时的 2。
    AnimationHandle handle = scheduler.start(
        jewel::anim::tween((*probe)[Probe::AmountProperty], 5.0f, 10.0f, 100ms), options);
    scheduler.advance(50ms);
    handle.stop();
    CHECK(probe->amount() == Catch::Approx(5.0f));
}

TEST_CASE("Finish jumps to the end", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;
    Journal journal;

    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    handle.onCompleted([&journal] { journal.add("completed"); });
    handle.onStopped([&journal](StopReason) { journal.add("stopped"); });

    scheduler.advance(20ms);
    handle.finish();
    CHECK(handle.state() == PlayState::Completed);
    CHECK(probe->amount() == Catch::Approx(10.0f));
    CHECK(handle.currentTime() == 100ms);
    REQUIRE(journal.events.size() == 2);
    CHECK(journal.events[0] == "stopped");
    CHECK(journal.events[1] == "completed");
}

TEST_CASE("Seek jumps and completes at the end", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    handle.seek(30ms);
    CHECK(probe->amount() == Catch::Approx(3.0f));
    CHECK(handle.currentTime() == 30ms);
    // 越界按两端截断。
    handle.seek(-50ms);
    CHECK(handle.currentTime() == 0ms);
    CHECK(probe->amount() == Catch::Approx(0.0f));

    handle.seek(100ms);
    CHECK(handle.state() == PlayState::Completed);
    CHECK(probe->amount() == Catch::Approx(10.0f));
    // 结束之后再跳回中间：重新进入播放状态不符合 WPF 语义，这里只要求位置与取值正确。
    handle.seek(20ms);
    CHECK(handle.currentTime() == 20ms);
    CHECK(probe->amount() == Catch::Approx(2.0f));
}

TEST_CASE("Reverse continues from the current position", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    scheduler.advance(30ms);
    CHECK(probe->amount() == Catch::Approx(3.0f));

    handle.reverse();
    CHECK(handle.options().direction == PlaybackDirection::Reverse);
    // 仍在 30% 的位置，但呈现方向反过来：3 变成 7。
    CHECK(probe->amount() == Catch::Approx(7.0f));

    scheduler.advance(10ms);
    CHECK(probe->amount() == Catch::Approx(6.0f));
}

TEST_CASE("A negative rate plays backwards to the start", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    scheduler.advance(80ms);
    CHECK(probe->amount() == Catch::Approx(8.0f));

    handle.setPlaybackRate(-1.0f);
    scheduler.advance(30ms);
    CHECK(probe->amount() == Catch::Approx(5.0f));
    scheduler.advance(100ms);
    CHECK(handle.state() == PlayState::Completed);
    CHECK(probe->amount() == Catch::Approx(0.0f));
}

TEST_CASE("Iterations and repetition", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;
    std::vector<int> iterations;

    AnimationOptions options;
    options.repeat = Repeat::count(3);
    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms), options);
    handle.onIteration([&iterations](int index) { iterations.push_back(index); });

    scheduler.advance(50ms);
    CHECK(handle.currentIteration() == 0);
    scheduler.advance(100ms); // 150ms → 第二个周期
    CHECK(handle.currentIteration() == 1);
    CHECK(probe->amount() == Catch::Approx(5.0f));
    scheduler.advance(60ms); // 210ms → 第三个周期
    CHECK(handle.currentIteration() == 2);
    REQUIRE(iterations.size() == 2);
    CHECK(iterations[0] == 1);
    CHECK(iterations[1] == 2);

    scheduler.advance(100ms); // 310ms → 超过三个周期
    CHECK(handle.state() == PlayState::Completed);
    CHECK(iterations.size() == 2);
}

TEST_CASE("Infinite repeats never complete", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationOptions options;
    options.repeat = Repeat::forever();
    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms), options);

    for (int step = 0; step < 40; ++step) {
        scheduler.advance(25ms);
    }
    CHECK(handle.state() == PlayState::Running);
    CHECK(handle.currentIteration() == 10);
    CHECK(handle.duration() == 100ms);
    CHECK_FALSE(scheduler.empty());
}

TEST_CASE("Alternate direction folds every other cycle", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    AnimationOptions options;
    options.repeat = Repeat::count(2);
    options.direction = PlaybackDirection::Alternate;
    AnimationHandle handle =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms), options);

    scheduler.advance(25ms);
    CHECK(probe->amount() == Catch::Approx(2.5f));
    scheduler.advance(100ms); // 进入第二个周期，方向折返
    CHECK(handle.currentIteration() == 1);
    CHECK(probe->amount() == Catch::Approx(7.5f));
}

TEST_CASE("A new animation on the same channel replaces the old one", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;
    Journal journal;

    AnimationHandle first =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
    first.onStopped([&journal](StopReason reason) {
        journal.add(reason == StopReason::Replaced ? "replaced" : "other");
    });
    scheduler.advance(50ms);
    CHECK(probe->amount() == Catch::Approx(5.0f));

    AnimationHandle second =
        scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 20.0f, 100ms));
    REQUIRE(journal.events.size() == 1);
    CHECK(journal.events[0] == "replaced");
    CHECK(first.state() == PlayState::Stopped);

    // 替换不回退取值：新动画立刻接管，起点是替换那一刻的当前值。
    CHECK(second.state() == PlayState::Running);
    CHECK(probe->amount() == Catch::Approx(5.0f));
    scheduler.advance(50ms);
    CHECK(probe->amount() == Catch::Approx(12.5f));

    // 一个句柄只推进一次：旧句柄已从登记表移除。
    CHECK(scheduler.handleCount() == 1);
    CHECK(scheduler.activeCount() == 1);
}

TEST_CASE("Different sub channels do not replace each other", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    jewel::anim::PropertyTarget<float> whole = (*probe)[Probe::AmountProperty];
    const jewel::anim::PropertyTarget<float> half =
        whole.sub<float>(1, [](float value) { return value * 0.5f; },
                         [](float& target, float value) { target = value * 2.0f; });
    const jewel::anim::PropertyTarget<float> quarter =
        whole.sub<float>(2, [](float value) { return value * 0.25f; },
                         [](float& target, float value) { target = value * 4.0f; });

    AnimationHandle first = scheduler.start(jewel::anim::tween(half, 0.0f, 1.0f, 100ms));
    AnimationHandle second = scheduler.start(jewel::anim::tween(quarter, 0.0f, 1.0f, 100ms));
    CHECK(first.isRunning());
    CHECK(second.isRunning());
    CHECK(scheduler.handleCount() == 2);

    // 整属性动画与子通道动画冲突：它会把两个子通道都替换掉。
    AnimationHandle wholeHandle =
        scheduler.start(jewel::anim::tween(whole, 4.0f, 5.0f, 100ms));
    CHECK(wholeHandle.isRunning());
    CHECK(first.state() == PlayState::Stopped);
    CHECK(second.state() == PlayState::Stopped);
    CHECK(scheduler.handleCount() == 1);
}

TEST_CASE("Dropped handles are pruned by the scheduler", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    AnimationScheduler scheduler;

    {
        AnimationHandle temporary =
            scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 10.0f, 100ms));
        CHECK(scheduler.handleCount() == 1);
        scheduler.advance(10ms);
        CHECK(probe->amount() == Catch::Approx(1.0f));
    }
    // 最后一个句柄销毁后播放状态随之释放，推进时顺手清理登记表。
    scheduler.advance(10ms);
    CHECK(scheduler.handleCount() == 0);
    CHECK(scheduler.empty());
    CHECK(probe->amount() == Catch::Approx(1.0f));
}

TEST_CASE("StopAll terminates every handle", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> first(new Probe(dispatcher));
    Ref<Probe> second(new Probe(dispatcher));
    AnimationScheduler scheduler;
    Journal journal;

    AnimationHandle a =
        scheduler.start(jewel::anim::tween((*first)[Probe::AmountProperty], 10.0f, 100ms));
    AnimationHandle b =
        scheduler.start(jewel::anim::tween((*second)[Probe::AmountProperty], 10.0f, 100ms));
    a.onStopped([&journal](StopReason reason) {
        journal.add(reason == StopReason::OwnerUnmounted ? "unmounted" : "other");
    });

    scheduler.stopAll(StopReason::OwnerUnmounted);
    CHECK(a.state() == PlayState::Stopped);
    CHECK(b.state() == PlayState::Stopped);
    REQUIRE(journal.events.size() == 1);
    CHECK(journal.events[0] == "unmounted");
    CHECK(scheduler.empty());
}

TEST_CASE("Stepping is deterministic", "[handle]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));

    const auto run = [&probe] {
        probe->setProperty(Probe::AmountProperty, 0.0f);
        AnimationScheduler scheduler;
        AnimationHandle handle =
            scheduler.start(jewel::anim::tween((*probe)[Probe::AmountProperty], 100.0f, 200ms));
        std::vector<float> samples;
        for (int step = 0; step < 12; ++step) {
            scheduler.advance(10ms);
            samples.push_back(probe->amount());
        }
        CHECK(handle.state() == PlayState::Running);
        return samples;
    };

    const std::vector<float> first = run();
    const std::vector<float> second = run();
    CHECK(first == second);
    REQUIRE(!first.empty());
    // 单调递增：线性 tween 的中间采样不会回头。
    for (std::size_t index = 1; index < first.size(); ++index) {
        CHECK(first[index] >= first[index - 1]);
    }
}

TEST_CASE("An empty handle ignores every control call", "[handle]") {
    AnimationHandle handle;
    CHECK_FALSE(handle.isValid());
    CHECK(handle.state() == PlayState::Idle);
    CHECK(handle.duration() == 0ms);
    CHECK(handle.currentTime() == 0ms);
    CHECK(handle.currentIteration() == 0);
    CHECK(handle.channels().empty());

    handle.play();
    handle.pause();
    handle.resume();
    handle.stop();
    handle.cancel();
    handle.finish();
    handle.reverse();
    handle.seek(10ms);
    handle.setPlaybackRate(2.0f);
    handle.setRepeat(Repeat::forever());
    handle.setDirection(PlaybackDirection::Reverse);
    handle.onCompleted({});
    handle.onStopped({});
    handle.onIteration({});
    CHECK(handle.state() == PlayState::Idle);
}
