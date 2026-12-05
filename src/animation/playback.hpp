#pragma once

/// @file
/// @brief 内部：一次播放的可变状态与推进逻辑。
///
/// 句柄对外只暴露控制方法，真正的状态机与采样节奏放在这里，调度器与句柄共用。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <functional>
#include <vector>

#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/channel.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/options.hpp>

namespace jewel::anim::detail {

/// @brief 一次播放的全部可变状态。
struct Playback {
    Animation animation;                ///< 不可变时间树。
    AnimationOptions options;           ///< 本次播放的选项。
    std::vector<ChannelId> channels;    ///< 动画涉及的通道。
    Duration duration{0};               ///< 单次迭代时长。
    Duration elapsed{0};                ///< 当前周期内的位置。
    int iteration = 0;                  ///< 当前周期序号。
    PlayState state = PlayState::Idle;  ///< 播放状态。
    float rate = 1.0f;                  ///< 播放速率，负数为反向。
    std::function<void()> onCompleted;              ///< 完成回调。
    std::function<void(StopReason)> onStopped;      ///< 停止回调。
    std::function<void(int)> onIteration;           ///< 周期边界回调。
};

/// @brief 秒与时长互转。
/// @param[in] value 时长。
/// @return 秒。
double secondsOf(Duration value) noexcept;

/// @brief 秒转时长，饱和到时长范围。
/// @param[in] seconds 秒。
/// @return 时长。
Duration durationOf(double seconds) noexcept;

/// @brief 按当前位置采样一次。
/// @param[in,out] playback 播放状态。
void apply(Playback& playback);

/// @brief 从起点开始播放。
/// @param[in,out] playback 播放状态。
void start(Playback& playback);

/// @brief 推进播放。
/// @param[in,out] playback 播放状态。
/// @param[in] delta 推进的时间，可为负。
void advance(Playback& playback, Duration delta);

/// @brief 跳转到指定位置。
/// @param[in,out] playback 播放状态。
/// @param[in] position 从动画起点算起的位置。
void seekTo(Playback& playback, Duration position);

/// @brief 跳到终点并完成。
/// @param[in,out] playback 播放状态。
void finishNow(Playback& playback);

/// @brief 从外部终止（被替换、目标卸载）。
/// @param[in,out] playback 播放状态。
/// @param[in] reason 停止原因。
void suspend(Playback& playback, StopReason reason);

/// @brief 回到起点：按填充方式决定写回动画起点值还是原值。
/// @param[in,out] playback 播放状态。
void stopAndRestore(Playback& playback);

/// @brief 总时长。
/// @param[in] playback 播放状态。
/// @return 有限重复时为总长，无限重复时为 `Duration::max()`。
Duration totalDuration(const Playback& playback) noexcept;

} // namespace jewel::anim::detail
