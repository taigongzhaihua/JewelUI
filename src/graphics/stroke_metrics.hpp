#pragma once

// Internal outline length helpers shared by the stroke model and the scene
// builder, which needs a perimeter to resolve `DashStyle::adjustToPerimeter`.

#include <cstddef>
#include <span>

#include <jewel/graphics/geometry.hpp>

namespace jewel::detail {

/// Length of one full turn of a closed polygon.
float polygonPerimeter(std::span<const Point> points) noexcept;

/// Length of the outline of an axis aligned ellipse with the given radii.
/// Ramanujan's approximation: within 1e-5 relative error for any aspect ratio.
float ellipsePerimeter(Size radius) noexcept;

/// Length of a rounded box with one radius: straight runs plus four quarter arcs.
float roundedBoxPerimeter(Size size, float radius) noexcept;

} // namespace jewel::detail
