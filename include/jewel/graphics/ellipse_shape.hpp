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

/// Axis aligned ellipse inside `bounds`; equal width and height give a circle,
/// whose distance is exact. Non-uniform radii use the standard normalised
/// approximation (exact on the axes).
struct EllipseShape {
    Rect bounds;

    operator Shape() const;
};

} // namespace jewel
