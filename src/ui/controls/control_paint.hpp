#pragma once

/// @file
/// @brief 交互控件共用的绘制辅助。
///
/// 集中解析主题前景色并绘制焦点环，避免每个控件各自推导。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/paint_context.hpp>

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
/// 焦点环是该控件自己的画法：只有获得键盘焦点时才画，颜色由调用方给定。它不参与
/// 任何"状态层"，也不记录过渡——需要过渡的控件自己持有并播放动画。
/// @param[in,out] context 目标绘制上下文。
/// @param[in] control 目标控件。
/// @param[in] shape 焦点环沿用的轮廓。
/// @param[in] ring 焦点环颜色角色。
void paintFocusRing(PaintContext& context,
                    Control& control,
                    const Shape& shape,
                    style::ColorRole ring);

} // namespace jewel::detail
