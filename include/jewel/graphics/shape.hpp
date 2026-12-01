#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <memory>
#include <utility>

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

enum class FillRule { NonZero, EvenOdd };
enum class BooleanOp { Union, Intersect, Subtract, Exclude };

namespace detail {
class ShapeNode;
struct ShapeAccess;
} // namespace detail

struct BoxShape;
struct EllipseShape;
struct PolygonShape;
struct GroupShape;

/// Immutable analytic shape: answers "inside?" and "how far is the boundary?"
/// without rasterising anything. Copies are cheap and shared.
///
/// Distances are signed and negative inside. They are exact for boxes, circles
/// and polygons; an ellipse is approximated, and after a non-uniform transform the
/// distance is scaled conservatively, so only the sign stays exact there.
class JEWEL_API Shape {
public:
    /// Empty shape: contains nothing, distance is +infinity.
    Shape() noexcept = default;

    bool isEmpty() const noexcept { return node_ == nullptr; }
    Rect bounds() const noexcept;

    bool contains(Point point) const;
    float distance(Point point) const;

    /// Empty when the transform cannot be inverted, so hit testing never divides
    /// by a degenerate matrix.
    Shape transformed(const Transform2D& transform) const;

    Shape operator|(const Shape& other) const;  // union
    Shape operator&(const Shape& other) const;  // intersection
    Shape operator-(const Shape& other) const;  // difference
    Shape operator^(const Shape& other) const;  // exclusive or

private:
    explicit Shape(std::shared_ptr<const detail::ShapeNode> node) noexcept
        : node_(std::move(node)) {}

    std::shared_ptr<const detail::ShapeNode> node_;

    friend struct detail::ShapeAccess;
    friend struct BoxShape;
    friend struct EllipseShape;
    friend struct PolygonShape;
    friend struct GroupShape;
};

} // namespace jewel
