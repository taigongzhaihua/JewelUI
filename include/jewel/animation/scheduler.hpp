#pragma once

/// @file
/// @brief 动画调度器 `AnimationScheduler`：启动、推进与替换动画。
///
/// 调度器只做三件事：登记句柄、按时间推进、处理"同一通道上的新动画替换旧动画"。它不
/// 拥有时钟——帧驱动（`FrameClock`）由应用层在每一帧把时间差交给 `advance()`，因此测试
/// 可以手动单步推进，渲染线程也不会被阻塞。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <functional>
#include <memory>

#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/options.hpp>
#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 动画调度器。
///
/// 句柄是播放状态的唯一所有者：调度器只保留弱引用，因此用户丢弃句柄后播放随之停止，
/// 下一次推进时被清理。
///
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 调度器销毁时所有正在播放的动画随之暂停（句柄仍可读状态，但不再被推进）。
class JEWEL_API AnimationScheduler {
public:
    /// @brief 构造空调度器。
    AnimationScheduler();

    /// @brief 销毁调度器；登记表随实现一起释放。
    ~AnimationScheduler();

    /// @brief 禁止复制：调度器拥有自己的登记表。
    AnimationScheduler(const AnimationScheduler&) = delete;

    /// @brief 禁止复制赋值：调度器拥有自己的登记表。
    AnimationScheduler& operator=(const AnimationScheduler&) = delete;

    /// @brief 启动一段动画。
    ///
    /// 与已有动画冲突的通道上的旧播放会收到 `onStopped(StopReason::Replaced)` 并停止
    /// （不回退取值：新动画马上接管）。整属性动画（子通道序号 0）与同一属性上的所有
    /// 子通道动画互相冲突，不同子通道之间互不影响。
    /// @param animation 动画。
    /// @param options 播放选项；`autoStart` 为假时返回 `Idle` 句柄。
    /// @return 播放句柄。
    AnimationHandle start(Animation animation, AnimationOptions options = {});

    /// @brief 注册"有动画开始播放"的唤醒回调。
    ///
    /// 调度器自己不会产生帧：帧循环由宿主（`Window`）驱动，它只在收到节拍时才
    /// `advance()`。因此只要有动画开始播放，就必须有人先把下一帧排上，否则动画会停在第一
    /// 帧上等别的输入来敲门——表现就是"滚轮没反应，鼠标一移又动了"。
    /// @param handler 回调；空表示不通知。
    void onAnimationStarted(std::function<void()> handler);

    /// @brief 推进所有正在播放的动画。
    ///
    /// 已经处于 `Idle`/`Paused`/`Completed`/`Stopped` 的句柄不推进；过期句柄被清理。
    /// @param[in] delta 距上一帧的时间差，可为负（回拨时间）。
    void advance(Duration delta);

    /// @brief 终止所有播放。
    /// @param[in] reason 停止原因，默认 `StopReason::User`。
    void stopAll(StopReason reason = StopReason::User);

    /// @brief 正在播放的句柄数量。
    /// @return 状态为 `Running` 的数量。
    std::size_t activeCount() const noexcept;

    /// @brief 仍然存活的句柄数量。
    /// @return 登记表中未过期的条目数。
    std::size_t handleCount() const noexcept;

    /// @brief 是否没有存活的句柄。
    /// @return 登记表为空时为 `true`。
    bool empty() const noexcept { return handleCount() == 0; }

private:
    /// @brief 实现，定义在 `scheduler.cpp`。
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel::anim
