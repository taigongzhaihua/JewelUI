#pragma once

// Internal bridge between the analytic shapes and the renderer: flattens a Shape
// (including its transform nodes) into the parameters a GPU instance needs.

#include <vector>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel::detail {

enum class RenderableShapeKind {
    Empty,
    Box,
    Ellipse,
    /// Convex polygon with at most kMaxPolygonEdges edges.
    ConvexPolygon,
    /// Boolean trees, concave polygons and anything the current GPU path cannot
    /// evaluate analytically.
    Unsupported,
};

inline constexpr std::size_t kMaxPolygonEdges = 8;

struct ShapeDescription {
    RenderableShapeKind kind = RenderableShapeKind::Empty;
    /// Maps the local parameters below into the shape's own space.
    Transform2D transform;
    /// Local axis aligned bounds of the primitive (untransformed).
    Rect localBounds;
    CornerRadii radii;
    CornerSmoothing smoothing;
    /// Polygon vertices in local space, clockwise or counter-clockwise.
    std::vector<Point> points;
};

/// Walks transform nodes so the caller only has to apply one transform.
ShapeDescription describeShape(const Shape& shape);

} // namespace jewel::detail
