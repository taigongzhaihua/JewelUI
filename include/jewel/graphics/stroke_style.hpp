#pragma once

/// @file
/// @brief 描边样式 `StrokeStyle` 与端点/连接方式。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief 开放轮廓的端点形状。
enum class LineCap {
    Butt,   ///< 在端点处平直截断。
    Round,  ///< 以端点为圆心、线宽为直径的半圆。
    Square, ///< 向端点外延伸半个线宽的方形。
};

/// @brief 轮廓转折处的连接方式。
enum class LineJoin {
    Miter, ///< 外边缘交于一点，受 `miterLimit` 限制。
    Round, ///< 外边缘用圆弧连接。
    Bevel, ///< 外边缘用直线斜切连接。
};

/// @brief 轮廓的绘制方式：形状提供几何，本结构提供线宽、偏移、连接、虚线与画刷。
///
/// 描边以轮廓为中心。端点与连接只对开放轮廓有意义；解析形状都是闭合的，
/// 因此在 S5.1 引入 `Path` 之前，它们只需要一条等宽带。
///
/// `offset` 把这条等宽带整体推到轮廓之外（正值）或之内（负值），因此"外扩一圈描边"
/// 不必再去构造一个更大的形状：焦点环、发光边、按下时的缩放描边都由它表达。
struct StrokeStyle {
    float width = 1.0f;      ///< 线宽，单位 DIP；负值按 0 处理。
    /// @brief 描边中线相对轮廓的偏移，单位 DIP；正值外扩、负值内缩。
    ///
    /// 偏移沿用 `scaling` 的口径：`ScaleWithShape` 时随形状一起缩放，
    /// `NonScaling` 时按屏幕 DIP 固定。只有解析距离场（矩形/椭圆/凸多边形）支持偏移，
    /// 任意路径会在 CPU 侧展开描边，此时偏移被忽略。
    float offset = 0.0f;
    LineCap cap = LineCap::Butt; ///< 端点形状。
    LineJoin join = LineJoin::Miter; ///< 连接方式。
    float miterLimit = 4.0f; ///< 斜接限制；小于 1 时按 1 处理。
    /// @brief 虚线样式；空表示实线。
    DashStyle dash;
    StrokeScaling scaling = StrokeScaling::ScaleWithShape; ///< 线宽随变换缩放的方式。
    Brush brush = SolidBrush{Color::fromArgb(0xFF000000)}; ///< 描边画刷。

    /// @brief 描边带的外沿相对轮廓的最大外扩量（`offset + width / 2`）。
    /// @return 不会小于 0；用于把绘制包围盒撑到描边足够大。
    float outerExtent() const noexcept;

    /// @brief 生效线宽。
    /// @return 负值收缩为 0，此时不绘制任何内容。
    float effectiveWidth() const noexcept;

    /// @brief 生效斜接限制。
    /// @return 不低于 1；小于 1 会把连接翻到外侧。
    float effectiveMiterLimit() const noexcept;

    /// @brief 判断描边是否不绘制任何内容。
    /// @return 线宽为 0 或画刷不绘制时为 `true`。
    bool isEmpty() const noexcept;

    /// @brief 比较两个描边样式。
    /// @param[in] other 待比较的样式。
    /// @return 全部字段相等时为 `true`。
    friend bool operator==(const StrokeStyle&, const StrokeStyle&) = default;
};

} // namespace jewel
