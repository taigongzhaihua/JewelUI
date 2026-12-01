#pragma once

// Internal node types behind Shape. The public header only forward-declares
// ShapeNode; concrete nodes live in shape.cpp.

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel::detail {

/// One analytic shape in its own local space.
class ShapeNode {
public:
    ShapeNode() = default;
    ShapeNode(const ShapeNode&) = delete;
    ShapeNode& operator=(const ShapeNode&) = delete;
    virtual ~ShapeNode() = default;

    virtual Rect bounds() const noexcept = 0;
    /// Signed distance, negative inside.
    virtual float distance(Point point) const noexcept = 0;
};

/// Internal accessor so the renderer bridge can walk the node graph without
/// making the node type public.
struct ShapeAccess {
    static const ShapeNode* get(const Shape& shape) noexcept;
};

} // namespace jewel::detail
