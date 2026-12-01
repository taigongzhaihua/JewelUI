#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

namespace jewel {

/// Linear-space, non-premultiplied RGBA. Components may exceed 1 for HDR
/// content; nothing here clamps. The swapchain's sRGB format does the encoding
/// on output, so values handed to the renderer stay linear.
struct Color {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    /// Alpha is never gamma encoded; only r, g and b are.
    static Color fromSrgb(float r, float g, float b, float a = 1.0f) noexcept;
    /// 0xAARRGGBB in sRGB, as produced by web and design tools.
    static Color fromArgb(std::uint32_t argb) noexcept;
    /// 0xRRGGBB in sRGB with an opaque alpha.
    static Color fromHex(std::uint32_t rgb) noexcept;

    Color withAlpha(float alpha) const noexcept;
    /// Multiplies r, g and b by alpha, as internal compositing expects.
    Color premultiplied() const noexcept;
    /// Divides premultiplied channels back by alpha; fully transparent colours
    /// keep their channels unchanged.
    Color unpremultiplied() const noexcept;
    /// Converts to sRGB-encoded components (still linear storage semantics are
    /// lost: the result is meant for 8-bit output and diagnostics).
    Color toSrgb() const noexcept;

    friend bool operator==(const Color&, const Color&) = default;
};

/// sRGB transfer functions, exposed because the renderer needs the same curve
/// for 8-bit clear colours and diagnostics.
float linearFromSrgb(float channel) noexcept;
float srgbFromLinear(float channel) noexcept;

} // namespace jewel
