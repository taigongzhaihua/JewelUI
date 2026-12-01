#include <jewel/graphics/transform.hpp>

#include <cmath>
#include <limits>

namespace jewel {

Transform2D Transform2D::rotation(float radians) {
    const float cosine = std::cos(radians);
    const float sine = std::sin(radians);
    return Transform2D{cosine, sine, -sine, cosine, 0.0f, 0.0f};
}

Transform2D Transform2D::around(Point pivot, const Transform2D& transform) {
    // Bring the pivot to the origin, transform, then put it back: with `then`
    // meaning "this first", the wrap is translation(-pivot) before and
    // translation(pivot) after.
    return translation(Point{-pivot.x, -pivot.y})
        .then(transform)
        .then(translation(pivot));
}

Transform2D Transform2D::then(const Transform2D& next) const noexcept {
    // next * this, because this runs first.
    Transform2D result;
    result.m11 = next.m11 * m11 + next.m21 * m12;
    result.m12 = next.m12 * m11 + next.m22 * m12;
    result.m21 = next.m11 * m21 + next.m21 * m22;
    result.m22 = next.m12 * m21 + next.m22 * m22;
    result.dx = next.m11 * dx + next.m21 * dy + next.dx;
    result.dy = next.m12 * dx + next.m22 * dy + next.dy;
    return result;
}

bool Transform2D::isInvertible() const noexcept {
    return std::abs(determinant()) > kSingularEpsilon;
}

std::optional<Transform2D> Transform2D::inverse() const {
    const float det = determinant();
    if (std::abs(det) <= kSingularEpsilon) {
        return std::nullopt;
    }
    const float invDet = 1.0f / det;

    Transform2D result;
    result.m11 = m22 * invDet;
    result.m12 = -m12 * invDet;
    result.m21 = -m21 * invDet;
    result.m22 = m11 * invDet;
    result.dx = (m21 * dy - m22 * dx) * invDet;
    result.dy = (m12 * dx - m11 * dy) * invDet;
    return result;
}

Point Transform2D::transformPoint(Point point) const noexcept {
    return Point{m11 * point.x + m21 * point.y + dx, m12 * point.x + m22 * point.y + dy};
}

Point Transform2D::transformVector(Point vector) const noexcept {
    return Point{m11 * vector.x + m21 * vector.y, m12 * vector.x + m22 * vector.y};
}

Rect Transform2D::transformBounds(Rect rect) const noexcept {
    const Point corners[4] = {
        transformPoint(Point{rect.x, rect.y}),
        transformPoint(Point{rect.right(), rect.y}),
        transformPoint(Point{rect.right(), rect.bottom()}),
        transformPoint(Point{rect.x, rect.bottom()}),
    };

    float minX = corners[0].x;
    float maxX = corners[0].x;
    float minY = corners[0].y;
    float maxY = corners[0].y;
    for (const Point& corner : corners) {
        minX = corner.x < minX ? corner.x : minX;
        maxX = corner.x > maxX ? corner.x : maxX;
        minY = corner.y < minY ? corner.y : minY;
        maxY = corner.y > maxY ? corner.y : maxY;
    }
    return Rect{minX, minY, maxX - minX, maxY - minY};
}

} // namespace jewel
