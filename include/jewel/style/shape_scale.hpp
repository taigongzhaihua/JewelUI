#pragma once

/// @file
/// @brief 圆角半径梯度 `ShapeTokens`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/color_role.hpp>

namespace jewel::style {

/// @brief DIP 下的圆角半径梯度（设计 08 §5.3）。
///
/// `Full` 与控件尺寸成比例，而不是固定长度：它解析为较短边的一半，因此
/// token 表保存比例 `fullFactor`，而不是一个无意义的绝对半径。
struct ShapeTokens {
    float none = 0.0f;       ///< 无圆角，单位 DIP。
    float extraSmall = 4.0f; ///< 特小圆角，单位 DIP。
    float small = 8.0f;      ///< 小圆角，单位 DIP。
    float medium = 12.0f;    ///< 中圆角，单位 DIP。
    float large = 16.0f;     ///< 大圆角，单位 DIP。
    float extraLarge = 28.0f;///< 特大圆角，单位 DIP。
    /// @brief `ShapeScale::Full` 使用较短边的比例。
    float fullFactor = 0.5f;

    /// @brief 固定梯度的圆角半径。
    ///
    /// `Full` 在此返回 0，因为它需要控件尺寸；请使用双参数重载。
    /// @param[in] scale 形状梯度。
    /// @return 圆角半径，单位 DIP。
    float radius(ShapeScale scale) const noexcept;

    /// @brief 任意梯度的圆角半径。
    /// @param[in] scale 形状梯度。
    /// @param[in] shorterSide 控件较短边，单位 DIP；仅 `Full` 使用。
    /// @return 圆角半径，单位 DIP。
    float radius(ShapeScale scale, float shorterSide) const noexcept;

    /// @brief 比较两组形状 token。
    /// @param[in] other 待比较的 token。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const ShapeTokens&, const ShapeTokens&) = default;
};

} // namespace jewel::style
