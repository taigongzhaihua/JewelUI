// 动画时间模型（设计 05 §11，S6.1）：缓动、时间线、两端插值与关键帧。
//
// 断言用解析量：曲线的端点与单调性、各阶段的进度、插值的解析值，不依赖具体实现。

#include <catch_amalgamated.hpp>

#include <jewel/animation/easing.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/animation/tween.hpp>

#include <chrono>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

using jewel::anim::Duration;
using jewel::anim::Easing;
using jewel::anim::FillMode;
using jewel::anim::Keyframe;
using jewel::anim::Keyframes;
using jewel::anim::PlaybackDirection;
using jewel::anim::Repeat;
using jewel::anim::Timeline;
using jewel::anim::TimelineStatus;
using jewel::anim::Tween;

namespace {

// 单调缓动：采样 11 个点后逐个比较，比逐点写死数值更能挡住整体走形。
bool monotone(const Easing& curve) {
    float previous = 0.0f;
    for (int step = 0; step <= 10; ++step) {
        const float value = curve(static_cast<float>(step) / 10.0f);
        if (value < previous) {
            return false;
        }
        previous = value;
    }
    return true;
}

float peak(const Easing& curve) {
    float maximum = 0.0f;
    for (int step = 0; step <= 100; ++step) {
        maximum = (std::max)(maximum, curve(static_cast<float>(step) / 100.0f));
    }
    return maximum;
}

} // namespace

TEST_CASE("Every easing curve pins both endpoints", "[easing]") {
    const Easing curves[] = {Easing{},
                             jewel::anim::Linear,
                             jewel::anim::InQuad,
                             jewel::anim::OutQuad,
                             jewel::anim::InOutQuad,
                             jewel::anim::InCubic,
                             jewel::anim::OutCubic,
                             jewel::anim::InOutCubic,
                             jewel::anim::InQuint,
                             jewel::anim::OutQuint,
                             jewel::anim::InOutQuint,
                             jewel::anim::InBack,
                             jewel::anim::OutBack,
                             jewel::anim::InOutBack,
                             Easing::spring(180.0f, 18.0f)};
    for (const Easing& curve : curves) {
        CHECK(curve(0.0f) == 0.0f);
        CHECK(curve(1.0f) == 1.0f);
        // 越界与 NaN 都按端点处理，不会把非法值带进插值。
        CHECK(curve(-0.5f) == 0.0f);
        CHECK(curve(1.5f) == 1.0f);
        CHECK(curve(std::nanf("")) == 0.0f);
    }
}

TEST_CASE("Linear curves are recognised so callers can skip evaluation", "[easing]") {
    CHECK(Easing{}.isLinear());
    CHECK(jewel::anim::Linear.isLinear());
    // 控制点落在对角线上就是线性曲线，不必是 0..1 的那两个端点。
    CHECK(Easing{0.25f, 0.25f, 0.75f, 0.75f}.isLinear());
    CHECK_FALSE(jewel::anim::OutCubic.isLinear());
    CHECK_FALSE(Easing::spring(180.0f, 18.0f).isLinear());

    const Easing curve{0.25f, 0.25f, 0.75f, 0.75f};
    CHECK(curve(0.3f) == Catch::Approx(0.3f).margin(1e-4));
    CHECK(Easing{}.kind() == Easing::Kind::CubicBezier);
    CHECK(Easing::spring(180.0f, 18.0f).kind() == Easing::Kind::Spring);
}

TEST_CASE("Bezier presets keep their shape", "[easing]") {
    // 缓停类曲线前半段就把大部分进度走完，慢起类相反。
    CHECK(jewel::anim::OutCubic(0.5f) > 0.8f);
    CHECK(jewel::anim::InCubic(0.5f) < 0.2f);
    CHECK(jewel::anim::OutQuint(0.5f) > jewel::anim::OutCubic(0.5f));
    CHECK(jewel::anim::InQuint(0.5f) < jewel::anim::InCubic(0.5f));

    // 单调曲线不允许回头；回弹曲线必须真的越过 1。
    for (const Easing& curve : {jewel::anim::InQuad, jewel::anim::OutQuad, jewel::anim::InOutQuad,
                                jewel::anim::InCubic, jewel::anim::OutCubic,
                                jewel::anim::InOutCubic, jewel::anim::InQuint,
                                jewel::anim::OutQuint, jewel::anim::InOutQuint}) {
        CHECK(monotone(curve));
    }
    CHECK(peak(jewel::anim::OutBack) > 1.01f);
    CHECK(peak(jewel::anim::InOutBack) > 1.01f);

    // 控制点可以往返读取；弹簧参数同理。
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    jewel::anim::OutCubic.bezierPoints(x1, y1, x2, y2);
    CHECK(x1 == 0.215f);
    CHECK(y1 == 0.61f);
    CHECK(x2 == 0.355f);
    CHECK(y2 == 1.0f);
    float stiffness = 0.0f;
    float damping = 0.0f;
    Easing::spring(180.0f, 18.0f).springParameters(stiffness, damping);
    CHECK(stiffness == 180.0f);
    CHECK(damping == 18.0f);
}

