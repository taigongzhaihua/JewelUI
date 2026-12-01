#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <optional>

#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// 2D affine transform, column-vector convention (p' = M * p):
///
///     | m11 m21 dx |
///     | m12 m22 dy |
///     |  0   0  1  |
///
/// Composition: `A.then(B)` applies A first and B second, so
/// `A.then(B).transformPoint(p) == B.transformPoint(A.transformPoint(p))`. The
/// world transform of a visual is `parent.world.then(local)`.
struct Transform2D {
    /// Determinants at or below this magnitude count as singular.
    static constexpr float kSingularEpsilon = 1e-6f;

    float m11 = 1.0f;
    float m12 = 0.0f;
    float m21 = 0.0f;
    float m22 = 1.0f;
    float dx = 0.0f;
    float dy = 0.0f;

    static constexpr Transform2D identity() noexcept { return Transform2D{}; }
    static constexpr Transform2D translation(Point delta) noexcept {
        return Transform2D{1.0f, 0.0f, 0.0f, 1.0f, delta.x, delta.y};
    }
    /// Negative factors mirror the geometry and flip the winding direction.
    static constexpr Transform2D scale(float sx, float sy) noexcept {
        return Transform2D{sx, 0.0f, 0.0f, sy, 0.0f, 0.0f};
    }
    /// Positive angles rotate counter-clockwise in a y-up coordinate system,
    /// which reads clockwise on screen because layout coordinates grow downwards.
    static Transform2D rotation(float radians);
    /// kx shears x by y, ky shears y by x.
    static constexpr Transform2D skew(float kx, float ky) noexcept {
        return Transform2D{1.0f, ky, kx, 1.0f, 0.0f, 0.0f};
    }
    static constexpr Transform2D reflection(bool flipX, bool flipY) noexcept {
        return scale(flipX ? -1.0f : 1.0f, flipY ? -1.0f : 1.0f);
    }
    /// Wraps `transform` so it runs around `pivot`:
    /// `translation(-pivot).then(transform).then(translation(pivot))`.
    static Transform2D around(Point pivot, const Transform2D& transform);

    /// Applies this transform first, then `next`.
    Transform2D then(const Transform2D& next) const noexcept;

    float determinant() const noexcept { return m11 * m22 - m12 * m21; }
    /// Determinants with a magnitude at or below kSingularEpsilon are treated as
    /// singular, so hit testing can reject degenerate visuals instead of
    /// producing infinities.
    bool isInvertible() const noexcept;
    /// Empty when the matrix is singular.
    std::optional<Transform2D> inverse() const;

    Point transformPoint(Point point) const noexcept;
    /// Ignores the translation, as a direction vector must.
    Point transformVector(Point vector) const noexcept;
    /// Axis aligned bounds of the transformed corners; conservative under
    /// rotation and skew.
    Rect transformBounds(Rect rect) const noexcept;

    friend bool operator==(const Transform2D&, const Transform2D&) = default;
};

/// Rotation/scale/mirror centre, relative to the visual's bounds (0..1).
struct TransformOrigin {
    Point normalized{0.5f, 0.5f};

    static constexpr TransformOrigin topLeft() noexcept { return TransformOrigin{{0.0f, 0.0f}}; }
    static constexpr TransformOrigin center() noexcept { return TransformOrigin{{0.5f, 0.5f}}; }
    static constexpr TransformOrigin bottomRight() noexcept {
        return TransformOrigin{{1.0f, 1.0f}};
    }
    static constexpr TransformOrigin custom(Point point) noexcept { return TransformOrigin{point}; }

    /// Resolves the origin against a bounds rectangle.
    Point resolve(const Rect& bounds) const noexcept {
        return Point{bounds.x + bounds.width * normalized.x,
                     bounds.y + bounds.height * normalized.y};
    }

    friend bool operator==(const TransformOrigin&, const TransformOrigin&) = default;
};

enum class StrokeScaling {
    ScaleWithShape,  ///< default: stroke width and dash lengths scale with the geometry
    NonScaling,      ///< SVG vector-effect="non-scaling-stroke": width stays in DIP
};

} // namespace jewel
