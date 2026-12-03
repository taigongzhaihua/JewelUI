#pragma once

/// @file
/// @brief 四边独立配置的边框 `BorderStyle` 与单边 `EdgeStroke`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/stroke_style.hpp>

namespace jewel {

/// @brief 边框的四条边。
enum class BorderEdge {
    Top,    ///< 上边。
    Right,  ///< 右边。
    Bottom, ///< 下边。
    Left    ///< 左边。
};

/// @brief 边框的一条边，独立配置宽度、画刷、端点、连接、虚线与缩放模式。
///
/// 四条边各自成段，绘制时拼成一条色带，因此每条边都可以有自己的画刷与虚线。
struct EdgeStroke {
    float width = 0.0f; ///< 线宽，单位 DIP，默认 `0.0f`，为 0 时不绘制。
    Brush brush; ///< 画刷，默认构造为空画刷，即不绘制。
    LineCap cap = LineCap::Butt; ///< 端点形状，默认 `LineCap::Butt`。
    LineJoin join = LineJoin::Miter; ///< 连接形状，默认 `LineJoin::Miter`。
    float miterLimit = 4.0f; ///< 斜接限制，默认 `4.0f`，仅斜接连接时生效。
    DashStyle dash; ///< 虚线模式，空模式表示实线。
    StrokeScaling scaling = StrokeScaling::ScaleWithShape; ///< 缩放模式，默认随几何缩放。

    /// @brief 生效线宽，负值按 0 处理。
    /// @return 不小于 0 的线宽，单位 DIP。
    float effectiveWidth() const noexcept;

    /// @brief 该边是否不绘制任何内容。
    /// @return 线宽不大于 0 或画刷为空时为 `true`。
    bool isEmpty() const noexcept;

    friend bool operator==(const EdgeStroke&, const EdgeStroke&) = default;
};

/// @brief 四条独立配置的边，绘制为一条连续色带。
///
/// 色带位于外轮廓与按各边宽度内缩的内轮廓之间，拐角由先到达的边填充，因此不会
/// 出现接缝、缺口或重复混合；各边宽度在拐角处叠加，与 CSS 边框的行为一致。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct BorderStyle {
    EdgeStroke top;    ///< 上边。
    EdgeStroke right;  ///< 右边。
    EdgeStroke bottom; ///< 下边。
    EdgeStroke left;   ///< 左边。

    /// @brief 外轮廓的圆角半径，单位 DIP。
    ///
    /// 分量为 0 的角沿用形状自身的圆角。
    CornerRadii radii{};

    /// @brief 不透明度，取值 0 到 1，默认 `1.0f`。
    ///
    /// 乘到每条边的画刷上，不改变虚线与几何。
    float opacity = 1.0f;

    /// @brief 按边取只读配置。
    /// @param[in] which 目标边。
    /// @return 该边的只读引用。
    const EdgeStroke& edge(BorderEdge which) const noexcept;

    /// @brief 按边取可修改配置。
    /// @param[in] which 目标边。
    /// @return 该边的可写引用。
    EdgeStroke& edge(BorderEdge which) noexcept;

    /// @brief 四条边是否都不绘制内容。
    /// @return 没有任何边绘制内容时为 `true`。
    bool isEmpty() const noexcept;

    /// @brief 内轮廓包围盒，即 `bounds` 按四边宽度内缩后的区域。
    /// @param[in] bounds 外轮廓包围盒，单位 DIP。
    /// @return 内缩后的矩形；四边宽度吃掉整个盒子时为零尺寸矩形。
    Rect innerBounds(const Rect& bounds) const noexcept;

    /// @brief 内轮廓圆角半径。
    ///
    /// 每个角减去相邻两条边的宽度，使内外轮廓同心。
    /// @param[in] outer 外轮廓圆角半径，单位 DIP。
    /// @return 内轮廓圆角半径，单位 DIP。
    CornerRadii innerRadii(const CornerRadii& outer) const noexcept;

    friend bool operator==(const BorderStyle&, const BorderStyle&) = default;
};

} // namespace jewel
