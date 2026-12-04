#pragma once

/// @file
/// @brief 解析形状到 GPU 实例参数的内部桥接。
///
/// 把 `Shape`（包括变换节点）压平成渲染器需要的参数；只处理 GPU 路径
/// 能解析求值的形状。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <vector>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel::detail {

/// @brief GPU 实例可以解析求值的形状种类。
enum class RenderableShapeKind {
    Empty,          ///< 无几何，不产生实例。
    Box,            ///< 圆角矩形。
    Ellipse,        ///< 椭圆。
    ConvexPolygon,  ///< 边数不超过 `kMaxPolygonEdges` 的凸多边形。
    Path,           ///< 任意路径：距离要烘焙成贴图，着色器只做采样。
    Unsupported,    ///< 未知节点：只应出现在新增节点忘记实现 `toPath()` 时。
};

/// @brief 压平后的形状描述。
struct ShapeDescription {
    RenderableShapeKind kind = RenderableShapeKind::Empty;  ///< 压平后的形状种类。
    /// @brief 把下列局部参数映射到形状自身空间的变换。
    Transform2D transform;
    /// @brief 图元未经变换的局部轴对齐包围盒。
    Rect localBounds;
    /// @brief 四角半径，单位 DIP。
    CornerRadii radii;
    /// @brief 四角平滑度，0 表示圆弧。
    CornerSmoothing smoothing;
    /// @brief 局部空间中的多边形顶点，顺时针或逆时针均可。
    std::vector<Point> points;
    /// @brief `RenderableShapeKind::Path` 的几何；其余种类忽略。
    Path path;
};

/// @brief 压平形状及其变换节点。
///
/// 调用方只需再应用 `ShapeDescription::transform` 一次。
/// @param[in] shape 待压平的形状。
/// @return 压平结果；不支持的形状返回 `RenderableShapeKind::Unsupported`。
ShapeDescription describeShape(const Shape& shape);

} // namespace jewel::detail
