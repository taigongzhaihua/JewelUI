#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>

namespace jewel {

/// Geometry value types in device-independent pixels (DIP, 96 DPI reference).
///
/// They live in the base module because every layer speaks them: the platform
/// backends report client rectangles in DIP, the UI lays out in DIP and the
/// renderer consumes DIP scenes. `jewel/graphics/geometry.hpp` forwards here, so
/// graphics-oriented includes keep working.

/// Position in device-independent pixels (DIP, 96 DPI reference).
struct Point {
    float x = 0.0f;
    float y = 0.0f;

    friend bool operator==(const Point&, const Point&) = default;
};

struct Size {
    float width = 0.0f;
    float height = 0.0f;

    friend bool operator==(const Size&, const Size&) = default;
};

/// Axis aligned rectangle in DIP. Negative width or height are not normalised;
/// callers own the convention (layout produces non-negative sizes).
struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    float right() const noexcept { return x + width; }

    float bottom() const noexcept { return y + height; }

    /// True when the rectangle has no area; a NaN extent counts as empty.
    bool isEmpty() const noexcept { return !(width > 0.0f) || !(height > 0.0f); }

    /// Half-open containment, matching the renderer's scissor convention and hit
    /// testing: the left/top edges are inside, the right/bottom edges are not.
    bool contains(Point point) const noexcept {
        return point.x >= x && point.x < right() && point.y >= y && point.y < bottom();
    }

    /// True when the two rectangles share interior area (touching edges do not).
    bool intersects(const Rect& other) const noexcept {
        return x < other.right() && other.x < right() && y < other.bottom() && other.y < bottom();
    }

    /// Overlap of the two rectangles. Rectangles that do not overlap produce an
    /// empty rectangle at the clamped corner, so the result is always usable.
    Rect intersected(const Rect& other) const noexcept {
        const float left = (std::max)(x, other.x);
        const float top = (std::max)(y, other.y);
        const float rightEdge = (std::min)(right(), other.right());
        const float bottomEdge = (std::min)(bottom(), other.bottom());
        if (rightEdge <= left || bottomEdge <= top) {
            return Rect{left, top, 0.0f, 0.0f};
        }
        return Rect{left, top, rightEdge - left, bottomEdge - top};
    }

    /// Bounding box of the two rectangles.
    Rect united(const Rect& other) const noexcept {
        const float left = (std::min)(x, other.x);
        const float top = (std::min)(y, other.y);
        const float rightEdge = (std::max)(right(), other.right());
        const float bottomEdge = (std::max)(bottom(), other.bottom());
        return Rect{left, top, rightEdge - left, bottomEdge - top};
    }

    friend bool operator==(const Rect&, const Rect&) = default;
};

/// Four independent edge widths: padding, border thickness, margins.
struct Thickness {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    static constexpr Thickness all(float value) noexcept {
        return Thickness{value, value, value, value};
    }

    static constexpr Thickness symmetric(float horizontal, float vertical) noexcept {
        return Thickness{horizontal, vertical, horizontal, vertical};
    }

    /// Removes the inset from `size`, never going below zero.
    Size shrink(Size size) const noexcept {
        return Size{(std::max)(size.width - (left + right), 0.0f),
                    (std::max)(size.height - (top + bottom), 0.0f)};
    }

    /// Adds the inset to `size`.
    Size grow(Size size) const noexcept {
        return Size{size.width + left + right, size.height + top + bottom};
    }

    /// Moves the rectangle inward by the inset, which is what a padding box is.
    Rect deflate(Rect rect) const noexcept {
        const Size size = shrink(Size{rect.width, rect.height});
        return Rect{rect.x + left, rect.y + top, size.width, size.height};
    }

    friend bool operator==(const Thickness&, const Thickness&) = default;
};

/// Per-corner radii, clockwise from the top left.
struct CornerRadii {
    float topLeft = 0.0f;
    float topRight = 0.0f;
    float bottomRight = 0.0f;
    float bottomLeft = 0.0f;

    static constexpr CornerRadii uniform(float radius) noexcept {
        return CornerRadii{radius, radius, radius, radius};
    }

    friend bool operator==(const CornerRadii&, const CornerRadii&) = default;
};

/// Per-corner supersampling of the corner transition: 0 is a circular arc,
/// 1 is continuous curvature. Consumed by the box SDF (S1.3).
struct CornerSmoothing {
    float topLeft = 0.0f;
    float topRight = 0.0f;
    float bottomRight = 0.0f;
    float bottomLeft = 0.0f;

    friend bool operator==(const CornerSmoothing&, const CornerSmoothing&) = default;
};

/// Four independent insets, such as a shape shrinking away from its layout box.
struct EdgeInsets {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    friend bool operator==(const EdgeInsets&, const EdgeInsets&) = default;
};

} // namespace jewel
