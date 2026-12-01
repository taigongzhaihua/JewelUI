#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/graphics/brush.hpp>

namespace jewel {

/// Background blur. Only affects content painted below it, so it lives on the
/// compositor path rather than in the shape shader.
struct BlurBrush {
    float radius = 16.0f;  // DIP
    EdgeMode edge = EdgeMode::Clamp;

    operator Brush() const;

    friend bool operator==(const BlurBrush&, const BlurBrush&) = default;
};

} // namespace jewel
