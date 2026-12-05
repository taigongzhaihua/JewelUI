#pragma once

/// @file
/// @brief 亚克力材质画刷 `AcrylicBrush`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>

namespace jewel {

/// @brief 亚克力材质：在模糊、降饱和的背景之上叠加半透明色调。
///
/// 标题栏与浮出层使用该材质。画刷只影响绘制在其下方的内容，因此走合成器路径而非
/// 形状着色器；没有合成器支持的后端无法呈现该效果。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct AcrylicBrush {
    /// @brief 叠加在背景之上的色调。
    ///
    /// 线性空间 RGBA，默认 `{0.12, 0.12, 0.12, 0.72}`，即深灰、72% 不透明。
    Color tint{0.12f, 0.12f, 0.12f, 0.72f};
    float blurRadius = 30.0f; ///< 背景模糊半径，单位 DIP，默认 `30.0f`，为 0 表示不模糊。
    /// @brief 噪点强度。
    ///
    /// 取值 0 到 1，默认 `0.03f`。合成时在 gamma 空间叠加一层过 3×3 帐篷核的灰度颗粒：
    /// 颗粒是一个设备像素尺度、分布均匀的低对比度纹理（Windows 亚克力那种磨砂感），
    /// `1.0f` 时颗粒峰值约 ±75% 灰阶。
    float noiseOpacity = 0.03f;
    /// @brief 噪点缩放。
    ///
    /// 默认 `1.0f` 表示一个噪点纹素对应一个设备像素。
    float noiseScale = 1.0f;
    float luminosity = 0.0f; ///< 背景明度修正，取值 -1 到 1，默认 `0.0f` 表示不修正。
    float saturation = 1.0f; ///< 背景饱和度修正，默认 `1.0f` 表示不改变。
    EdgeMode edge = EdgeMode::Clamp; ///< 背景边缘采样方式，默认 `EdgeMode::Clamp`。

    /// @brief 转换为类型擦除的 `Brush`。
    /// @return 承载该材质的新画刷。
    operator Brush() const;

    friend bool operator==(const AcrylicBrush&, const AcrylicBrush&) = default;
};

} // namespace jewel