TEST_CASE("Spring curves overshoot and still land on the target", "[easing]") {
    const Easing spring = Easing::spring(180.0f, 18.0f);
    CHECK(spring(1.0f) == 1.0f);
    CHECK(peak(spring) > 1.01f);

    // 阻尼越大越不越界；非法刚度退化成线性，不会产生 NaN。
    const Easing critical = Easing::spring(180.0f, 100.0f);
    CHECK(monotone(critical));
    CHECK(critical(0.5f) > 0.0f);
    CHECK(critical(0.5f) < 1.0f);
    CHECK(Easing::spring(0.0f, 10.0f).isLinear());
    CHECK(Easing::spring(-1.0f, 10.0f).isLinear());
    CHECK(Easing{std::nanf(""), 0.0f, 0.5f, 1.0f}.isLinear());
}

TEST_CASE("A timeline walks through before, active and after", "[timeline]") {
    const Timeline timeline{.beginTime = 100ms, .duration = 200ms};

    const jewel::anim::TimelineSample before = timeline.sample(50ms);
    CHECK(before.status == TimelineStatus::Before);
    CHECK_FALSE(before.apply);
    CHECK_FALSE(before.completed);
    CHECK(before.progress == 0.0f);

    const jewel::anim::TimelineSample start = timeline.sample(100ms);
    CHECK(start.status == TimelineStatus::Active);
    CHECK(start.apply);
    CHECK(start.iteration == 0);
    CHECK(start.progress == 0.0f);

    const jewel::anim::TimelineSample middle = timeline.sample(200ms);
    CHECK(middle.status == TimelineStatus::Active);
    CHECK(middle.progress == Catch::Approx(0.5f));

    const jewel::anim::TimelineSample end = timeline.sample(300ms);
    CHECK(end.status == TimelineStatus::After);
    CHECK(end.completed);
    CHECK_FALSE(end.apply);
    CHECK(end.progress == 1.0f);

    CHECK(timeline.activeDuration() == 200ms);
    CHECK(timeline.totalDuration() == 300ms);
    CHECK_FALSE(timeline.isForever());
}

TEST_CASE("The delay only shifts the active period", "[timeline]") {
    const Timeline delayed{.beginTime = 500ms, .duration = 100ms, .fill = FillMode::Both};
    CHECK(delayed.sample(0ms).apply);
    CHECK(delayed.sample(0ms).progress == 0.0f);
    CHECK(delayed.sample(499ms).apply);
    CHECK(delayed.sample(500ms).progress == 0.0f);
    CHECK(delayed.sample(550ms).progress == Catch::Approx(0.5f));
    CHECK(delayed.sample(600ms).progress == 1.0f);
    CHECK(delayed.sample(600ms).completed);
    CHECK(delayed.totalDuration() == 600ms);

    // 负的延迟按 0 处理，播放头立刻进入活动期。
    const Timeline immediate{.beginTime = -100ms, .duration = 100ms};
    CHECK(immediate.sample(0ms).status == TimelineStatus::Active);
    CHECK(immediate.totalDuration() == 100ms);
}

