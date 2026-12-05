#pragma once

/// @file
/// @brief 由形状距离场派生的软阴影样式 `ShadowStyle`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// @brief 阴影样式：颜色、边缘过渡半径与偏移。
///
/// 阴影直接由形状的距离场生成（分册 03 §7.3），不做位图高斯模糊：`blurRadius` 越大
/// 边缘过渡越宽，绘制成本却与半径无关，因此 elevation 变化不需要重建任何纹理。
///
/// @par 坐标系
/// 与形状共用同一坐标系，长度单位 DIP；`offset` 的 y 轴向下为正。
struct ShadowStyle {
    /// @brief 阴影颜色；alpha 为 0 时不绘制。
    Color color{0.0f, 0.0f, 0.0f, 0.0f};
    /// @brief 边缘过渡半径，单位 DIP；0 表示硬边。
    float blurRadius = 0.0f;
    /// @brief 相对形状的偏移，单位 DIP。
    Point offset{0.0f, 0.0f};

    /// @brief 是否没有可见内容。
    /// @return 颜色 alpha 不为正时为 `true`。
    bool isEmpty() const noexcept { return !(color.a > 0.0f); }

    /// @brief 按全部字段比较两个样式。
    /// @param[in] other 待比较的样式。
    /// @return 相等时为 `true`。
    friend bool operator==(const ShadowStyle&, const ShadowStyle&) = default;
};

} // namespace jewel
