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

anim::Animation md3FocusRingHide(anim::AnimatedValue<float>& value) {
    // 先把值落回 0：环这一帧就消失，不用等到下一次采样。
    value.set(0.0f);
    // 只写值停不掉还在跑的出现动画——同一通道上还有播放时，它下一帧会把这个值又推
    // 回去。零时长动画接管同一个通道：调度器按通道替换旧播放，新播放立刻完成并把 0
    // 写回同一个变量，环因此不会"复活"。
    return anim::tween(value, 0.0f, anim::Duration{});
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
