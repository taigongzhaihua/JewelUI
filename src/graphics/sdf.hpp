#pragma once

/// @file
/// @brief 解析形状共用的有符号距离场数学函数。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <span>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel::detail {

/// @brief 圆角矩形的有符号距离。
///
/// 圆角为圆弧（`smoothing` 为 0）时结果精确；正的平滑值把每个角弯向
/// 方圆形，此时距离是近似值，但符号仍然精确。
/// @param[in] point 查询点，单位 DIP。
/// @param[in] bounds 矩形包围盒，单位 DIP。
/// @param[in] radii 四角半径，单位 DIP。
/// @param[in] smoothing 四角平滑度，0 表示圆弧。
/// @return 内部为负、外部为正、边界为零的距离。
float sdRoundedBox(Point point, const Rect& bounds, const CornerRadii& radii,
                   const CornerSmoothing& smoothing) noexcept;

/// @brief 内接于 `bounds` 的椭圆的有符号距离。
///
/// 圆形与各向异性椭圆在坐标轴上时精确，其余位置为近似值。
/// @param[in] point 查询点，单位 DIP。
/// @param[in] bounds 椭圆的外接矩形，单位 DIP。
/// @return 内部为负、外部为正、边界为零的距离。
float sdEllipse(Point point, const Rect& bounds) noexcept;

/// @brief 闭合多边形的有符号距离。
///
/// 少于三个点时视为空多边形，返回空形状的距离。
/// @param[in] point 查询点，单位 DIP。
/// @param[in] points 多边形顶点，按声明顺序连接。
/// @param[in] rule 填充规则，决定自交区域的内部与外部。
/// @return 内部为负、外部为正、边界为零的距离。
float sdPolygon(Point point, std::span<const Point> points, FillRule rule) noexcept;

/// @brief 变换线性部分的最小奇异值。
///
/// 该值是保守缩放因子，保证变换后的距离不会被高估。
/// @param[in] transform 待查询的二维变换。
/// @return 最小奇异值；退化变换返回 0。
float minScaleFactor(const Transform2D& transform) noexcept;

/// @brief 变换线性部分的最大奇异值。
///
/// 表示局部长度在场景空间中的最大拉伸，用于给宽描边扩展裁剪包围盒。
/// @param[in] transform 待查询的二维变换。
/// @return 最大奇异值；无缩放的变换返回 1。
float maxScaleFactor(const Transform2D& transform) noexcept;

} // namespace jewel::detail
