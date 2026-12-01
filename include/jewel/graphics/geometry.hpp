#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

namespace jewel {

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
