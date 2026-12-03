#pragma once

/// @file
/// @brief 描边周长计算的内部接口。
///
/// 描边模型与场景构建器共用这些函数；后者需要周长来解析
/// `DashStyle::adjustToPerimeter`。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstddef>
#include <span>

#include <jewel/graphics/geometry.hpp>

namespace jewel::detail {

/// @brief 闭合多边形绕行一周的长度。
/// @param[in] points 多边形顶点，按声明顺序连接。
/// @return 周长，单位 DIP；少于三个点时返回 0。
float polygonPerimeter(std::span<const Point> points) noexcept;

/// @brief 轴对齐椭圆轮廓的长度。
///
/// 使用 Ramanujan 近似：任意长宽比下的相对误差不超过 1e-5。
/// @param[in] radius 椭圆的半轴长度，单位 DIP。
/// @return 周长，单位 DIP。
float ellipsePerimeter(Size radius) noexcept;

/// @brief 单一半径圆角矩形的轮廓长度。
///
/// 由四段直线与四段四分之一圆弧组成。
/// @param[in] size 矩形尺寸，单位 DIP。
/// @param[in] radius 圆角半径，单位 DIP；负值按 0 处理。
/// @return 周长，单位 DIP。
float roundedBoxPerimeter(Size size, float radius) noexcept;

} // namespace jewel::detail
