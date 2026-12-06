#pragma once

/// @file
/// @brief 合成器动画通道上的标量过渡：`CompositorFade` 与 `CompositedOpacity`。
///
/// 合成属性（不透明度）的过渡可以脱离 UI 线程：绘制时把「从多少到多少、从哪一刻
/// 开始、多长、什么曲线」记录进显示列表，渲染线程按两线程共用的 `FrameClock`
/// 采样。UI 线程因此只在过渡起止时各记录一次，中间整段不需要参与。
///
/// 这是合成参数（与 `transform`、`clip` 同类），不含任何控件语义。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>

#include <jewel/animation/easing.hpp>
#include <jewel/core/frame_clock.hpp>

namespace jewel {

/// @brief 合成器动画通道上的一次标量过渡。
///
/// `start` 是记录时的绝对时刻，两侧用同一个单调时钟求进度，因此 UI 线程与渲染
/// 线程算出的中间值一致；采样是纯函数，不持有任何状态。
///
/// @par 线程安全
/// 值类型，可在任意线程采样。
struct CompositorFade {
    float from = 1.0f;              ///< 起点值。
    float to = 1.0f;                ///< 终点值。
    FrameTimePoint start{};         ///< 过渡开始的绝对时刻。
    double duration = 0.0;          ///< 时长，秒；非正表示没有过渡。
    anim::Easing easing{};          ///< 进度曲线；默认线性。

    /// @brief 是否有过渡在跑。
    /// @return 时长为正时为 `true`。
    bool isActive() const noexcept { return duration > 0.0; }

    /// @brief 采样某一时刻的取值。
    ///
    /// 进度按 `now - start` 计算并截断到 0..1；过渡结束后恒为 `to`。
    /// @param[in] now 采样时刻。
    /// @return 过渡中的中间值。
    float sample(FrameTimePoint now) const noexcept {
        if (!isActive()) {
            return to;
        }
        const double elapsed = std::chrono::duration<double>(now - start).count();
        const double progress = std::clamp(elapsed / duration, 0.0, 1.0);
        if (progress >= 1.0) {
            return to;
        }
        return from + (to - from) * easing(static_cast<float>(progress));
    }

    /// @brief 过渡是否已经结束。
    /// @param[in] now 判断时刻。
    /// @return 已经到达 `to` 时为 `true`。
    bool finished(FrameTimePoint now) const noexcept {
        if (!isActive()) {
            return true;
        }
        return std::chrono::duration<double>(now - start).count() >= duration;
    }

    /// @brief 从当前值开始一段新过渡。
    /// @param[in] now 过渡开始的时刻。
    /// @param[in] current 起点值。
    /// @param[in] target 目标值。
    /// @param[in] durationSeconds 时长，秒。
    /// @param[in] curve 进度曲线。
    /// @return 新的过渡描述。
    static CompositorFade tween(FrameTimePoint now,
                                float current,
                                float target,
                                double durationSeconds,
                                anim::Easing curve) noexcept {
        CompositorFade fade;
        fade.from = current;
        fade.to = target;
        fade.start = now;
        fade.duration = durationSeconds;
        fade.easing = curve;
        return fade;
    }
};

/// @brief 一个条目在记录时的合成不透明度。
///
/// 过渡不活跃时 `value` 就是最终值；活跃时渲染线程每帧用 `fade.sample()` 覆盖它，
/// 因此显示列表在整段过渡里保持有效，不需要重录。
struct CompositedOpacity {
    float value = 1.0f; ///< 记录时的取值，取值 0..1。
    CompositorFade fade{}; ///< 非活跃时忽略。

    /// @brief 用固定取值构造。
    /// @param[in] opacity 不透明度，取值 0..1。
    /// @return 合成不透明度，没有过渡。
    static CompositedOpacity fixed(float opacity) noexcept { return CompositedOpacity{opacity, {}}; }

    /// @brief 是否带有进行中的过渡。
    /// @return 有过渡时为 `true`。
    bool hasFade() const noexcept { return fade.isActive(); }
};

} // namespace jewel
