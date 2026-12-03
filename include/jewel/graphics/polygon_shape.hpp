#pragma once

/// @file
/// @brief 闭合多边形形状 `PolygonShape`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <vector>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// @brief 凸多边形仍可走解析 GPU 路径的最大边数。
///
/// 渲染器实例布局正好携带这么多半平面，因此三角化器与 GPU 契约共享同一
/// 常量。
inline constexpr std::size_t kMaxPolygonEdges = 8;

/// @brief 闭合多边形。
///
/// 支持凸多边形与凹多边形；边自交时由填充规则决定内部。少于三个点时视为
/// 空形状。
struct PolygonShape {
    std::vector<Point> points;          ///< 多边形顶点，按顺序连接。
    FillRule fillRule = FillRule::NonZero; ///< 填充规则。

    /// @brief 转换为形状。
    /// @return 持有多边形几何的 `Shape`。
    operator Shape() const;
};

} // namespace jewel
