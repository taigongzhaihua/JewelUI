#pragma once

/// @file
/// @brief 背景模糊画刷 `BlurBrush`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>

namespace jewel {

/// @brief 背景模糊：只影响绘制在其下方的内容。
///
/// 模糊在合成器路径上完成，而不是在形状着色器里，因此需要合成器支持。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct BlurBrush {
    float radius = 16.0f; ///< 模糊半径，单位 DIP，默认 `16.0f`，为 0 表示不模糊。
    EdgeMode edge = EdgeMode::Clamp; ///< 背景边缘采样方式，默认 `EdgeMode::Clamp`。

    /// @brief 转换为类型擦除的 `Brush`。
    /// @return 承载背景模糊的新画刷。
    operator Brush() const;

    friend bool operator==(const BlurBrush&, const BlurBrush&) = default;
};

} // namespace jewel
