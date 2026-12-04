#include <jewel/animation/timeline.hpp>

#include <cstdint>

namespace jewel::anim {

namespace {

// 迭代序号超过 `int` 范围时饱和：长时间运行的无限循环只需要一个稳定的序号，
// 而不需要精确到个位。
constexpr std::int64_t kMaxIteration = 2147483647;

// 把周期内的线性进度按方向折返，得到呈现进度。
float presentation(float progress, int iteration, PlaybackDirection direction) noexcept {
    switch (direction) {
    case PlaybackDirection::Forward:
        return progress;
    case PlaybackDirection::Reverse:
        return 1.0f - progress;
    case PlaybackDirection::Alternate:
        return iteration % 2 == 0 ? progress : 1.0f - progress;
    case PlaybackDirection::AlternateReverse:
        return iteration % 2 == 0 ? 1.0f - progress : progress;
    }
    return progress;
}

bool holdsBefore(FillMode fill) noexcept {
    return fill == FillMode::Backwards || fill == FillMode::Both;
}

bool holdsAfter(FillMode fill) noexcept {
    return fill == FillMode::Forwards || fill == FillMode::Both;
}

} // namespace

TimelineSample Timeline::sample(Duration elapsed) const noexcept {
    // 阶段判定全部用整数纳秒：`0.3 - 0.1` 在双精度里略小于 `0.2`，会让“刚好结束”的
    // 采样落回活动期，进而少一次完成回调。
    const std::int64_t begin = beginTime.count() > 0 ? beginTime.count() : 0;
    const std::int64_t now = elapsed.count();
    const std::int64_t period = duration.count();
    const int iterations = repeat.times();

    TimelineSample result;
    if (now < begin) {
        result.status = TimelineStatus::Before;
        result.progress = presentation(0.0f, 0, direction);
        result.apply = holdsBefore(fill);
        return result;
    }
    // 瞬时时间线（或从不迭代）：到达起点即算完成，进度取该周期的终点。
    if (!(period > 0) || iterations == 0) {
        result.status = TimelineStatus::After;
        result.completed = true;
        result.progress = presentation(1.0f, 0, direction);
        result.apply = holdsAfter(fill);
        return result;
    }

    const std::int64_t local = now - begin;
    const std::int64_t index = local / period;
    // 用“当前是第几个周期”而不是“活动总长”判断结束：`period * iterations` 可能溢出。
    if (iterations < 0 || index < iterations) {
        const std::int64_t within = local % period;
        result.status = TimelineStatus::Active;
        result.iteration =
            index > static_cast<std::int64_t>(kMaxIteration) ? kMaxIteration
                                                            : static_cast<int>(index);
        result.progress = presentation(
            static_cast<float>(static_cast<double>(within) / static_cast<double>(period)),
            result.iteration, direction);
        result.apply = true;
        return result;
    }

    const int lastIteration = iterations - 1;
    result.status = TimelineStatus::After;
    result.completed = true;
    result.iteration = lastIteration;
    result.progress = presentation(1.0f, lastIteration, direction);
    result.apply = holdsAfter(fill);
    return result;
}

} // namespace jewel::anim
