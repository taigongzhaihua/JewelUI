#pragma once

/// @file
/// @brief `Keyframes`：多关键帧的时间函数。
///
/// 关键帧列表按时间排序后装入，采样时按缓动把进度折算到时间轴上，再在相邻两帧之间用
/// `Lerp<T>` 插值。第一帧之前与最后一帧之后按端点取值，不做外推。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <jewel/animation/easing.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/animation/tween.hpp>

namespace jewel::anim {

/// @brief 一个关键帧：相对动画起点的时间与该时刻的取值。
/// @tparam T 取值的类型。
template <class T>
struct Keyframe {
    Duration time{}; ///< 相对动画起点的时间偏移，负值按 0 处理。
    T value{};       ///< 该时刻的取值。
};

/// @brief 多关键帧的时间函数。
///
/// 时间轴上第 0 个关键帧对应进度 0、最后一个关键帧对应进度 1；缓动作用在整段进度上，
/// 与 CSS 动画的单一 `timing-function` 同义。
///
/// @par 线程安全
/// 构造完成之后不可变，可跨线程采样。
/// @tparam T 被插值的值类型。
/// @tparam Interpolator 插值规则；默认按值的类别选择（枚举/布尔阶跃，其余走 `Lerp<T>`）。
template <class T, class Interpolator = DefaultInterpolator<T>>
class Keyframes {
public:
    /// @brief 采样值的类型。
    using value_type = T;

    /// @brief 构造空动画：没有任何关键帧，采样恒为空值。
    Keyframes() = default;

    /// @brief 用关键帧列表构造，时长取最后一帧的时间。
    /// @param frames 关键帧列表，构造时按时间稳定排序。
    /// @param easing 缓动曲线；默认线性。
    explicit Keyframes(std::vector<Keyframe<T>> frames, Easing easing = Easing{})
        : easing_(easing), frames_(std::move(frames)) {
        normalize();
        timeline_.duration = durationOfFrames();
    }

    /// @brief 用完整时间线构造。
    ///
    /// 时间线的时长仍为 0 时取最后一帧的时间，因此只有需要重复、延迟或填充时才必须显式
    /// 给出时间线。
    /// @param timeline 时间线。
    /// @param frames 关键帧列表，构造时按时间稳定排序。
    /// @param easing 缓动曲线；默认线性。
    Keyframes(Timeline timeline, std::vector<Keyframe<T>> frames, Easing easing = Easing{})
        : timeline_(timeline), easing_(easing), frames_(std::move(frames)) {
        normalize();
        if (!(timeline_.duration.count() > 0)) {
            timeline_.duration = durationOfFrames();
        }
    }

    /// @brief 时间线。
    /// @return 构造时给出的时间线。
    const Timeline& timeline() const noexcept { return timeline_; }

    /// @brief 缓动曲线。
    /// @return 构造时给出的曲线。
    const Easing& easing() const noexcept { return easing_; }

    /// @brief 关键帧列表。
    /// @return 按时间升序排列的关键帧。
    const std::vector<Keyframe<T>>& frames() const noexcept { return frames_; }

    /// @brief 时长。
    /// @return 时间线的单周期时长。
    Duration duration() const noexcept { return timeline_.duration; }

    /// @brief 按进度取值，忽略时间。
    ///
    /// 进度先过缓动曲线、再折算成时间轴上的位置，落在最后两帧之间时插值；越界按端点取值。
    /// @param[in] progress 线性进度，取值 0..1。
    /// @return 插值结果；没有关键帧时为空值。
    T valueAt(float progress) const {
        if (frames_.empty()) {
            return T{};
        }
        if (frames_.size() == 1) {
            return frames_.front().value;
        }
        const Duration span = durationOfFrames();
        const float eased = easing_.isLinear() ? progress : easing_(progress);
        const auto scaled = static_cast<std::int64_t>(
            std::llround(static_cast<double>(span.count()) * static_cast<double>(eased)));
        const Duration target{scaled};
        if (target <= frames_.front().time) {
            return frames_.front().value;
        }
        if (target >= frames_.back().time) {
            return frames_.back().value;
        }
        // 定位到最后一帧不晚于 `target` 的位置，再与下一帧插值。
        const auto next = std::upper_bound(
            frames_.begin(), frames_.end(), target,
            [](Duration time, const Keyframe<T>& frame) { return time < frame.time; });
        if (next == frames_.begin() || next == frames_.end()) {
            return (next == frames_.begin() ? frames_.front() : frames_.back()).value;
        }
        const Keyframe<T>& after = *next;
        const Keyframe<T>& before = *(next - 1);
        const Duration segment = after.time - before.time;
        if (!(segment.count() > 0)) {
            return after.value;
        }
        const float local = static_cast<float>(static_cast<double>((target - before.time).count()) /
                                               static_cast<double>(segment.count()));
        return Interpolator{}(before.value, after.value, local);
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
    // 按时间稳定排序并去掉负时间；同一时刻的多帧保留声明顺序，采样时取靠后的那一帧。
    void normalize() {
        for (Keyframe<T>& frame : frames_) {
            if (frame.time.count() < 0) {
                frame.time = Duration{0};
            }
        }
        std::stable_sort(frames_.begin(), frames_.end(),
                         [](const Keyframe<T>& left, const Keyframe<T>& right) {
                             return left.time < right.time;
                         });
    }

    Duration durationOfFrames() const noexcept {
        return frames_.empty() ? Duration{0} : frames_.back().time;
    }

    Timeline timeline_{};
    Easing easing_{};
    std::vector<Keyframe<T>> frames_;
};

/// @brief 构造多关键帧的时间函数，时长取最后一帧的时间。
/// @tparam T 被插值的值类型。
/// @param[in] frames 关键帧列表，构造时按时间稳定排序。
/// @param[in] easing 缓动曲线；默认线性。
/// @return 时间函数。
template <class T>
Keyframes<T> keyframes(std::vector<Keyframe<T>> frames, Easing easing = Easing{}) {
    return Keyframes<T>{std::move(frames), easing};
}

} // namespace jewel::anim
