#pragma once

/// @file
/// @brief 渐变停靠点 `GradientStop` 与线性、径向、扫掠三种渐变画刷。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <vector>

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief 渐变上的一个停靠点。
///
/// 构建 `Brush` 时会排序停靠点、把偏移裁剪到 0 到 1 并强制单调不减，因此手写顺序
/// 与越界偏移都会被规范化。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct GradientStop {
    float offset = 0.0f; ///< 沿渐变轴的位置，取值 0 到 1，默认 `0.0f`。
    Color color; ///< 该位置的颜色，默认构造为不透明黑色。

    friend bool operator==(const GradientStop&, const GradientStop&) = default;
};

/// @brief 渐变在 0 到 1 之外区域的延展方式。
enum class GradientSpread {
    Clamp, ///< 超出两端时保持端点颜色。
    Repeat, ///< 按周期重复。
    Mirror  ///< 按周期镜像往返。
};

/// @brief 渐变停靠点之间的插值方式。
enum class GradientInterpolation {
    Linear, ///< 在颜色通道上线性插值，默认方式。
    Oklab   ///< 在 Oklab 感知均匀空间中插值，过渡更均匀。
};

/// @brief 规范化渐变停靠点：排序、把偏移裁剪到 0 到 1 并强制单调不减。
///
/// 排序是稳定的，偏移相同的停靠点保持原有顺序；负偏移按 0、大于 1 的偏移按 1
/// 处理。
/// @param[in] stops 待规范化的停靠点，按值传入。
/// @return 规范化后的停靠点序列。
std::vector<GradientStop> normalizeGradientStops(std::vector<GradientStop> stops);

/// @brief 线性渐变画刷：沿 `start` 到 `end` 的连线分布停靠点。
///
/// 坐标相对被绘制形状的包围盒（0 到 1），除非 `transform` 把坐标映射到别处。
/// 构建 `Brush` 时空停靠点得到空画刷，所有停靠点同色时退化为 `SolidBrush`。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct LinearGradientBrush {
    Point start{0.0f, 0.0f}; ///< 渐变起点，相对坐标，默认 `(0, 0)`。
    Point end{1.0f, 0.0f}; ///< 渐变终点，相对坐标，默认 `(1, 0)`。
    std::vector<GradientStop> stops; ///< 停靠点序列；空表示不绘制。
    GradientSpread spread = GradientSpread::Clamp; ///< 超出起止点后的延展方式，默认夹取。
    GradientInterpolation interpolation = GradientInterpolation::Linear; ///< 插值方式，默认线性。
    Transform2D transform; ///< 画刷变换，默认单位矩阵。

    /// @brief 转换为类型擦除的 `Brush`。
    /// @return 承载该渐变的画刷；空停靠点返回空画刷，等色停靠点退化为纯色画刷。
    operator Brush() const;

    friend bool operator==(const LinearGradientBrush&, const LinearGradientBrush&) = default;
};

/// @brief 径向渐变画刷：以 `center` 为中心、`radius` 为椭圆半径分布停靠点。
///
/// `origin` 是两心渐变的焦点；与中心重合时得到同心渐变。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct RadialGradientBrush {
    Point center{0.5f, 0.5f}; ///< 渐变中心，相对坐标，默认 `(0.5, 0.5)`。
    Size radius{0.5f, 0.5f}; ///< 椭圆半径，相对坐标，默认 `(0.5, 0.5)`。
    Point origin{0.5f, 0.5f}; ///< 两心渐变的焦点，相对坐标，默认与中心重合。
    std::vector<GradientStop> stops; ///< 停靠点序列；空表示不绘制。
    GradientSpread spread = GradientSpread::Clamp; ///< 超出半径后的延展方式，默认夹取。
    GradientInterpolation interpolation = GradientInterpolation::Linear; ///< 插值方式，默认线性。
    Transform2D transform; ///< 画刷变换，默认单位矩阵。

    /// @brief 转换为类型擦除的 `Brush`。
    /// @return 承载该渐变的画刷；空停靠点返回空画刷，等色停靠点退化为纯色画刷。
    operator Brush() const;

    friend bool operator==(const RadialGradientBrush&, const RadialGradientBrush&) = default;
};

/// @brief 扫掠渐变画刷：绕 `center` 按角度分布停靠点。
///
/// 角度单位为弧度，停靠点映射到 `startAngle` 到 `endAngle` 的区间；默认从 0 扫到
/// 约 2π，覆盖整周。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct SweepGradientBrush {
    Point center{0.5f, 0.5f}; ///< 扫掠中心，相对坐标，默认 `(0.5, 0.5)`。
    float startAngle = 0.0f; ///< 起始角，单位弧度，默认 `0.0f`。
    float endAngle = 6.2831853f; ///< 结束角，单位弧度，默认约 `2π`。
    std::vector<GradientStop> stops; ///< 停靠点序列；空表示不绘制。
    Transform2D transform; ///< 画刷变换，默认单位矩阵。

    /// @brief 转换为类型擦除的 `Brush`。
    /// @return 承载该渐变的画刷；空停靠点返回空画刷，等色停靠点退化为纯色画刷。
    operator Brush() const;

    friend bool operator==(const SweepGradientBrush&, const SweepGradientBrush&) = default;
};

} // namespace jewel
