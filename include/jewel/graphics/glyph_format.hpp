#pragma once

/// @file
/// @brief 字形位图格式 `GlyphFormat` 与着色器约定。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// @brief 光栅化后字形位图的存储格式，同时决定字形管线的采样方式。
///
/// 文本光栅化器产出该值，渲染器据此选择采样代码，因此全项目只有这一处定义。
/// 数值是着色器契约的一部分：`shaders/text.hlsl` 以 `GLYPH_FORMAT` 特化常量接收
/// 它，每个字形实例也把它存进自己的 `flags` 字段。距离格式中，着色器先把值换算
/// 回像素距离，再取覆盖度。
///
/// @par 线程安全
/// 纯值，可跨线程自由使用。
enum class GlyphFormat : std::uint8_t {
    Alpha8 = 0,   ///< R8 覆盖度：红色通道即字形的 alpha。
    Distance = 1, ///< R8 有符号距离：`128` 为轮廓，更大在内部、更小在外部。
    Color = 2,    ///< RGBA8 直通 alpha，用于彩色位图字形。
};

} // namespace jewel
