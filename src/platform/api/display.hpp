#pragma once

#include <cmath>
#include <string>

namespace jewel::platform {

// Platform-local value types in device-independent pixels. S1.1 unifies them
// with the public jewel::Size/jewel::Rect geometry types.

struct Size {
    float width = 0.0f;
    float height = 0.0f;

    friend bool operator==(const Size&, const Size&) = default;
};

struct Point {
    float x = 0.0f;
    float y = 0.0f;

    friend bool operator==(const Point&, const Point&) = default;
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    friend bool operator==(const Rect&, const Rect&) = default;
};

struct DisplayInfo {
    Rect workArea;                 // device-independent pixels
    float dpiScale = 1.0f;         // 96 DPI == 1.0
    bool hdr = false;
    std::string name;
};

inline float pixelsToDip(float pixels, float dpiScale) noexcept {
    return dpiScale > 0.0f ? pixels / dpiScale : pixels;
}

inline int dipToPixels(float dip, float dpiScale) noexcept {
    const float scaled = dpiScale > 0.0f ? dip * dpiScale : dip;
    return static_cast<int>(std::lround(scaled));
}

} // namespace jewel::platform
