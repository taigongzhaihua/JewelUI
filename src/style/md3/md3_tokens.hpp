#pragma once

/// @file
/// @brief MD3 设计包的表构建器与入口。
///
/// 设计包的表是内部实现细节，公开类型只有 `md3::Design`。把这些构建器
/// 放在一处，使字号、形状与动效表只写一次，而不是每个用到某一步的
/// 文件各写一份。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/type_style.hpp>
#include <jewel/text/font_family.hpp>

#include <array>
#include <cstdint>

namespace jewel::style::md3::detail {

/// @brief 从 `0xRRGGBB` 或 `0xAARRGGBB` 构造颜色。
/// @param[in] value 打包的颜色值。
/// @return 解析后的颜色。
inline Color hex(std::uint32_t value) noexcept {
    return Color::fromHex(value);
}

/// @brief 构造字号表中的一步。
///
/// `lineHeight` 是文档给出的行框高度（DIP），这里换算成字号倍数保存，
/// 因为布局按倍数读取。
/// @param[in] size 字号，单位 DIP。
/// @param[in] lineHeight 行框高度，单位 DIP。
/// @param[in] weight 字重。
/// @return 对应的排版样式。
inline TypeStyle typeStep(float size, float lineHeight, FontWeight weight) {
    TypeStyle style;
    style.font = Font::systemUI(size).withWeight(weight);
    style.lineHeight = lineHeight / size;
    style.letterSpacing = 0.0f;
    return style;
}

/// @brief 构造高度（elevation）表中的一步。
///
/// @param[in] blur 阴影模糊半径，单位 DIP。
/// @param[in] offsetY 阴影垂直偏移，单位 DIP。
/// @param[in] shadowAlpha 阴影透明度，范围 0–1。
/// @param[in] tint 表面色调比例，范围 0–1。
/// @return 对应的高度样式。
inline ElevationStyle elevationStep(float blur, float offsetY, float shadowAlpha, float tint) {
    ElevationStyle style;
    style.shadow = SolidBrush{Color{0.0f, 0.0f, 0.0f, shadowAlpha}};
    style.shadowBlur = blur;
    style.shadowOffset = Point{0.0f, offsetY};
    style.surfaceTint = tint;
    return style;
}

/// @brief 构造动效表中的一步。
/// @param[in] milliseconds 时长，单位毫秒。
/// @param[in] easing 缓动曲线。
/// @return 对应的动效规格。
inline MotionSpec motionStep(std::int64_t milliseconds, Easing easing) {
    return MotionSpec{Duration{milliseconds}, easing};
}

/// @brief 构造 MD3 浅色配色方案。
/// @return 浅色配色方案。
ColorScheme lightScheme();

/// @brief 构造 MD3 深色配色方案。
/// @return 深色配色方案。
ColorScheme darkScheme();

/// @brief 构造 MD3 高对比度配色方案。
/// @return 高对比度配色方案。
ColorScheme highContrastScheme();

/// @brief 构造 MD3 字号表。
/// @return 按 `kTypeScaleCount` 排列的字号表。
std::array<TypeStyle, kTypeScaleCount> typeScale();

/// @brief 构造 MD3 形状表。
/// @return 形状 token。
ShapeTokens shape();

/// @brief 构造 MD3 动效表。
/// @return 按 `kMotionTokenCount` 排列的动效表。
std::array<MotionSpec, kMotionTokenCount> motion();

} // namespace jewel::style::md3::detail
