#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel {

/// The workhorse rectangle: four independent corner radii, four independent
/// corner smoothings and four independent edge insets (design 02 §3.2).
///
/// The inset rectangle is `size` shrunk by `edgeInsets`; radii are scaled down
/// proportionally when they would overlap, so the result never self-intersects.
/// `smoothing` interpolates each corner from a circular arc (0) to a squircle
/// (1); the corner distance is then an approximation, the inside test stays exact.
struct BoxShape {
    Size size;
    CornerRadii corners{};
    CornerSmoothing smoothing{};
    EdgeInsets edgeInsets{};

    /// The rectangle the SDF is built on, after the insets.
    Rect insetBounds() const noexcept;

    operator Shape() const;
};

/// Builds the box shape covering `bounds`: the "rectangle at an absolute
/// position" form that clips, image destinations and backgrounds all need.
JEWEL_API Shape rectShape(Rect bounds, CornerRadii corners = {}, CornerSmoothing smoothing = {});

} // namespace jewel
