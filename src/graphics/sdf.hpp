#pragma once

// Internal SDF math shared by the analytic shapes. Kept out of the public headers
// because the functions are implementation detail, but in its own translation
// unit so they can be unit tested directly.

#include <span>

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel::detail {

/// Signed distance to a rounded box. Exact for circular corners (smoothing 0);
/// positive smoothing bends each corner towards a squircle, which makes the
/// distance approximate while the sign stays exact.
float sdRoundedBox(Point point, const Rect& bounds, const CornerRadii& radii,
                   const CornerSmoothing& smoothing) noexcept;

/// Signed distance to the ellipse inscribed in `bounds`. Exact for circles and on
/// the axes of non-uniform ellipses, approximated elsewhere.
float sdEllipse(Point point, const Rect& bounds) noexcept;

/// Signed distance to a closed polygon; fewer than three points is empty.
float sdPolygon(Point point, std::span<const Point> points, FillRule rule) noexcept;

/// Smallest singular value of the linear part of `transform`: the conservative
/// factor that keeps a transformed distance from overestimating.
float minScaleFactor(const Transform2D& transform) noexcept;

/// Largest singular value: how far a local length can stretch in scene space.
/// Used to pad culling bounds around wide strokes.
float maxScaleFactor(const Transform2D& transform) noexcept;

} // namespace jewel::detail
