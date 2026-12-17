#pragma once

/// @file
/// @brief 徽标附着绘制的内部入口：控件基类查询附加徽标并在前景层绘制。
///
/// @warning 内部接口：仅限 JewelUI 内部使用。

namespace jewel {

/// @brief 前向声明绘制上下文；附着徽标在控件的前景显示列表里录制指令。
class PaintContext;

/// @brief 前向声明控件类型；附加徽标配置挂在锚点控件上。
class Widget;

namespace detail {

/// @brief 控件是否附着了徽标。
/// @param[in] widget 目标控件。
/// @return 已附加徽标配置时为 `true`。
bool hasAttachedBadge(const Widget& widget);

/// @brief 在控件子内容之后绘制附着徽标。
/// @param[in,out] context 绘制上下文。
/// @param[in] widget 锚点控件。
void paintAttachedBadge(PaintContext& context, const Widget& widget);

} // namespace detail

} // namespace jewel
