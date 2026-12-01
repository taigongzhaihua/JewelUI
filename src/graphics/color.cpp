#include <jewel/graphics/color.hpp>

#include <cmath>

namespace jewel {

namespace {

float channelFromByte(std::uint8_t value) noexcept {
    return static_cast<float>(value) / 255.0f;
}

} // namespace

float linearFromSrgb(float channel) noexcept {
    // IEC 61966-2-1 transfer function with the linear segment near black.
    return channel <= 0.04045f ? channel / 12.92f
                               : std::pow((channel + 0.055f) / 1.055f, 2.4f);
}

float srgbFromLinear(float channel) noexcept {
    return channel <= 0.0031308f ? channel * 12.92f
                                 : 1.055f * std::pow(channel, 1.0f / 2.4f) - 0.055f;
}

Color Color::fromSrgb(float r, float g, float b, float a) noexcept {
    return Color{linearFromSrgb(r), linearFromSrgb(g), linearFromSrgb(b), a};
}

Color Color::fromArgb(std::uint32_t argb) noexcept {
    const auto alpha = static_cast<std::uint8_t>((argb >> 24) & 0xFFu);
    const auto red = static_cast<std::uint8_t>((argb >> 16) & 0xFFu);
    const auto green = static_cast<std::uint8_t>((argb >> 8) & 0xFFu);
    const auto blue = static_cast<std::uint8_t>(argb & 0xFFu);
    return Color{linearFromSrgb(channelFromByte(red)), linearFromSrgb(channelFromByte(green)),
                 linearFromSrgb(channelFromByte(blue)), channelFromByte(alpha)};
}

Color Color::fromHex(std::uint32_t rgb) noexcept {
    return fromArgb(0xFF000000u | (rgb & 0x00FFFFFFu));
}

Color Color::withAlpha(float alpha) const noexcept {
    return Color{r, g, b, alpha};
}

Color Color::premultiplied() const noexcept {
    return Color{r * a, g * a, b * a, a};
}

Color Color::unpremultiplied() const noexcept {
    if (a == 0.0f) {
        return *this;
    }
    return Color{r / a, g / a, b / a, a};
}

Color Color::toSrgb() const noexcept {
    return Color{srgbFromLinear(r), srgbFromLinear(g), srgbFromLinear(b), a};
}

} // namespace jewel
