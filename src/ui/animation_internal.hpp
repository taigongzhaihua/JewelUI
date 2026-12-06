#pragma once

/// @file
/// @brief 控件动画的采样时钟：生产环境就是共享的 `FrameClock`，测试可以推进它。
///
/// 状态层这类合成属性由渲染线程按绝对时刻采样，因此控件不再需要「每帧被推一下」；
/// 测试要观察过渡中间值，就把这把时钟往前拨。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/frame_clock.hpp>

/// @brief 控件动画的内部实现细节
namespace jewel::detail {

/// @brief 控件动画的当前采样时刻。
///
/// 与渲染线程使用的 `FrameClock` 是同一把单调时钟，两侧算出的过渡中间值一致。
/// @return 采样时刻；生产环境等于 `FrameClock::now()`。
FrameTimePoint animationNow();

/// @brief 让控件动画的采样时钟前进（测试用）。
///
/// 只影响本线程里 `animationNow()` 的结果；应用运行期从不调用它。
/// @param[in] seconds 前进的秒数。
void advanceAnimationClock(float seconds);

/// @brief 登记一个正在过渡的状态层。
///
/// 重复登记只保留一份；句柄是弱引用，控件销毁后自动从表里消失。
/// @param[in] control 目标控件。
void registerStateLayerAnimation(Control& control);

/// @brief 让正在过渡的控件重绘，并剪掉已经跑完的。
///
/// 状态层的值按绝对时刻采样，所以这里不需要"推进"任何东西；它只负责让这一帧画上
/// 当前值（不透明度是烘在显示列表里的，重画才看得到），并在全部跑完后返回 `false`。
/// @return 这一帧之后还需要下一帧时为 `true`。
bool advanceControlAnimations();

} // namespace jewel::detail
