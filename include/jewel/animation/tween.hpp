#pragma once

/// @file
/// @brief `Tween`：两端插值的时间函数，以及它的插值规则 `Lerp`。
///
/// `Tween` 只描述“给定时间返回什么值”，不持有目标、不知道 UI 的存在。把它接到属性上
/// 由 `Animation`（见 `group.hpp`）与动画句柄负责。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cmath>
#include <utility>

#include <jewel/animation/easing.hpp>
#include <jewel/animation/timeline.hpp>

namespace jewel::anim {

/// @brief 值插值规则：把两端取值按进度连起来。
///
/// 默认实现要求 `T` 支持 `from + (to - from) * progress`。需要特殊插值的类型特化这个
/// 模板即可（颜色走线性空间、变换走矩阵插值等），不必改动 `Tween`。
/// @tparam T 被插值的值类型。
template <class T>
struct Lerp {
    /// @brief 在两端之间插值。
    /// @param[in] from 进度 0 处的取值。
    /// @param[in] to 进度 1 处的取值。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推（回弹曲线会用到）。
    /// @return 插值结果。
    constexpr T operator()(const T& from, const T& to, float progress) const {
        return static_cast<T>(from + (to - from) * progress);
    }
};

/// @brief `float` 的插值规则。
///
/// 用 `std::lerp` 而不是手写表达式，端点上不会因为浮点误差偏离两端取值。
template <>
struct Lerp<float> {
    /// @brief 在两端之间插值。
    /// @param[in] from 进度 0 处的取值。
    /// @param[in] to 进度 1 处的取值。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值结果。
    constexpr float operator()(float from, float to, float progress) const {
        return std::lerp(from, to, progress);
    }
};

/// @brief 一次采样得到的值，以及它在时间线上的状态。
/// @tparam T 采样值的类型。
template <class T>
struct ValueSample {
    T value{};               ///< 采样值；`apply` 为假时表示目标应保持原值。
    bool apply = false;      ///< 是否应把 `value` 写入目标。
    bool completed = false;  ///< 时间线是否已经走完全部迭代。
    int iteration = 0;       ///< 当前迭代序号，从 0 开始。
};

/// @brief 两端插值的时间函数。
///
/// 值只取决于时间线给出的进度：起点值在进度 0、终点值在进度 1，中途按插值规则与缓动
/// 曲线过渡。回弹类曲线会让缓动结果短暂越出 0..1，此时按外推取值。
///
/// @par 线程安全
/// 值类型且不可变，可在任意线程采样。
/// @tparam T 被插值的值类型。
/// @tparam Interpolator 插值规则；默认要求 `T` 支持 `from + (to - from) * progress`，
/// 需要特殊插值时传自定义函子，不必特化 `Lerp`。
template <class T, class Interpolator = Lerp<T>>
class Tween {
public:
    /// @brief 采样值的类型。
    using value_type = T;

    /// @brief 构造零时长、两端同时为空值的动画。
    constexpr Tween() noexcept = default;

    /// @brief 用单周期时长构造，重复一次、不填充。
    /// @param from 起点值。
    /// @param to 终点值。
    /// @param duration 单周期时长。
    /// @param easing 缓动曲线；默认线性。
    constexpr Tween(T from, T to, Duration duration, Easing easing = Easing{}) noexcept
        : timeline_(Timeline{.duration = duration}), easing_(easing), from_(std::move(from)),
          to_(std::move(to)) {}

    /// @brief 用完整时间线构造。
    /// @param timeline 时间线。
    /// @param from 起点值。
    /// @param to 终点值。
    /// @param easing 缓动曲线；默认线性。
    constexpr Tween(Timeline timeline, T from, T to, Easing easing = Easing{}) noexcept
        : timeline_(timeline), easing_(easing), from_(std::move(from)), to_(std::move(to)) {}

    /// @brief 时间线。
    /// @return 构造时给出的时间线。
    constexpr const Timeline& timeline() const noexcept { return timeline_; }

    /// @brief 缓动曲线。
    /// @return 构造时给出的曲线。
    constexpr const Easing& easing() const noexcept { return easing_; }

    /// @brief 起点值。
    /// @return 进度 0 处的取值。
    constexpr const T& from() const noexcept { return from_; }

    /// @brief 终点值。
    /// @return 进度 1 处的取值。
    constexpr const T& to() const noexcept { return to_; }

    /// @brief 单周期时长。
    /// @return 时间线的单周期时长。
    constexpr Duration duration() const noexcept { return timeline_.duration; }

    /// @brief 按进度取值，忽略时间。
    ///
    /// 进度先截断到 0..1、再过缓动曲线、最后插值；回弹类曲线在中间越出 1 时按外推取值。
    /// @param[in] progress 线性进度，取值 0..1，越界按 0/1 截断。
    /// @return 插值结果。
    T valueAt(float progress) const {
        const float clamped = progress < 0.0f ? 0.0f : (progress > 1.0f ? 1.0f : progress);
        const float eased = easing_.isLinear() ? clamped : easing_(clamped);
        return Interpolator{}(from_, to_, eased);
    }

    /// @brief 采样。
    /// @param[in] elapsed 从播放开始算起的时间，含起点延迟。
    /// @return 采样值与时间线状态。
    ValueSample<T> sample(Duration elapsed) const {
        const TimelineSample time = timeline_.sample(elapsed);
        ValueSample<T> result;
        result.value = valueAt(time.progress);
        result.apply = time.apply;
        result.completed = time.completed;
        result.iteration = time.iteration;
        return result;
    }

private:
    Timeline timeline_{};
    Easing easing_{};
    T from_{};
    T to_{};
};

/// @brief 构造两端插值的时间函数。
/// @tparam T 被插值的值类型。
/// @param[in] from 起点值。
/// @param[in] to 终点值。
/// @param[in] duration 单周期时长；重复一次、不填充。
/// @param[in] easing 缓动曲线；默认线性。
/// @return 时间函数。
template <class T>
Tween<T> tween(T from, T to, Duration duration, Easing easing = Easing{}) {
    return Tween<T>{std::move(from), std::move(to), duration, easing};
}

} // namespace jewel::anim
