#pragma once

/// @file
/// @brief 轴对齐椭圆形状 `EllipseShape`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// @brief 位于 `bounds` 内部的轴对齐椭圆，宽与高相等时即为圆。
///
/// 圆的距离是精确的；非等比半径使用标准的归一化近似，在两条轴线上仍然精确。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct EllipseShape {
    Rect bounds; ///< 椭圆的外接矩形，单位 DIP，默认零矩形即空形状。

    /// @brief 转换为类型擦除的 `Shape`。
    /// @return 承载该椭圆的不可变形状；宽或高不大于 0 时返回空形状。
    operator Shape() const;
};

} // namespace jewel
