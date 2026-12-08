#pragma once

/// @file
/// @brief 交互控件共用的绘制辅助。
///
/// 集中解析主题前景色并绘制焦点环，避免每个控件各自推导。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/animation/easing.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/paint_context.hpp>

#include <chrono>

/// @brief 控件绘制的内部实现细节
namespace jewel::detail {

/// @brief 控件实际用于绘制的前景色
///
/// 显式画刷优先；没有显式画刷时取当前主题中该角色的画刷。
/// @param[in] explicitBrush 显式画刷，可为空。
/// @param[in] theme 当前主题。
/// @param[in] role 前景角色。
/// @return 用于绘制的画刷。
inline Brush resolveForeground(const Brush& explicitBrush,
                               const Theme& theme,
                               style::ColorRole role) {
    return explicitBrush.isNone() ? theme.brush(role) : explicitBrush;
}

/// @brief 绘制控件的焦点环（设计 08 §8.4）
///
/// 焦点环是该控件自己的画法：颜色由调用方给定，是否画由调用方用 `opacity` 决定——
/// 需要淡出过渡的控件把动画进度传进来即可。它不参与任何"状态层"，也不记录过渡。
/// @param[in,out] context 目标绘制上下文。
/// @param[in] control 目标控件。
/// @param[in] shape 焦点环沿用的轮廓。
/// @param[in] ring 焦点环颜色角色。
/// @param[in] opacity 不透明度，0 表示不画；超过 1 按 1 处理。
void paintFocusRing(PaintContext& context,
                    Control& control,
                    const Shape& shape,
                    style::ColorRole ring,
                    float opacity = 1.0f);

/// @brief 一次过渡的时长与曲线。
struct AnimMotion {
    anim::Duration duration; ///< 时长；设计包关闭动效时为 0。
    anim::Easing easing;     ///< 缓动曲线。
};

/// @brief 把设计包的动效 token 转成动画系统能用的时长与曲线。
///
/// 时长已经带上 `Theme::motionScale()`：减弱动效时缩短到 0，动画随即瞬时落值。
/// @param[in] theme 当前主题。
/// @param[in] token 动效 token。
/// @return 时长与曲线。
inline AnimMotion motionOf(const Theme& theme, style::MotionToken token) {
    const style::MotionSpec spec = theme.motion(token);
    return AnimMotion{std::chrono::duration_cast<anim::Duration>(spec.duration),
                      anim::Easing{spec.easing.x1, spec.easing.y1, spec.easing.x2, spec.easing.y2}};
}

} // namespace jewel::detail
