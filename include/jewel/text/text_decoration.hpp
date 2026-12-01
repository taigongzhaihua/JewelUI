#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/dash_style.hpp>

#include <cstdint>

namespace jewel {

enum class TextDecorationLine : std::uint8_t { Underline, Overline, Strikethrough };

/// One decoration painted with a line of text. Decorations never affect the line
/// box: they are drawn from the font metrics and do not take part in hit testing.
struct JEWEL_API TextDecoration {
    TextDecorationLine line = TextDecorationLine::Underline;
    /// Empty means "use the text foreground brush".
    Brush brush;
    /// Line thickness in DIP; 0 reads the font's underline thickness.
    float thickness = 0.0f;
    /// Distance from the reference edge in DIP; 0 reads the font metrics. A positive
    /// value pushes the rule away from its reference edge: down from the baseline
    /// for Underline, up from the baseline for Strikethrough and down from the line
    /// top for Overline.
    float offset = 0.0f;
    /// Optional dashes along the decoration; empty paints a solid line.
    DashStyle dash;
    /// Skip descenders instead of striking through them. Not implemented yet: the
    /// lines are drawn as continuous rules.
    bool skipInk = false;

    friend bool operator==(const TextDecoration& lhs, const TextDecoration& rhs) noexcept {
        return lhs.line == rhs.line && lhs.brush == rhs.brush && lhs.thickness == rhs.thickness &&
               lhs.offset == rhs.offset && lhs.dash == rhs.dash && lhs.skipInk == rhs.skipInk;
    }

    friend bool operator!=(const TextDecoration& lhs, const TextDecoration& rhs) noexcept {
        return !(lhs == rhs);
    }
};

} // namespace jewel
