#pragma once

/// @file
/// @brief Jewel Everyday 设计包的表构建器与共享度量。
///
/// 设计包的表是内部实现细节，公开类型只有 `everyday::Design`。把这些构建器
/// 放在一处，使字号、形状、动效与度量只写一次（设计 10 §2/§9）。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/animation/easing.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/type_style.hpp>
#include <jewel/text/font_family.hpp>

#include <array>
#include <cstdint>

namespace jewel::style::everyday::detail {

/// @brief 从 `0xRRGGBB` 或 `0xAARRGGBB` 构造颜色。
/// @param[in] value 打包的颜色值。
/// @return 解析后的颜色。
inline Color hex(std::uint32_t value) noexcept {
    return Color::fromHex(value);
}

/// @brief 构造字号表中的一步。
///
/// `lineHeight` 是文档给出的行框高度（DIP），这里换算成字号倍数保存，
/// 因为布局按倍数读取（设计 10 §2.2）。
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
/// @param[in] tint 表面色调比例；本包保持 0，表面不做色调。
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
/// @param[in] easing 缓动曲线（动画曲线类型，转存为 token 类型）。
/// @return 对应的动效规格。
inline MotionSpec motionStep(std::int64_t milliseconds, anim::Easing easing) {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 1.0f;
    float y2 = 1.0f;
    easing.bezierPoints(x1, y1, x2, y2);
    return MotionSpec{Duration{milliseconds}, Easing{x1, y1, x2, y2}};
}

// --- 全局度量令牌（设计 10 §2.1）-------------------------------------------

/// @brief 小号控件的最小高度，单位 DIP。
inline constexpr float kHeightSmall = 28.0f;
/// @brief 普通控件的最小高度，单位 DIP。
inline constexpr float kHeightDefault = 32.0f;
/// @brief 大号控件的最小高度，单位 DIP。
inline constexpr float kHeightLarge = 40.0f;
/// @brief 小号图标边长，单位 DIP。
inline constexpr float kIconSmall = 14.0f;
/// @brief 普通图标边长，单位 DIP。
inline constexpr float kIconDefault = 16.0f;
/// @brief 大号图标边长，单位 DIP。
inline constexpr float kIconLarge = 20.0f;
/// @brief 默认描边宽度，单位 DIP。
inline constexpr float kStroke = 1.0f;
/// @brief 焦点指示宽度，单位 DIP。
inline constexpr float kFocusWidth = 2.0f;
/// @brief 焦点指示与轮廓之间的间距，单位 DIP。
inline constexpr float kFocusGap = 2.0f;
/// @brief 标准列表行最小高度，单位 DIP。
inline constexpr float kRowStandard = 36.0f;
/// @brief 双行列表行最小高度，单位 DIP。
inline constexpr float kRowDouble = 56.0f;
/// @brief 紧凑列表行最小高度，单位 DIP。
inline constexpr float kRowCompact = 28.0f;

// --- 状态层强度（设计 10 §3.1）--------------------------------------------

/// @brief 浅色 hover 状态层 alpha。
inline constexpr float kHoverAlphaLight = 0.04f;
/// @brief 浅色 pressed 状态层 alpha。
inline constexpr float kPressAlphaLight = 0.08f;
/// @brief 深色 hover 状态层 alpha。
inline constexpr float kHoverAlphaDark = 0.06f;
/// @brief 深色 pressed 状态层 alpha。
inline constexpr float kPressAlphaDark = 0.12f;
/// @brief 实色表面上 hover 状态层 alpha（使用内容色）。
inline constexpr float kSolidHoverAlpha = 0.08f;
/// @brief 实色表面上 pressed 状态层 alpha（黑色）。
inline constexpr float kSolidPressAlpha = 0.12f;

// --- 动效曲线（设计 10 §3.2）----------------------------------------------

/// @brief CSS ease-out `(0,0,0.2,1)`，同时可直接用于动画曲线。
inline constexpr anim::Easing kEaseOut{0.0f, 0.0f, 0.2f, 1.0f};
/// @brief CSS ease-in `(0.4,0,1,1)`，同时可直接用于动画曲线。
inline constexpr anim::Easing kEaseIn{0.4f, 0.0f, 1.0f, 1.0f};
/// @brief CSS ease-in-out `(0.4,0,0.2,1)`，同时可直接用于动画曲线。
inline constexpr anim::Easing kEaseInOut{0.4f, 0.0f, 0.2f, 1.0f};

/// @brief 构造 Everyday 浅色配色方案。
/// @return 浅色配色方案。
ColorScheme lightScheme();

/// @brief 构造 Everyday 深色配色方案。
/// @return 深色配色方案。
ColorScheme darkScheme();

/// @brief 构造 Everyday 高对比度基线配色方案。
/// @return 高对比度配色方案。
ColorScheme highContrastScheme();

/// @brief 构造 Everyday 字号表。
/// @return 按 `kTypeScaleCount` 排列的字号表。
std::array<TypeStyle, kTypeScaleCount> typeScale();

/// @brief 构造 Everyday 形状表。
/// @return 形状 token。
ShapeTokens shape();

/// @brief 构造 Everyday 动效表。
/// @return 按 `kMotionTokenCount` 排列的动效表。
std::array<MotionSpec, kMotionTokenCount> motion();

/// @brief 构造 Everyday 高度表。
/// @return 按 `kElevationCount` 排列的高度样式。
std::array<ElevationStyle, kElevationCount> elevation();

} // namespace jewel::style::everyday::detail
