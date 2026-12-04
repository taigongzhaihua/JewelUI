// 动画组合（设计 05 §11，S6.1）：并行、串行、错峰、循环与嵌套。
//
// 采样结果记进预先分配好的容器：既能核对时间怎么分给子动画，也能证明采样期间不分配。

#include <catch_amalgamated.hpp>

#include <jewel/animation/group.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/animation/tween.hpp>

#include <chrono>
#include <cstddef>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

using jewel::anim::Animation;
using jewel::anim::Duration;
using jewel::anim::Easing;
using jewel::anim::FillMode;
using jewel::anim::Timeline;
using jewel::anim::Tween;

namespace {

// 采样记录器：每条记录是“哪个通道在第几次被写入了什么进度”。
class Recorder {
public:
    Recorder() { entries_.reserve(256); }

    std::vector<std::pair<int, float>>& entries() noexcept { return entries_; }
    const std::vector<std::pair<int, float>>& entries() const noexcept { return entries_; }
    void clear() noexcept { entries_.clear(); }
    std::size_t capacity() const noexcept { return entries_.capacity(); }

    void record(int channel, float progress) { entries_.emplace_back(channel, progress); }

private:
    std::vector<std::pair<int, float>> entries_;
};

// 一个只把进度交给记录器的通道。
Animation channel(int id, Timeline timeline, Recorder& recorder) {
    return jewel::anim::animate(timeline, Easing{},
                                [&recorder, id](float progress) { recorder.record(id, progress); });
}

Timeline once(Duration duration) {
    Timeline timeline;
    timeline.duration = duration;
    return timeline;
}

} // namespace

TEST_CASE("A parallel group starts every child at zero", "[group]") {
    Recorder recorder;
    const Animation group = jewel::anim::parallel(channel(1, once(100ms), recorder),
                                                  channel(2, once(200ms), recorder));

    CHECK(group.leafCount() == 2);
    CHECK_FALSE(group.isEmpty());
    CHECK(group.duration() == 200ms);
    CHECK_FALSE(group.finished(199ms));
    CHECK(group.finished(200ms));

    group.sample(50ms);
    REQUIRE(recorder.entries().size() == 2);
    CHECK(recorder.entries()[0].first == 1);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));
    CHECK(recorder.entries()[1].first == 2);
    CHECK(recorder.entries()[1].second == Catch::Approx(0.25f));

    // 走完之后不再写目标（默认不填充）。
    recorder.clear();
    group.sample(300ms);
    CHECK(recorder.entries().empty());
}

TEST_CASE("A sequence group chains children end to end", "[group]") {
    Recorder recorder;
    const Animation group = jewel::anim::sequence(channel(1, once(100ms), recorder),
                                                  channel(2, once(100ms), recorder));

    CHECK(group.duration() == 200ms);

    group.sample(50ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].first == 1);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));

    // 交接点：前一个刚好结束（默认不填充，因此不写），后一个刚好从 0 开始。
    recorder.clear();
    group.sample(100ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].first == 2);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.0f));

    recorder.clear();
    group.sample(150ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].first == 2);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));
}

TEST_CASE("A stagger group offsets each child by a fixed interval", "[group]") {
    Recorder recorder;
    const Animation group = jewel::anim::stagger(
        50ms, channel(1, once(100ms), recorder), channel(2, once(100ms), recorder),
        channel(3, once(100ms), recorder));

    // (n - 1) * interval + 最长子动画。
    CHECK(group.duration() == 200ms);

    recorder.clear();
    group.sample(60ms);
    REQUIRE(recorder.entries().size() == 2);
    CHECK(recorder.entries()[0].first == 1);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.6f));
    CHECK(recorder.entries()[1].first == 2);
    CHECK(recorder.entries()[1].second == Catch::Approx(0.1f));

    recorder.clear();
    group.sample(110ms);
    REQUIRE(recorder.entries().size() == 2);
    CHECK(recorder.entries()[0].first == 2);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.6f));
    CHECK(recorder.entries()[1].first == 3);
    CHECK(recorder.entries()[1].second == Catch::Approx(0.1f));
}

TEST_CASE("Groups nest without flattening their timelines", "[group]") {
    Recorder recorder;
    const Animation first = jewel::anim::sequence(channel(1, once(100ms), recorder),
                                                  channel(2, once(100ms), recorder));
    const Animation second = channel(3, once(150ms), recorder);
    const Animation group = jewel::anim::parallel(first, second);

    CHECK(group.leafCount() == 3);
    CHECK(group.duration() == 200ms);

    // 串行组内部的偏移在并行组里保持不变。
    recorder.clear();
    group.sample(120ms);
    REQUIRE(recorder.entries().size() == 2);
    CHECK(recorder.entries()[0].first == 2);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.2f));
    CHECK(recorder.entries()[1].first == 3);
    CHECK(recorder.entries()[1].second == Catch::Approx(0.8f));

    // 嵌套之后仍然可以再包一层。
    const Animation deeper = jewel::anim::sequence(group, channel(4, once(50ms), recorder));
    CHECK(deeper.leafCount() == 4);
    CHECK(deeper.duration() == 250ms);
    recorder.clear();
    deeper.sample(225ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].first == 4);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));
}