TEST_CASE("Fill modes decide what happens outside the active period", "[timeline]") {
    const Timeline base{.duration = 100ms};
    const auto sampleWith = [base](FillMode fill, Duration time) {
        Timeline timeline = base;
        timeline.fill = fill;
        return timeline.sample(time);
    };

    CHECK_FALSE(sampleWith(FillMode::None, -10ms).apply);
    CHECK_FALSE(sampleWith(FillMode::None, 200ms).apply);
    CHECK(sampleWith(FillMode::Forwards, -10ms).apply == false);
    CHECK(sampleWith(FillMode::Forwards, 200ms).apply);
    CHECK(sampleWith(FillMode::Forwards, 200ms).progress == 1.0f);
    CHECK(sampleWith(FillMode::Backwards, -10ms).apply);
    CHECK(sampleWith(FillMode::Backwards, -10ms).progress == 0.0f);
    CHECK_FALSE(sampleWith(FillMode::Backwards, 200ms).apply);
    CHECK(sampleWith(FillMode::Both, -10ms).apply);
    CHECK(sampleWith(FillMode::Both, 200ms).apply);
    CHECK(sampleWith(FillMode::Both, 200ms).progress == 1.0f);
}

TEST_CASE("Directions fold the progress of each iteration", "[timeline]") {
    Timeline reverse{.duration = 100ms};
    reverse.direction = PlaybackDirection::Reverse;
    CHECK(reverse.sample(0ms).progress == 1.0f);
    CHECK(reverse.sample(50ms).progress == Catch::Approx(0.5f));
    CHECK(reverse.sample(100ms).progress == 0.0f);
    // 反向播放时“开始之前”的填充值是终点值。
    reverse.fill = FillMode::Backwards;
    CHECK(reverse.sample(-10ms).progress == 1.0f);

    Timeline alternate{.duration = 100ms};
    alternate.direction = PlaybackDirection::Alternate;
    alternate.repeat = Repeat::count(3);
    CHECK(alternate.sample(25ms).progress == Catch::Approx(0.25f));
    CHECK(alternate.sample(25ms).iteration == 0);
    CHECK(alternate.sample(125ms).progress == Catch::Approx(0.75f));
    CHECK(alternate.sample(125ms).iteration == 1);
    CHECK(alternate.sample(225ms).progress == Catch::Approx(0.25f));
    CHECK(alternate.sample(225ms).iteration == 2);

    // 偶数个周期以反向结束，因此活动期结束时停在起点值。
    Timeline pair{.duration = 100ms};
    pair.direction = PlaybackDirection::Alternate;
    pair.repeat = Repeat::count(2);
    CHECK(pair.sample(200ms).progress == 0.0f);
    CHECK(pair.sample(200ms).iteration == 1);

    Timeline alternateReverse{.duration = 100ms};
    alternateReverse.direction = PlaybackDirection::AlternateReverse;
    alternateReverse.repeat = Repeat::count(3);
    CHECK(alternateReverse.sample(25ms).progress == Catch::Approx(0.75f));
    CHECK(alternateReverse.sample(125ms).progress == Catch::Approx(0.25f));
    CHECK(alternateReverse.activeDuration() == 300ms);
}

TEST_CASE("Repeat counts bound the active period", "[timeline]") {
    Timeline once{.duration = 100ms};
    CHECK(once.sample(99ms).iteration == 0);
    CHECK(once.sample(100ms).status == TimelineStatus::After);

    Timeline thrice{.duration = 100ms, .repeat = Repeat::count(3)};
    CHECK(thrice.activeDuration() == 300ms);
    CHECK(thrice.sample(150ms).iteration == 1);
    CHECK(thrice.sample(150ms).progress == Catch::Approx(0.5f));
    CHECK(thrice.sample(250ms).iteration == 2);
    CHECK(thrice.sample(300ms).status == TimelineStatus::After);

    // 零次迭代：从不进入活动期，立刻算完成。
    Timeline never{.duration = 100ms, .repeat = Repeat::count(0)};
    CHECK(never.activeDuration() == 0ms);
    CHECK(never.sample(0ms).status == TimelineStatus::After);
    CHECK(never.sample(0ms).completed);
    CHECK_FALSE(never.sample(0ms).apply);

    CHECK(Repeat::count(-3).times() == 0);
    CHECK(Repeat::once().times() == 1);
    CHECK(Repeat::forever().times() == -1);
    CHECK(Repeat::forever().isForever());
}

