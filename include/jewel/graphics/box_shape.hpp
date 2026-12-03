#pragma once

/// @file
/// @brief 四角与四边可独立配置的矩形 `BoxShape`、`rectShape()`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// @brief 矩形主力形状：四角独立圆角、四角独立平滑度与四边独立内缩（设计 02 §3.2）。
///
/// SDF 基于内缩后的矩形，即 `size` 按 `edgeInsets` 收缩的结果；相邻圆角会重叠时按
/// 比例缩小半径，因此结果永不出现自交。`smoothing` 把每个角从圆弧（0）插值到
/// 超椭圆（1）：此时角上的距离是近似值，内外判定仍然精确。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct BoxShape {
    Size size; ///< 矩形尺寸，单位 DIP，默认零尺寸；位置由 `rectShape()` 或变换给出。
    CornerRadii corners{}; ///< 四角圆角半径，单位 DIP，默认全为 0 即直角。
    CornerSmoothing smoothing{}; ///< 四角平滑度，取值 0 到 1，默认全为 0 即圆弧。
    EdgeInsets edgeInsets{}; ///< 四边内缩量，单位 DIP，默认全为 0；负值按 0 处理。

    /// @brief SDF 使用的矩形，即按 `edgeInsets` 内缩后的区域。
    /// @return 内缩后的矩形，单位 DIP；被吃掉的尺寸裁剪到不小于 0。
    Rect insetBounds() const noexcept;

    /// @brief 转换为类型擦除的 `Shape`。
    /// @return 承载该矩形的不可变形状；内缩后宽或高不大于 0 时返回空形状。
    operator Shape() const;
};

/// @brief 构造覆盖 `bounds` 的矩形形状。
///
/// 这是“绝对位置的矩形”形式：裁剪、图像目标区域与背景都使用它。
/// @param[in] bounds 矩形位置与尺寸，单位 DIP；空矩形返回空形状。
/// @param[in] corners 四角圆角半径，单位 DIP，默认全为 0。
/// @param[in] smoothing 四角平滑度，取值 0 到 1，默认全为 0。
/// @return 承载该矩形的不可变形状。
JEWEL_API Shape rectShape(Rect bounds, CornerRadii corners = {}, CornerSmoothing smoothing = {});

} // namespace jewel
