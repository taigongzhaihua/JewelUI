#include "graphics/sdf.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace jewel::detail {

namespace {

constexpr float kInfinity = std::numeric_limits<float>::infinity();

float segmentDistance(Point point, Point a, Point b) noexcept {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float lengthSquared = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSquared > 0.0f) {
        t = ((point.x - a.x) * dx + (point.y - a.y) * dy) / lengthSquared;
        t = std::clamp(t, 0.0f, 1.0f);
    }
    const float px = point.x - (a.x + t * dx);
    const float py = point.y - (a.y + t * dy);
    return std::sqrt(px * px + py * py);
}

/// Scales the radii down so neighbours never overlap, like CSS does.
CornerRadii clampRadii(const Rect& bounds, const CornerRadii& radii) noexcept {
    const float width = std::max(bounds.width, 0.0f);
    const float height = std::max(bounds.height, 0.0f);

    float scale = 1.0f;
    const auto limit = [&scale](float available, float required) {
        if (required > 0.0f) {
            scale = std::min(scale, available / required);
        }
    };
    limit(width, radii.topLeft + radii.topRight);
    limit(width, radii.bottomLeft + radii.bottomRight);
    limit(height, radii.topLeft + radii.bottomLeft);
    limit(height, radii.topRight + radii.bottomRight);
    scale = std::clamp(scale, 0.0f, 1.0f);

    return CornerRadii{radii.topLeft * scale, radii.topRight * scale,
                       radii.bottomRight * scale, radii.bottomLeft * scale};
}

/// Superellipse power for a smoothing value: 2 is a circle, 4 a squircle.
float cornerExponent(float smoothing) noexcept {
    return 2.0f + 2.0f * std::clamp(smoothing, 0.0f, 1.0f);
}

} // namespace

float sdRoundedBox(Point point, const Rect& bounds, const CornerRadii& radiiIn,
                   const CornerSmoothing& smoothing) noexcept {
    if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
        return kInfinity;
    }
    const CornerRadii radii = clampRadii(bounds, radiiIn);

    const float midX = bounds.x + bounds.width * 0.5f;
    const float midY = bounds.y + bounds.height * 0.5f;
    const bool left = point.x < midX;
    const bool top = point.y < midY;

    const float radius = left ? (top ? radii.topLeft : radii.bottomLeft)
                             : (top ? radii.topRight : radii.bottomRight);
    const float smooth = left ? (top ? smoothing.topLeft : smoothing.bottomLeft)
                              : (top ? smoothing.topRight : smoothing.bottomRight);

    // Signed distances to the edges, negative outside.
    const float qx = std::max(bounds.x - point.x, point.x - bounds.right());
    const float qy = std::max(bounds.y - point.y, point.y - bounds.bottom());

    // Shrink the box by the corner radius; the corner region is the quadrant where
    // both of these are positive.
    const float x = qx + radius;
    const float y = qy + radius;
    const float cornerX = std::max(x, 0.0f);
    const float cornerY = std::max(y, 0.0f);

    float cornerDistance = 0.0f;
    if (const float exponent = cornerExponent(smooth); exponent > 2.0f + 1e-4f) {
        cornerDistance =
            std::pow(std::pow(cornerX, exponent) + std::pow(cornerY, exponent), 1.0f / exponent);
    } else {
        cornerDistance = std::sqrt(cornerX * cornerX + cornerY * cornerY);
    }

    return cornerDistance + std::min(std::max(x, y), 0.0f) - radius;
}

float sdEllipse(Point point, const Rect& bounds) noexcept {
    const float radiusX = bounds.width * 0.5f;
    const float radiusY = bounds.height * 0.5f;
    if (radiusX <= 0.0f || radiusY <= 0.0f) {
        return kInfinity;
    }

    const float px = point.x - (bounds.x + radiusX);
    const float py = point.y - (bounds.y + radiusY);

    const float normalizedX = px / radiusX;
    const float normalizedY = py / radiusY;
    const float k1 = std::sqrt(normalizedX * normalizedX + normalizedY * normalizedY);
    if (k1 <= 1e-6f) {
        // At the centre the gradient vanishes; report the shortest radius.
        return -std::min(radiusX, radiusY);
    }

    const float scaledX = normalizedX / radiusX;
    const float scaledY = normalizedY / radiusY;
    const float k2 = std::sqrt(scaledX * scaledX + scaledY * scaledY);
    if (k2 <= 0.0f) {
        return -std::min(radiusX, radiusY);
    }
    // Standard approximation: exact for circles and along the axes.
    return k1 * (k1 - 1.0f) / k2;
}

float sdPolygon(Point point, std::span<const Point> points, FillRule rule) noexcept {
    if (points.size() < 3) {
        return kInfinity;
    }

    float nearest = kInfinity;
    int winding = 0;
    int crossings = 0;

    for (std::size_t index = 0; index < points.size(); ++index) {
        const Point& a = points[index];
        const Point& b = points[(index + 1) % points.size()];
        nearest = std::min(nearest, segmentDistance(point, a, b));

        const bool upward = a.y <= point.y && b.y > point.y;
        const bool downward = b.y <= point.y && a.y > point.y;
        if (upward || downward) {
            const float t = (point.y - a.y) / (b.y - a.y);
            const float x = a.x + t * (b.x - a.x);
            if (x > point.x) {
                ++crossings;
                winding += upward ? 1 : -1;
            }
        }
    }

    const bool inside =
        rule == FillRule::NonZero ? winding != 0 : (crossings % 2) != 0;
    return inside ? -nearest : nearest;
}

float minScaleFactor(const Transform2D& transform) noexcept {
    // Singular values of the 2x2 linear part from the eigenvalues of A^T A.
    const float a = transform.m11;
    const float b = transform.m12;
    const float c = transform.m21;
    const float d = transform.m22;
    const float trace = a * a + b * b + c * c + d * d;
    const float determinant = a * d - b * c;
    const float discriminant = std::sqrt(std::max(0.0f, trace * trace - 4.0f * determinant * determinant));
    const float smallest = (trace - discriminant) * 0.5f;
    return std::sqrt(std::max(0.0f, smallest));
}

float maxScaleFactor(const Transform2D& transform) noexcept {
    const float a = transform.m11;
    const float b = transform.m12;
    const float c = transform.m21;
    const float d = transform.m22;
    const float trace = a * a + b * b + c * c + d * d;
    const float determinant = a * d - b * c;
    const float discriminant = std::sqrt(std::max(0.0f, trace * trace - 4.0f * determinant * determinant));
    const float largest = (trace + discriminant) * 0.5f;
    return std::sqrt(std::max(0.0f, largest));
}

} // namespace jewel::detail
