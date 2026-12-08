#pragma once

/// @file
/// @brief 动画播放选项 `AnimationOptions`。
///
/// 选项描述"这段动画怎么播"，与动画本身（时间树）分开保存：同一份动画可以用不同的
/// 填充、重复与速率播放多次。选项里没有插值方式——插值是值的属性，由值的类别决定
/// （见 `tween.hpp` 的 `Lerp`/`Step`/`DefaultInterpolator`），不在播放时选择。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/timeline.hpp>
#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 一次播放的选项。
///
/// 默认值对应"立刻播放、只播一次、正向、不填充"，与前几阶段的动画语义一致。
///
/// @par 线程安全
/// 值类型，可跨线程复制。
struct AnimationOptions {
    bool autoStart = true;    ///< 为假时句柄停在 `Idle`，等调用方 `play()`。
    FillMode fill = FillMode::None; ///< 活动期之外的取值方式。
    Repeat repeat = Repeat::once(); ///< 重复设置。
    PlaybackDirection direction = PlaybackDirection::Forward; ///< 播放方向。
    float playbackRate = 1.0f; ///< 播放速率；负数表示反向播放，0 表示冻结。
    bool pauseWhenHidden = true; ///< 目标不可见时自动暂停（可见性来源随 M5 的帧驱动接入）。
};

} // namespace jewel::anim
