#pragma once

/// @file
/// @brief MD3 包里浮层（菜单、子菜单、提示条）共用的阴影。
///
/// MD3 的高度档位是给移动端写的：level3 的模糊半径只有 6 DIP、下移 3 DIP，放到 PC 的
/// 浅色页面上就是一圈硬边，而且几乎不外扩——看起来像描了个边，而不是"浮起来了"。浮层
/// 因此不用档位，改用两层 SDF 阴影：一层贴身的接触阴影说明"它离表面有多高"，一层大范围
/// 的环境阴影把边界化开。
///
/// @warning 内部接口：仅限 MD3 包内部使用。

#include <jewel/style/control_visual.hpp>

namespace jewel::style::md3 {

/// @brief 浮层四周要预留的空白，单位 DIP。
///
/// 自绘阴影必须画在窗口里，窗口就得比卡片大一圈；这个数同时进 `measure()` 与
/// `Widget::visualInset()`，两边同源，卡片才会正好落在锚点上。
/// @return 最外那层阴影能覆盖到的距离。
float popupShadowBleed();

/// @brief 画浮层的阴影（接触层 + 环境层，都压在容器轮廓下面）。
/// @param[in,out] context 绘制上下文。
/// @param[in] host 视觉宿主，用来按主题解析阴影令牌。
/// @param[in] theme 当前主题，提供阴影颜色。
/// @param[in] surface 浮层容器的轮廓。
void paintPopupShadow(PaintContext& context, VisualHost& host, const Theme& theme,
                      const Shape& surface);

} // namespace jewel::style::md3
