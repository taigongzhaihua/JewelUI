#pragma once

/// @file
/// @brief 时间线 `Timeline`：把“已经过去多久”折算成一次呈现进度。
///
/// 时间线只负责时间：起点延迟、单周期时长、重复次数、播放方向与填充方式。它不知道进度
/// 会被写到哪里，也不持有任何目标，因此同一份时间线可以挂在任意通道上。混合了缓动之后的
/// 呈现进度由调用方再做一次 `Easing` 求值。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <chrono>
#include <cstdint>
#include <limits>

#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 动画时长，单位纳秒。
///
/// 取纳秒是为了让 `std::chrono` 的字面量（`200ms`、`1s`）都能隐式换算进来而不丢精度；
/// 设计包里的 `jewel::style::Duration` 是毫秒，赋给这里会自动加宽。
using Duration = std::chrono::nanoseconds;

/// @brief 活动期之外的取值方式。
enum class FillMode : std::uint8_t {
    None,      ///< 不填充：活动期之外不写目标值。
    Forwards,  ///< 结束后保持最后一个呈现进度。
    Backwards, ///< 开始前就采用第一个呈现进度。
    Both,      ///< 前后都填充。
};

/// @brief 播放方向。
enum class PlaybackDirection : std::uint8_t {
    Forward,          ///< 每周期都从起点走到终点。
    Reverse,          ///< 每周期都从终点走回起点。
    Alternate,        ///< 奇偶周期交替，偶数周期正向。
    AlternateReverse, ///< 奇偶周期交替，偶数周期反向。
};

/// @brief 时间线的活动状态。
enum class TimelineStatus : std::uint8_t {
    Before, ///< 尚未到达起点（含起点延迟还没走完）。
    Active, ///< 正在活动期内。
    After,  ///< 活动期已经走完。
};

/// @brief 重复次数。
///
/// `forever()` 用一个哨兵值表示无限，`times()` 因此返回 `-1`；其余取值都非负。
class Repeat {
public:
    /// @brief 构造“只播放一次”。
    constexpr Repeat() noexcept = default;

    /// @brief 只播放一次。
    /// @return 迭代 1 次的重复设置。
    static constexpr Repeat once() noexcept { return Repeat{1}; }

    /// @brief 播放固定次数。
    /// @param times 完整周期数；负数按 0 处理，0 表示从不进入活动期。
    /// @return 指定次数的重复设置。
    static constexpr Repeat count(int times) noexcept { return Repeat{times < 0 ? 0 : times}; }

    /// @brief 无限重复。
    /// @return 迭代次数为 `-1` 的重复设置。
    static constexpr Repeat forever() noexcept { return Repeat{-1}; }

    /// @brief 完整周期数。
    /// @return 迭代次数；`-1` 表示无限。
    constexpr int times() const noexcept { return times_; }

    /// @brief 是否无限重复。
    /// @return 迭代次数为 `-1` 时为 `true`。
    constexpr bool isForever() const noexcept { return times_ < 0; }

    /// @brief 比较两个重复设置。
    /// @param[in] other 待比较的设置。
    /// @return 迭代次数相同时为 `true`。
    friend constexpr bool operator==(const Repeat&, const Repeat&) = default;

private:
    constexpr explicit Repeat(int times) noexcept : times_(times) {}

    int times_ = 1;
};

/// @brief 一次采样的结果：呈现进度与它在活动期中的位置。
struct TimelineSample {
    float progress = 0.0f;             ///< 呈现进度，0 表示起点值、1 表示终点值。
    int iteration = 0;                 ///< 当前迭代序号，从 0 开始。
    TimelineStatus status = TimelineStatus::Before; ///< 本次采样所在的阶段。
    bool apply = false;                ///< 是否应把 `progress` 写入目标。
    bool completed = false;            ///< 活动期是否已经走完（无限重复永远为假）。
};

/// @brief 时间线：起点延迟、单周期时长、重复、方向与填充。
///
/// 采样是纯函数：同一 `elapsed` 永远得到同一个 `TimelineSample`。
///
/// @par 线程安全
/// 值类型且无内部状态，可在任意线程调用。
struct JEWEL_API Timeline {
    Duration beginTime{0};                                  ///< 起点延迟，负数按 0 处理。
    Duration duration{0};                                   ///< 单周期时长；0 表示瞬时。
    Repeat repeat = Repeat::once();                         ///< 重复设置。
    PlaybackDirection direction = PlaybackDirection::Forward; ///< 播放方向。
    FillMode fill = FillMode::None;                          ///< 活动期之外的取值方式。

    /// @brief 全部周期的总时长，不含起点延迟。
    /// @return 时长；无限重复返回 `Duration::max()`，溢出时饱和而不是回绕。
    constexpr Duration activeDuration() const noexcept;

    /// @brief 起点延迟加上活动期长度。
    /// @return 从播放开始到结束的总时长；溢出时饱和。
    constexpr Duration totalDuration() const noexcept;

    /// @brief 是否无限重复。
    /// @return 重复设置为 `Repeat::forever()` 时为 `true`。
    constexpr bool isForever() const noexcept { return repeat.isForever(); }

    /// @brief 采样。
    ///
    /// `elapsed` 从播放开始算起（含起点延迟）；负数表示还没开始。
    /// @param[in] elapsed 已经过去的时间。
    /// @return 本次采样的进度、阶段与填充结论。
    TimelineSample sample(Duration elapsed) const noexcept;
};

constexpr Duration Timeline::activeDuration() const noexcept {
    const std::int64_t perIteration = duration.count();
    // 零长的周期重复多少次都是零：瞬时时间线不会被“无限重复”变成无限长。
    if (!(perIteration > 0)) {
        return Duration{0};
    }
    const int iterations = repeat.times();
    if (iterations < 0) {
        return Duration::max();
    }
    if (iterations == 0) {
        return Duration{0};
    }
    constexpr std::int64_t limit = (std::numeric_limits<std::int64_t>::max)();
    if (perIteration > limit / iterations) {
        return Duration::max();
    }
    return Duration{perIteration * iterations};
}

constexpr Duration Timeline::totalDuration() const noexcept {
    const Duration active = activeDuration();
    const std::int64_t begin = beginTime.count() > 0 ? beginTime.count() : 0;
    constexpr std::int64_t limit = (std::numeric_limits<std::int64_t>::max)();
    if (active == Duration::max() || begin > limit - active.count()) {
        return Duration::max();
    }
    return Duration{begin + active.count()};
}

} // namespace jewel::anim
