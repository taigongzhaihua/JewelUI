#pragma once

// Builders and per-table entry points of the MD3 pack. Internal: a pack's tables are
// an implementation detail, only `md3::Design` is public. Keeping the builders here
// means the type scale, shape and motion tables are written once instead of once per
// file that happens to need a step.

#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/type_style.hpp>
#include <jewel/text/font_family.hpp>

#include <array>
#include <cstdint>

namespace jewel::style::md3::detail {

inline Color hex(std::uint32_t value) noexcept {
    return Color::fromHex(value);
}

/// One step of the type scale; `lineHeight` is the documented line box in DIP and is
/// stored as a multiple of the size, which is what layout expects.
inline TypeStyle typeStep(float size, float lineHeight, FontWeight weight) {
    TypeStyle style;
    style.font = Font::systemUI(size).withWeight(weight);
    style.lineHeight = lineHeight / size;
    style.letterSpacing = 0.0f;
    return style;
}

/// `blur`/`offsetY` are the shadow metrics in DIP, `tint` the tonal surface ratio.
inline ElevationStyle elevationStep(float blur, float offsetY, float shadowAlpha, float tint) {
    ElevationStyle style;
    style.shadow = SolidBrush{Color{0.0f, 0.0f, 0.0f, shadowAlpha}};
    style.shadowBlur = blur;
    style.shadowOffset = Point{0.0f, offsetY};
    style.surfaceTint = tint;
    return style;
}

inline MotionSpec motionStep(std::int64_t milliseconds, Easing easing) {
    return MotionSpec{Duration{milliseconds}, easing};
}

ColorScheme lightScheme();
ColorScheme darkScheme();
ColorScheme highContrastScheme();
std::array<TypeStyle, kTypeScaleCount> typeScale();
ShapeTokens shape();
std::array<MotionSpec, kMotionTokenCount> motion();

} // namespace jewel::style::md3::detail
