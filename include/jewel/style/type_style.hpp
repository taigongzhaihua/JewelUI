#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/text/font.hpp>

namespace jewel::style {

/// One step of the type ramp (design 08 §4.2): the font carries family, fallback
/// chain, size and weight; the layout multipliers stay separate so a theme can
/// retune rhythm without reloading fonts.
struct TypeStyle {
    /// Body text at the platform UI face.
    Font font = Font::systemUI(14.0f);
    /// Line height as a multiple of the font size.
    float lineHeight = 1.2f;
    /// Extra advance after every cluster, in DIP.
    float letterSpacing = 0.0f;

    friend bool operator==(const TypeStyle&, const TypeStyle&) = default;
};

} // namespace jewel::style
