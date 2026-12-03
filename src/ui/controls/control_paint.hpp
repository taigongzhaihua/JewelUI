#pragma once

/// @file
/// @brief 交互控件共用的绘制辅助。
///
/// 集中解析主题前景色并绘制交互反馈，避免每个控件各自推导状态层或焦点环。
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

/// @brief 绘制一个控件的交互反馈（设计 08 §5.5、§8.4）
///
/// 按下与悬停绘制主题定义的状态层；焦点改为绘制焦点环而不是 12% 状态层，
/// 使获得焦点的控件在自己的表面上仍然可读。`overlay` 是状态层颜色（通常是
/// `OnSurface` 或 `OnPrimary`），`ring` 是焦点颜色（通常是 `Primary`）。
/// @param[in,out] context 目标绘制上下文。
/// @param[in] control 目标控件。
/// @param[in] shape 反馈使用的轮廓。
/// @param[in] overlay 状态层颜色角色。
/// @param[in] ring 焦点环颜色角色。
void paintInteraction(PaintContext& context,
                      const Control& control,
                      const Shape& shape,
                      style::ColorRole overlay,
                      style::ColorRole ring);

} // namespace jewel::detail
