// 锚定变量（设计 05 §11.6）：动画直接写控件存储、写完通知刷新、宿主先走不留悬垂。
//
// 用例覆盖三件事：值确实被动画写进存储并触发刷新；同一锚点上的新动画替换旧动画；
// 存储销毁后仍在播的动画变成空操作。

#include <catch_amalgamated.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/scheduler.hpp>

#include <chrono>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

using jewel::anim::AnimatedValue;
using jewel::anim::AnimationHandle;
using jewel::anim::AnimationScheduler;
using jewel::anim::Keyframe;

TEST_CASE("An animated value is written by a tween and reports changes", "[animatedvalue]") {
    AnimatedValue<float> value{0.0f};
    int changes = 0;
    value.onChanged([&changes] { ++changes; });

    CHECK(value.get() == 0.0f);
    CHECK(changes == 0);

    const jewel::anim::Animation animation = jewel::anim::tween(value, 1.0f, 100ms);
    animation.sample(50ms);
    CHECK(value.get() == Catch::Approx(0.5f));
    CHECK(changes == 1);

    // 到点的普通采样不落值（填充为 `None`），落值由结束时的那次 `sampleFinal` 完成。
    animation.sample(100ms);
    CHECK(value.get() == Catch::Approx(0.5f));
    CHECK(changes == 1);
    animation.sampleFinal(100ms);
    CHECK(value.get() == Catch::Approx(1.0f));
    CHECK(changes == 2);

    // 回退写回动画开始前的取值。
    animation.restore();
    CHECK(value.get() == 0.0f);
    CHECK(changes == 3);

    // 写入相同的值不通知：绘制只在真的变化时失效。
    value.set(0.0f);
    CHECK(changes == 3);
}

TEST_CASE("A scheduler replaces the tween on the same anchor", "[animatedvalue]") {
    AnimatedValue<float> value{0.0f};
    int changes = 0;
    value.onChanged([&changes] { ++changes; });

    AnimationScheduler scheduler;
    AnimationHandle first = scheduler.start(jewel::anim::tween(value, 1.0f, 100ms));
    scheduler.advance(40ms);
    CHECK(value.get() == Catch::Approx(0.4f));

    // 同一个锚定变量上的新动画接管：旧句柄收到替换，取值从当前位置继续。
    AnimationHandle second = scheduler.start(jewel::anim::tween(value, 0.0f, 100ms));
    CHECK(first.state() == jewel::anim::PlayState::Stopped);
    scheduler.advance(50ms);
    CHECK(value.get() == Catch::Approx(0.2f));
    CHECK(second.isRunning());
    CHECK(changes >= 2);
}

TEST_CASE("A destroyed anchor makes running animations inert", "[animatedvalue]") {
    int changes = 0;
    AnimationScheduler scheduler;
    AnimationHandle handle;
    jewel::anim::Animation animation;
    {
        AnimatedValue<float> value{0.0f};
        value.onChanged([&changes] { ++changes; });
        animation = jewel::anim::tween(value, 1.0f, 100ms);
        handle = scheduler.start(animation);
        scheduler.advance(20ms);
        CHECK(changes == 1);
    }
    // 存储已经没了：继续推进既不会崩溃，也不会再通知谁。
    const int before = changes;
    scheduler.advance(40ms);
    CHECK(changes == before);
    // 直接采样同一段动画同样安全。
    animation.sample(100ms);
    CHECK(changes == before);
}

TEST_CASE("Keyframes animate an anchor segment by segment", "[animatedvalue]") {
    AnimatedValue<float> value{0.0f};
    const jewel::anim::Animation animation = jewel::anim::keyframes(
        value, std::vector<Keyframe<float>>{{0ms, 0.0f}, {50ms, 1.0f}, {100ms, 0.25f}});
    animation.sample(25ms);
    CHECK(value.get() == Catch::Approx(0.5f));
    animation.sample(75ms);
    CHECK(value.get() == Catch::Approx(0.625f));
    animation.sampleFinal(100ms);
    CHECK(value.get() == Catch::Approx(0.25f));
}
