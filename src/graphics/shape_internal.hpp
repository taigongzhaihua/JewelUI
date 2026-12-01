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

} // namespace jewel::detail
