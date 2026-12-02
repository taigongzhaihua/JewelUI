#pragma once

// The platform layer speaks the same geometry values as the rest of the
// framework: DIP positions, sizes and rectangles from the base module.

#include <jewel/core/geometry.hpp>

#include <cmath>
#include <string>

namespace jewel::platform {

/// DPI of the 100% scale reference; every `dpiScale` is relative to it.
inline constexpr float kReferenceDpi = 96.0f;

struct DisplayInfo {
    Rect workArea;         // device-independent pixels
    float dpiScale = 1.0f; // 96 DPI == 1.0
    bool hdr = false;
    std::string name;
};

inline float pixelsToDip(float pixels, float dpiScale) noexcept {
    return dpiScale > 0.0f ? pixels / dpiScale : pixels;
}

/// Rounds to the nearest device pixel, which is the convention window sizes use.
inline int dipToPixels(float dip, float dpiScale) noexcept {
    const float scaled = dpiScale > 0.0f ? dip * dpiScale : dip;
    return static_cast<int>(std::lround(scaled));
}

} // namespace jewel::platform
