#pragma once

/// @file
/// @brief 播放句柄 `AnimationHandle`：启动、暂停、停止、反向、跳转与回调（设计 05 §11.4）。
///
/// 句柄持有播放状态，动画本身（时间树）不可变，因此同一份动画可以用不同选项播放多次。
/// 句柄由 `AnimationScheduler` 推进：句柄存活期间调度器每帧采样一次。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <functional>
#include <memory>
#include <vector>

#include <jewel/animation/channel.hpp>
#include <jewel/animation/options.hpp>
#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 前向声明调度器：句柄的播放状态由它创建与推进。
class AnimationScheduler;

namespace detail {

/// @brief 内部：一次播放的全部可变状态。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。
struct Playback;

} // namespace detail

/// @brief 播放状态。
enum class PlayState : std::uint8_t {
    Idle,      ///< 尚未开始（`autoStart = false`，或刚创建）。
    Running,   ///< 正在播放。
    Paused,    ///< 已暂停：保留位置，不再推进。
    Completed, ///< 已自然播完或被 `finish()` 跳到终点。
    Stopped,   ///< 已被 `stop()`/`cancel()` 或替换终止。
};

/// @brief 停止原因。
enum class StopReason : std::uint8_t {
    User,           ///< 调用方 `stop()`/`cancel()`。
    Replaced,       ///< 同一通道上启动了新动画，旧动画被替换。
    OwnerUnmounted, ///< 目标控件卸载。
    Completed,      ///< 自然播完或 `finish()`。
};

/// @brief 播放句柄。
///
/// 拷贝即共享同一次播放（与 `Ref<T>` 的语义相同）；最后一个副本销毁后播放状态随之释放，
/// 调度器也会在下一次推进时把它清理掉。
///
/// @par 线程安全
/// 仅限创建它的 UI 线程调用。
class JEWEL_API AnimationHandle {
public:
    /// @brief 构造空句柄：所有调用都是 no-op。
    AnimationHandle() noexcept = default;

    /// @brief 是否指向一次真实播放。
    /// @return 句柄非空时为 `true`。
    bool isValid() const noexcept;

    /// @brief 启动或恢复播放。
    ///
    /// `Idle` 从起点开始；`Paused` 继续；`Completed`/`Stopped` 从头重新开始。
    void play();

    /// @brief 暂停：保留当前位置。
    void pause();

    /// @brief 继续播放。
    void resume();

    /// @brief 停止并回到动画的起点。
    ///
    /// 填充方式包含"向后"（`FillMode::Backwards`/`Both`）时取动画起点值，否则写回
    /// 创建动画时记录的原值；两种都不保留播放位置。
    void stop();

    /// @brief 停止但保留当前取值（打断但不回弹）。
    void cancel();

    /// @brief 跳到终点并触发完成回调。
    void finish();

    /// @brief 翻转播放方向并从当前位置继续。
    ///
    /// `Forward`/`Alternate` 与 `Reverse`/`AlternateReverse` 两两互换。
    void reverse();

    /// @brief 跳转到指定位置。
    ///
    /// 位置从动画起点算起、可跨周期；越界按 0 与总时长截断，跳到终点即视为完成。
    /// @param[in] position 目标位置。
    void seek(Duration position);

    /// @brief 设置播放速率。
    ///
    /// 负数表示反向播放，0 表示冻结；运行中立即生效。
    /// @param[in] rate 速率。
    void setPlaybackRate(float rate);

    /// @brief 设置重复设置。
    ///
    /// 已经开始的动画从下一个周期起生效；已完成的动画不会因此复活，需要 `play()`。
    /// @param[in] repeat 重复设置。
    void setRepeat(Repeat repeat);

    /// @brief 设置播放方向。
    /// @param[in] direction 播放方向；运行中立即生效。
    void setDirection(PlaybackDirection direction);

    /// @brief 当前状态。
    /// @return 播放状态；空句柄返回 `Idle`。
    PlayState state() const noexcept;

    /// @brief 是否正在播放。
    /// @return 状态为 `Running` 时为 `true`。
    bool isRunning() const noexcept { return state() == PlayState::Running; }

    /// @brief 是否已暂停。
    /// @return 状态为 `Paused` 时为 `true`。
    bool isPaused() const noexcept { return state() == PlayState::Paused; }

    /// @brief 是否已经结束（完成或被停止）。
    /// @return 状态为 `Completed`/`Stopped` 时为 `true`。
    bool isFinished() const noexcept;

    /// @brief 单次迭代的时长。
    /// @return 动画跨度；空句柄为零。
    Duration duration() const noexcept;

    /// @brief 当前播放位置。
    /// @return 从动画起点算起的位置，可跨周期；空句柄为零。
    Duration currentTime() const noexcept;

    /// @brief 当前迭代序号。
    /// @return 从 0 开始；空句柄为 0。
    int currentIteration() const noexcept;

    /// @brief 本次播放使用的选项。
    /// @return 选项；空句柄返回默认选项。
    const AnimationOptions& options() const noexcept;

    /// @brief 本次播放涉及的通道。
    /// @return 通道列表；空句柄返回空列表。
    std::vector<ChannelId> channels() const;

    /// @brief 注册完成回调。
    ///
    /// 自然播完与 `finish()` 都会触发；回调在触发它的那次推进里同步执行。
    /// @param[in] handler 回调；后注册的替换先注册的。
    void onCompleted(std::function<void()> handler);

    /// @brief 注册停止回调。
    ///
    /// 停止、取消、被替换、卸载与自然完成都会触发一次。
    /// @param[in] handler 回调，参数为停止原因。
    void onStopped(std::function<void(StopReason)> handler);

    /// @brief 注册迭代回调。
    ///
    /// 每次跨过周期边界触发一次，参数是新周期序号；起点不触发。
    /// @param[in] handler 回调。
    void onIteration(std::function<void(int)> handler);

private:
    std::shared_ptr<detail::Playback> playback_;

    friend class AnimationScheduler;
};

} // namespace jewel::anim
