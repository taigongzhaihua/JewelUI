#include "ui/controls/control_paint.hpp"

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <algorithm>

namespace jewel::detail {

namespace {

// 出现时先涨宽再回落：前 1/4 涨到峰值，后 3/4 落回静止宽度。
constexpr float kGrowFraction = 0.25f;

} // namespace

float md3FocusRingWidth(float progress) noexcept {
    const float p = std::clamp(progress, 0.0f, 1.0f);
    if (!(p > 0.0f)) {
        return 0.0f;
    }
    if (p < kGrowFraction) {
        return kMd3FocusRingActiveWidth * (p / kGrowFraction);
    }
    return kMd3FocusRingActiveWidth +
           (kMd3FocusRingWidth - kMd3FocusRingActiveWidth) *
               ((p - kGrowFraction) / (1.0f - kGrowFraction));
}

anim::Animation md3FocusRingPulse(const Theme& theme, anim::AnimatedValue<float>& value) {
    value.set(0.0f);
    const AnimMotion motion = motionOf(theme, style::MotionToken::Emphasized);
    return anim::tween(value, 1.0f, motion.duration, motion.easing);
}

void paintMd3FocusRing(PaintContext& context,
                       const Theme& theme,
                       const Shape& shape,
                       float offset,
                       float progress) {
    const float width = md3FocusRingWidth(progress);
    if (!(width > 0.0f)) {
        return;
    }
    StrokeStyle stroke;
    stroke.width = width;
    stroke.offset = offset;
    stroke.brush = SolidBrush{theme.color(style::ColorRole::Secondary)};
    context.drawShape(shape, Brush{}, stroke);
}

} // namespace jewel::detail