TEST_CASE("Infinite timelines never complete", "[timeline]") {
    Timeline loop{.duration = 100ms, .repeat = Repeat::forever()};
    CHECK(loop.isForever());
    CHECK(loop.activeDuration() == Duration::max());
    CHECK(loop.totalDuration() == Duration::max());
    const auto sample = loop.sample(10s);
    CHECK(sample.status == TimelineStatus::Active);
    CHECK_FALSE(sample.completed);
    // 10 秒正好是第 100 个周期的起点。
    CHECK(sample.iteration == 100);
    CHECK(sample.progress == Catch::Approx(0.0f).margin(1e-4));
    // 长时间运行也不会把序号算溢，饱和之后仍然稳定。
    CHECK(loop.sample(Duration::max() / 2).iteration > 0);
}

TEST_CASE("Instantaneous timelines jump straight to the end", "[timeline]") {
    const Timeline instant{.duration = 0ms, .fill = FillMode::Forwards};
    CHECK(instant.activeDuration() == 0ms);
    CHECK(instant.sample(0ms).status == TimelineStatus::After);
    CHECK(instant.sample(0ms).completed);
    CHECK(instant.sample(0ms).apply);
    CHECK(instant.sample(0ms).progress == 1.0f);
    // 没有填充时瞬时时间线不写目标，交由调用方决定是否落终值。
    const Timeline silent{.duration = 0ms};
    CHECK_FALSE(silent.sample(0ms).apply);
    // 重复对瞬时时间线没有意义：仍然只算一次。
    const Timeline looped{.duration = 0ms, .repeat = Repeat::forever()};
    CHECK(looped.activeDuration() == 0ms);
    CHECK(looped.sample(1s).completed);
}

TEST_CASE("Oversized schedules saturate instead of wrapping", "[timeline]") {
    Timeline wide{.duration = Duration::max() / 2, .repeat = Repeat::count(4)};
    CHECK(wide.activeDuration() == Duration::max());
    CHECK(wide.totalDuration() == Duration::max());

    Timeline longDelay{.beginTime = Duration::max() - 10ns, .duration = 100ms};
    CHECK(longDelay.totalDuration() == Duration::max());
}

TEST_CASE("A tween interpolates between its endpoints", "[tween]") {
    const Tween<float> ramp = jewel::anim::tween(0.0f, 10.0f, 200ms);
    CHECK(ramp.sample(-1ms).apply == false);
    CHECK(ramp.sample(-1ms).value == 0.0f);
    CHECK(ramp.sample(0ms).value == 0.0f);
    CHECK(ramp.sample(100ms).value == Catch::Approx(5.0f));
    CHECK(ramp.sample(200ms).value == 10.0f);
    CHECK(ramp.sample(200ms).completed);
    CHECK(ramp.duration() == 200ms);
    CHECK(ramp.valueAt(0.25f) == Catch::Approx(2.5f));
    // 进度越界按端点处理，不会外推出跑道外的值。
    CHECK(ramp.valueAt(-1.0f) == 0.0f);
    CHECK(ramp.valueAt(2.0f) == 10.0f);

    // 缓动作用在进度上：缓停曲线在中点已经走过大半。
    const Tween<float> eased = jewel::anim::tween(0.0f, 1.0f, 100ms, jewel::anim::OutCubic);
    CHECK(eased.sample(50ms).value > 0.8f);
    CHECK(eased.valueAt(0.5f) == eased.sample(50ms).value);
}

TEST_CASE("A tween honours its timeline", "[tween]") {
    Timeline timeline{.beginTime = 50ms, .duration = 100ms};
    timeline.fill = FillMode::Forwards;
    timeline.repeat = Repeat::count(2);
    const Tween<float> tween{timeline, 0.0f, 1.0f};

    CHECK(tween.sample(0ms).apply == false);
    CHECK(tween.sample(0ms).value == 0.0f);
    // 第二个周期的起点：进度回到 0，迭代序号加一。
    CHECK(tween.sample(150ms).value == 0.0f);
    CHECK(tween.sample(150ms).iteration == 1);
    CHECK(tween.sample(200ms).value == Catch::Approx(0.5f));
    CHECK(tween.sample(250ms).completed);
    CHECK(tween.sample(250ms).apply);
    CHECK(tween.sample(250ms).value == 1.0f);
    CHECK(tween.duration() == 100ms);
}

