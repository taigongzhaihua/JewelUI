#pragma once

/// @file
/// @brief MD3 包自己的勾选标记：芯片与分段按钮共用的两段直线。
///
/// 对勾不是资源、也不是图标系统：一个图标系统会把"能画对勾"的控件拖成"必须带图片"，
/// 缺一张图就画不出来。两个控件盒子里的几何是同一份，只有边长与线宽不同，因此抽在这里，
/// 不各写一遍。
///
/// @warning 内部接口：仅限 MD3 包内部使用。

#include <jewel/core/geometry.hpp>
#include <jewel/graphics/path_shape.hpp>

namespace jewel::style::md3 {

/// @brief 勾选标记的路径：`size` 见方盒子里的一条对勾。
///
/// 参考点定义在 16 DIP 的盒子里再等比缩放，因此 16 DIP 的调用与芯片原来的常量逐点相同
/// （缩放系数正好是 1），既有的黄金帧不会因为抽出这份实现而移动。
/// @param[in] origin 盒子左上角，单位 DIP。
/// @param[in] size 盒子边长，单位 DIP。
/// @return 未闭合的路径，交给 `PaintContext::drawShape()` 描边。
PathShape checkMarkPath(Point origin, float size);

} // namespace jewel::style::md3
