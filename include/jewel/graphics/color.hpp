#pragma once

/// @file
/// @brief 线性空间颜色 `Color` 与 sRGB 传递函数。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// @brief 线性空间、非预乘的 RGBA 颜色。
///
/// 通道允许超过 `1` 以表达 HDR 内容，本类型不做任何钳制。写往交换链时由输出的
/// sRGB 格式完成编码，因此交到渲染器的值始终保持线性。相等比较逐通道精确比较，
/// 不设容差。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct Color {
    float r = 0.0f; ///< 红色通道，线性空间，取值通常为 0 到 1。
    float g = 0.0f; ///< 绿色通道，线性空间，取值通常为 0 到 1。
    float b = 0.0f; ///< 蓝色通道，线性空间，取值通常为 0 到 1。
    float a = 1.0f; ///< alpha 通道，线性空间且不做伽马编码，默认 `1.0f` 为不透明。

    /// @brief 从 sRGB 编码的分量构造颜色。
    ///
    /// 只有 `r`、`g`、`b` 经过伽马解码，`a` 始终保持线性。
    /// @param[in] r 红色分量，sRGB 编码。
    /// @param[in] g 绿色分量，sRGB 编码。
    /// @param[in] b 蓝色分量，sRGB 编码。
    /// @param[in] a alpha 分量，线性空间，默认 `1.0f` 为不透明。
    /// @return 对应的线性空间颜色。
    static Color fromSrgb(float r, float g, float b, float a = 1.0f) noexcept;

    /// @brief 从 `0xAARRGGBB` 打包值构造颜色。
    ///
    /// 打包值按 sRGB 编码解读，与 Web 与设计工具的输出一致。
    /// @param[in] argb 按 A、R、G、B 从高到低排列的 32 位 sRGB 值。
    /// @return 对应的线性空间颜色。
    static Color fromArgb(std::uint32_t argb) noexcept;

    /// @brief 从 `0xRRGGBB` 打包值构造不透明颜色。
    ///
    /// 打包值按 sRGB 编码解读，alpha 固定为不透明。
    /// @param[in] rgb 按 R、G、B 从高到低排列的 24 位 sRGB 值。
    /// @return 对应的线性空间颜色。
    static Color fromHex(std::uint32_t rgb) noexcept;

    /// @brief 替换 alpha 通道。
    /// @param[in] alpha 新 alpha 值，线性空间，不做钳制。
    /// @return 只改变 alpha 的副本。
    Color withAlpha(float alpha) const noexcept;

    /// @brief 求预乘 alpha 的颜色。
    ///
    /// 把 `r`、`g`、`b` 各自乘以 alpha，这是内部合成期望的表示。
    /// @return 预乘 alpha 的副本。
    Color premultiplied() const noexcept;

    /// @brief 把预乘 alpha 的通道还原为直通 alpha。
    ///
    /// 完全透明的颜色保持通道不变，避免除以 0。
    /// @return 直通 alpha 的副本。
    Color unpremultiplied() const noexcept;

    /// @brief 转换为 sRGB 编码的分量。
    ///
    /// 返回值的存储语义不再是线性空间，只用于 8 位输出与诊断。
    /// @return sRGB 编码的副本。
    Color toSrgb() const noexcept;

    friend bool operator==(const Color&, const Color&) = default;
};

/// @brief 把 sRGB 编码的通道值解码为线性值。
///
/// 渲染器对 8 位清屏色与诊断输出复用同一条曲线，因此该函数对外公开。
/// @param[in] channel sRGB 编码的通道值，取值通常为 0 到 1。
/// @return 线性空间的通道值。
float linearFromSrgb(float channel) noexcept;

/// @brief 把线性通道值编码为 sRGB。
/// @param[in] channel 线性空间的通道值，取值通常为 0 到 1。
/// @return sRGB 编码的通道值。
float srgbFromLinear(float channel) noexcept;

} // namespace jewel
