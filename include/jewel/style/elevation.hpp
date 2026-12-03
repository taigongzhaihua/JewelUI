#pragma once

/// @file
/// @brief 单一高度层级的表面外观 `ElevationStyle`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>

namespace jewel::style {

/// @brief 某一高度层级的表面外观（设计 08 §4.2/§5.4）。
///
/// `surface` 已经带有色调：设计包按该层级比例把 `Primary` 混入 `Surface`，
/// 控件直接绘制该表面，不自行混色。阴影是 SDF 偏移形状（设计 03），不是
/// 九宫格位图。
struct ElevationStyle {
    /// @brief 设计包给出的填充表面。
    ///
    /// `Theme` 会按配色方案从 `surfaceTint` 重新计算，控件不自行混色。
    Brush surface;
    /// @brief 阴影画刷；alpha 表示该层级的强度。
    Brush shadow;
    /// @brief 阴影高斯模糊半径，单位 DIP。
    float shadowBlur = 0.0f;
    /// @brief 阴影相对形状的偏移，单位 DIP。
    Point shadowOffset{0.0f, 1.0f};
    /// @brief 色调表面中 `Primary` 的混合比例；0 表示不混合。
    float surfaceTint = 0.0f;

    /// @brief 比较两个高度样式的全部参数。
    /// @param[in] other 待比较的样式。
    /// @return 全部参数相等时为 `true`。
    friend bool operator==(const ElevationStyle&, const ElevationStyle&) = default;
};

} // namespace jewel::style
