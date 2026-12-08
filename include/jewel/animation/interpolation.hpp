#pragma once

/// @file
/// @brief 图形原语的插值规则：颜色、点、尺寸、变换与整刷。
///
/// 动画模块本身不依赖图形模块；这些特化把两边接起来，因此只有真正动画图形属性
/// （`Brush`、`Transform2D`）的目标才需要本头文件。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cmath>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel::anim {

/// @brief `Color` 的插值。
///
/// 通道本来就在线性空间，因此逐通道插值即可，不需要先解码。
template <>
struct Lerp<Color> {
    /// @brief 在两端颜色之间插值。
    /// @param[in] from 进度 0 处的颜色。
    /// @param[in] to 进度 1 处的颜色。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值得到的颜色。
    constexpr Color operator()(const Color& from, const Color& to, float progress) const {
        return Color{std::lerp(from.r, to.r, progress), std::lerp(from.g, to.g, progress),
                     std::lerp(from.b, to.b, progress), std::lerp(from.a, to.a, progress)};
    }
};

/// @brief `Point` 的插值。
template <>
struct Lerp<Point> {
    /// @brief 在两端之间插值。
    /// @param[in] from 进度 0 处的点。
    /// @param[in] to 进度 1 处的点。
    /// @param[in] progress 进度。
    /// @return 插值得到的点。
    constexpr Point operator()(const Point& from, const Point& to, float progress) const {
        return Point{std::lerp(from.x, to.x, progress), std::lerp(from.y, to.y, progress)};
    }
};

/// @brief `Size` 的插值。
template <>
struct Lerp<Size> {
    /// @brief 在两端之间插值。
    /// @param[in] from 进度 0 处的尺寸。
    /// @param[in] to 进度 1 处的尺寸。
    /// @param[in] progress 进度。
    /// @return 插值得到的尺寸。
    constexpr Size operator()(const Size& from, const Size& to, float progress) const {
        return Size{std::lerp(from.width, to.width, progress),
                    std::lerp(from.height, to.height, progress)};
    }
};

/// @brief `Transform2D` 的插值。
///
/// 逐分量插值矩阵：平移、缩放、斜切都精确，大角度旋转会经过退化矩阵（正常做法是
/// 先分解成平移/旋转/缩放再插值，等旋转动画真正需要时补上）。
template <>
struct Lerp<Transform2D> {
    /// @brief 在两端变换之间插值。
    /// @param[in] from 进度 0 处的变换。
    /// @param[in] to 进度 1 处的变换。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值得到的变换。
    constexpr Transform2D operator()(const Transform2D& from, const Transform2D& to,
                                     float progress) const {
        return Transform2D{std::lerp(from.m11, to.m11, progress),
                           std::lerp(from.m12, to.m12, progress),
                           std::lerp(from.m21, to.m21, progress),
                           std::lerp(from.m22, to.m22, progress),
                           std::lerp(from.dx, to.dx, progress),
                           std::lerp(from.dy, to.dy, progress)};
    }
};

/// @brief `Brush` 的插值。
///
/// 同类型且结构相容（纯色、停靠点数量相同的线性/径向渐变）时逐字段插值；其余组合
/// 在进度过半时离散切换——跨类型的交叉淡化需要材质层同时持有两张画刷，见设计 05 §11.5。
/// 完全不需要中间值、要纯离散切换时，用 `Tween<Brush, Step<Brush>>`（或
/// `Keyframes<Brush, Step<Brush>>`）显式选择阶跃规则，而不是改这里的插值。
template <>
struct Lerp<Brush> {
    /// @brief 在两端画刷之间插值。
    /// @param[in] from 进度 0 处的画刷。
    /// @param[in] to 进度 1 处的画刷。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值得到的画刷。
    Brush operator()(const Brush& from, const Brush& to, float progress) const;
};

/// @brief `Thickness` 的插值：四边逐分量插值。
///
/// 组合值（几个数字放在一起）是常见目标，逐分量插值就能表达"内边距从 8 涨到 16"。
template <>
struct Lerp<Thickness> {
    /// @brief 在两端边宽之间插值。
    /// @param[in] from 进度 0 处的边宽。
    /// @param[in] to 进度 1 处的边宽。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值得到的边宽。
    constexpr Thickness operator()(const Thickness& from, const Thickness& to,
                                   float progress) const {
        return Thickness{std::lerp(from.left, to.left, progress),
                         std::lerp(from.top, to.top, progress),
                         std::lerp(from.right, to.right, progress),
                         std::lerp(from.bottom, to.bottom, progress)};
    }
};

/// @brief `CornerRadii` 的插值：四角逐分量插值。
template <>
struct Lerp<CornerRadii> {
    /// @brief 在两端圆角之间插值。
    /// @param[in] from 进度 0 处的圆角。
    /// @param[in] to 进度 1 处的圆角。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值得到的圆角。
    constexpr CornerRadii operator()(const CornerRadii& from, const CornerRadii& to,
                                     float progress) const {
        return CornerRadii{std::lerp(from.topLeft, to.topLeft, progress),
                           std::lerp(from.topRight, to.topRight, progress),
                           std::lerp(from.bottomRight, to.bottomRight, progress),
                           std::lerp(from.bottomLeft, to.bottomLeft, progress)};
    }
};

/// @brief `CornerSmoothing` 的插值：四角平滑度逐分量插值。
template <>
struct Lerp<CornerSmoothing> {
    /// @brief 在两端平滑度之间插值。
    /// @param[in] from 进度 0 处的平滑度。
    /// @param[in] to 进度 1 处的平滑度。
    /// @param[in] progress 进度；0..1 之内为插值，之外为外推。
    /// @return 插值得到的平滑度。
    constexpr CornerSmoothing operator()(const CornerSmoothing& from,
                                         const CornerSmoothing& to, float progress) const {
        return CornerSmoothing{std::lerp(from.topLeft, to.topLeft, progress),
                               std::lerp(from.topRight, to.topRight, progress),
                               std::lerp(from.bottomRight, to.bottomRight, progress),
                               std::lerp(from.bottomLeft, to.bottomLeft, progress)};
    }
};

} // namespace jewel::anim
