#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/style/color_role.hpp>

namespace jewel::style {

/// Corner radii scale in DIP (design 08 §5.3).
///
/// `Full` is proportional to the control, not a length: it resolves to half the
/// shorter side, so a token table stores the factor (`fullFactor`) instead of a
/// meaningless absolute radius.
struct ShapeTokens {
    float none = 0.0f;
    float extraSmall = 4.0f;
    float small = 8.0f;
    float medium = 12.0f;
    float large = 16.0f;
    float extraLarge = 28.0f;
    /// Share of the shorter side used by `ShapeScale::Full`.
    float fullFactor = 0.5f;

    /// Radius for a fixed step. `Full` returns 0 here: it needs the control's size,
    /// see the two-argument overload.
    float radius(ShapeScale scale) const noexcept;

    /// Radius for any step; `shorterSide` is only used by `Full`.
    float radius(ShapeScale scale, float shorterSide) const noexcept;

    friend bool operator==(const ShapeTokens&, const ShapeTokens&) = default;
};

} // namespace jewel::style