TEST_CASE("A looped animation folds time back into one period", "[group]") {
    Recorder recorder;
    const Animation loop = channel(1, once(100ms), recorder).forever();

    CHECK(loop.leafCount() == 1);
    CHECK(loop.duration() == Duration::max());
    CHECK_FALSE(loop.finished(1h));

    for (const Duration time : {50ms, 150ms, 250ms, 1050ms}) {
        recorder.clear();
        loop.sample(time);
        REQUIRE(recorder.entries().size() == 1);
        CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));
    }

    // 负数时间折回上一周期的末尾附近，而不是被判成“尚未开始”。
    recorder.clear();
    loop.sample(-50ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));
}

TEST_CASE("Looping a group repeats the whole composition", "[group]") {
    Recorder recorder;
    const Animation group = jewel::anim::sequence(channel(1, once(100ms), recorder),
                                                  channel(2, once(100ms), recorder));
    const Animation loop = jewel::anim::forever(group);

    CHECK(loop.duration() == Duration::max());
    recorder.clear();
    loop.sample(250ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].first == 1);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));

    recorder.clear();
    loop.sample(350ms);
    REQUIRE(recorder.entries().size() == 1);
    CHECK(recorder.entries()[0].first == 2);
    CHECK(recorder.entries()[0].second == Catch::Approx(0.5f));
}

TEST_CASE("An empty animation is inert", "[group]") {
    const Animation empty;
    CHECK(empty.isEmpty());
    CHECK(empty.leafCount() == 0);
    CHECK(empty.duration() == 0ms);
    CHECK(empty.finished(0ms));
    empty.sample(1s);

    CHECK(jewel::anim::parallel().isEmpty());
    CHECK(jewel::anim::sequence().isEmpty());
    CHECK(jewel::anim::stagger(10ms).isEmpty());
    CHECK(empty.forever().isEmpty());
    CHECK(jewel::anim::parallel(empty, empty).leafCount() == 0);
}

TEST_CASE("Fill modes inside a group hold the sampled value", "[group]") {
    Recorder recorder;
    Timeline held = once(100ms);
    held.fill = FillMode::Forwards;
    const Animation group = jewel::anim::sequence(channel(1, held, recorder),
                                                  channel(2, once(100ms), recorder));

    recorder.clear();
    group.sample(150ms);
    REQUIRE(recorder.entries().size() == 2);
    // 前一个通道已经结束但要求保持终值，后一个正在走。
    CHECK(recorder.entries()[0].first == 1);
    CHECK(recorder.entries()[0].second == 1.0f);
    CHECK(recorder.entries()[1].first == 2);
    CHECK(recorder.entries()[1].second == Catch::Approx(0.5f));
}

TEST_CASE("A value sampler can be driven through a group", "[group]") {
    std::vector<float> written;
    written.reserve(8);
    const Tween<float> ramp = jewel::anim::tween(0.0f, 10.0f, 100ms);
    const Animation group = jewel::anim::parallel(
        jewel::anim::animate(ramp, [&written](const float& value) { written.push_back(value); }),
        jewel::anim::animate(jewel::anim::tween(1.0f, 3.0f, 100ms, jewel::anim::OutCubic),
                             [&written](const float& value) { written.push_back(value); }));

    CHECK(group.leafCount() == 2);
    group.sample(50ms);
    REQUIRE(written.size() == 2);
    CHECK(written[0] == Catch::Approx(5.0f));
    CHECK(written[1] > 2.4f);
}

TEST_CASE("A raw leaf applies its easing to the progress", "[group]") {
    std::vector<float> written;
    written.reserve(4);
    const Animation leaf = jewel::anim::animate(
        once(100ms), jewel::anim::OutCubic, [&written](float progress) {
            written.push_back(progress);
        });

    leaf.sample(50ms);
    REQUIRE(written.size() == 1);
    CHECK(written[0] > 0.8f);

    // 回调为空的叶子仍然存在，只是不写任何目标。
    const Animation silent = jewel::anim::animate(once(100ms), Easing{}, nullptr);
    CHECK(silent.leafCount() == 1);
    silent.sample(50ms);
}

TEST_CASE("Sampling is deterministic and allocation free", "[group]") {
    Recorder recorder;
    const Animation group = jewel::anim::parallel(channel(1, once(100ms), recorder),
                                                  channel(2, once(200ms), recorder));
    const std::size_t capacity = recorder.capacity();

    std::vector<std::pair<int, float>> reference;
    for (int step = 0; step <= 40; ++step) {
        group.sample(std::chrono::milliseconds{step * 5});
    }
    reference = recorder.entries();
    CHECK_FALSE(reference.empty());
    CHECK(recorder.capacity() == capacity);

    recorder.clear();
    for (int step = 0; step <= 40; ++step) {
        group.sample(std::chrono::milliseconds{step * 5});
    }
    CHECK(recorder.entries() == reference);
    CHECK(recorder.capacity() == capacity);
}
