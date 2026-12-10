#pragma once

/// @file
/// @brief 绘制控件时用得上的通用辅助：解析前景画刷、把动效 token 换算成时长与曲线。
///
/// 这里**只有主题无关的东西**：具体怎么画（焦点环、状态层、水波纹……）归设计包的视觉
/// 实现，不归框架。框架一旦在这里放下某个主题的画法，就等于规定所有主题都长那样。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/animation/easing.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/theme.hpp>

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
