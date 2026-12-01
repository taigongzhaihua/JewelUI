#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>

namespace jewel {

/// Single flat colour. The only place a Color becomes paint.
///
/// Every brush struct must define operator==: std::variant compares alternatives
/// with it, and without it the compiler silently picks operator Brush() and the
/// comparison recurses forever.
struct SolidBrush {
    Color color;

    operator Brush() const;

    friend bool operator==(const SolidBrush&, const SolidBrush&) = default;
};

} // namespace jewel