TEST_CASE("Lerp can be specialised for custom types", "[tween]") {
    // 只有 `x` 参与插值的类型：演示特化点，同时验证 `Tween` 不会绕开它。
    struct Rounded {
        float value = 0.0f;
    };
    struct RoundedLerp {
        Rounded operator()(const Rounded& from, const Rounded& to, float progress) const {
            return Rounded{std::round(from.value + (to.value - from.value) * progress)};
        }
    };

    const Tween<Rounded, RoundedLerp> tween{Rounded{0.0f}, Rounded{10.0f}, 100ms};
    CHECK(tween.sample(30ms).value.value == 3.0f);
    CHECK(tween.sample(70ms).value.value == 7.0f);
}

TEST_CASE("Keyframes interpolate along a sorted timeline", "[keyframes]") {
    // 故意打乱顺序：构造时按时间稳定排序。
    const Keyframes<float> frames = jewel::anim::keyframes<float>(
        {{100ms, 1.0f}, {0ms, 0.0f}, {50ms, 4.0f}});
    CHECK(frames.frames().size() == 3);
    CHECK(frames.frames().front().time == 0ms);
    CHECK(frames.frames().back().time == 100ms);
    CHECK(frames.duration() == 100ms);

    CHECK(frames.valueAt(0.0f) == 0.0f);
    CHECK(frames.valueAt(0.25f) == Catch::Approx(2.0f));
    CHECK(frames.valueAt(0.5f) == 4.0f);
    CHECK(frames.valueAt(0.75f) == Catch::Approx(2.5f));
    CHECK(frames.valueAt(1.0f) == 1.0f);
    // 端点之外按端点取值，不外推。
    CHECK(frames.valueAt(-1.0f) == 0.0f);
    CHECK(frames.valueAt(2.0f) == 1.0f);

    CHECK(frames.sample(0ms).value == 0.0f);
    CHECK(frames.sample(25ms).value == Catch::Approx(2.0f));
    CHECK(frames.sample(100ms).completed);
}

TEST_CASE("Keyframes cope with degenerate frame lists", "[keyframes]") {
    const Keyframes<float> empty{};
    CHECK(empty.duration() == 0ms);
    CHECK(empty.valueAt(0.5f) == 0.0f);
    CHECK(empty.frames().empty());

    const Keyframes<float> single = jewel::anim::keyframes<float>({{20ms, 7.0f}});
    CHECK(single.duration() == 20ms);
    CHECK(single.valueAt(0.0f) == 7.0f);
    CHECK(single.valueAt(1.0f) == 7.0f);

    // 同一时刻的两帧：后面的那一帧胜出，段长为零不会除零。
    const Keyframes<float> duplicate = jewel::anim::keyframes<float>(
        {{0ms, 1.0f}, {50ms, 2.0f}, {50ms, 3.0f}, {100ms, 4.0f}});
    CHECK(duplicate.valueAt(0.5f) == 3.0f);
    CHECK(duplicate.valueAt(0.499f) < 2.0f);

    // 负时间按 0 处理。
    const Keyframes<float> negative = jewel::anim::keyframes<float>({{-10ms, 5.0f}, {0ms, 6.0f}});
    CHECK(negative.frames().front().time == 0ms);
    CHECK(negative.duration() == 0ms);
}

TEST_CASE("Keyframe easing acts on the whole progress", "[keyframes]") {
    const Keyframes<float> eased = jewel::anim::keyframes<float>(
        {{0ms, 0.0f}, {100ms, 1.0f}}, jewel::anim::OutCubic);
    CHECK(eased.valueAt(0.5f) > 0.8f);
    // 线性落点仍然准确：进度 1 一定在最后一帧。
    CHECK(eased.valueAt(1.0f) == 1.0f);

    // 显式时间线：时长已给定时不再被最后一帧覆盖，填充与重复照常生效。
    Timeline timeline{.duration = 200ms};
    timeline.fill = FillMode::Forwards;
    const Keyframes<float> held{timeline, {{0ms, 0.0f}, {200ms, 1.0f}}};
    CHECK(held.duration() == 200ms);
    CHECK(held.sample(300ms).value == 1.0f);
    CHECK(held.sample(300ms).apply);

    // 时间线没给时长时取最后一帧的时间。
    const Keyframes<float> derived{Timeline{}, {{0ms, 0.0f}, {80ms, 1.0f}}};
    CHECK(derived.duration() == 80ms);
    CHECK(derived.sample(40ms).value == Catch::Approx(0.5f));
}
