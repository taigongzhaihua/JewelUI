// Jewel Everyday 交互反馈实现（设计 10 §3.1–§3.3）。状态层、水波纹与焦点环各走
// 独立通道；同一通道的新动画会替换旧播放，因此快速反向不会跳回初始值。

#include "feedback.hpp"

#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <algorithm>
#include <cmath>

namespace jewel::style::everyday::detail {

namespace {

// 状态过渡与波纹的文档时长（设计 10 §3.2–§3.3），单位毫秒。
constexpr std::int64_t kHoverEnterMs = 120;
constexpr std::int64_t kHoverExitMs = 150;
constexpr std::int64_t kPressEnterMs = 60;
constexpr std::int64_t kPressReleaseMs = 120;
constexpr std::int64_t kFocusGlowMs = 100;
constexpr std::int64_t kRippleGrowMs = 240;
constexpr std::int64_t kRippleFadeInMs = 60;
constexpr std::int64_t kRippleReleaseMs = 160;
constexpr std::int64_t kRippleCancelMs = 100;
constexpr float kRippleFadeInEnd = 0.82f;
constexpr float kNeutralRippleAlphaLight = 0.10f;
constexpr float kNeutralRippleAlphaDark = 0.12f;
constexpr float kSolidRippleAlpha = 0.12f;
constexpr float kFocusHaloAlpha = 0.18f;

std::int64_t scaledMs(const Theme& theme, std::int64_t milliseconds) noexcept {
    return static_cast<std::int64_t>(
        std::llround(static_cast<double>(milliseconds) * theme.motionScale()));
}

anim::Duration durationOf(std::int64_t milliseconds) noexcept {
    return std::chrono::duration_cast<anim::Duration>(std::chrono::milliseconds{milliseconds});
}

float hoverAlpha(const Theme& theme, bool solid) noexcept {
    if (solid) {
        return kSolidHoverAlpha;
    }
    return isDark(theme) ? kHoverAlphaDark : kHoverAlphaLight;
}

float pressAlpha(const Theme& theme, bool solid) noexcept {
    if (solid) {
        return kSolidPressAlpha;
    }
    return isDark(theme) ? kPressAlphaDark : kPressAlphaLight;
}

float rippleAlpha(const Theme& theme, bool solid) noexcept {
    if (solid) {
        return kSolidRippleAlpha;
    }
    return isDark(theme) ? kNeutralRippleAlphaDark : kNeutralRippleAlphaLight;
}

} // namespace

InteractionFeedback::InteractionFeedback(VisualHost& host)
    : host_(host),
      hover_(host.createAnimatedValue(0.0f)),
      press_(host.createAnimatedValue(0.0f)),
      focusGlow_(host.createAnimatedValue(0.0f)),
      rippleProgress_(host.createAnimatedValue(0.0f)),
      rippleFade_(host.createAnimatedValue(0.0f)) {}

void InteractionFeedback::stateChanged(const Theme& theme,
                                       bool enabled,
                                       bool hovered,
                                       bool pressed,
                                       bool focused) {
    const bool nextHovered = enabled && hovered;
    const bool nextPressed = enabled && pressed;
    const bool nextFocused = enabled && focused;

    if (nextHovered != hovered_ || nextPressed != pressed_) {
        const bool wasHovered = hovered_;
        const bool wasPressed = pressed_;
        hovered_ = nextHovered;
        pressed_ = nextPressed;
        if (hovered_ != wasHovered) {
            const std::int64_t ms = hovered_ ? kHoverEnterMs : kHoverExitMs;
            host_.animateVisual(anim::tween(hover_, hovered_ ? 1.0f : 0.0f,
                                           durationOf(scaledMs(theme, ms)), kEaseOut));
        }
        if (pressed_ != wasPressed) {
            const std::int64_t ms = pressed_ ? kPressEnterMs : kPressReleaseMs;
            host_.animateVisual(anim::tween(press_, pressed_ ? 1.0f : 0.0f,
                                            durationOf(scaledMs(theme, ms)), kEaseOut));
        }
    }
    if (nextFocused != focused_) {
        focused_ = nextFocused;
        host_.animateVisual(anim::tween(focusGlow_, focused_ ? 1.0f : 0.0f,
                                        durationOf(scaledMs(theme, kFocusGlowMs)), kEaseOut));
    }
    if (!enabled && rippleFade_.get() > 0.0f) {
        cancelled(theme);
    }
}

void InteractionFeedback::pressed(const Theme& theme, Point position) {
    rippleOrigin_ = position;
    if (isHighContrast(theme) || reducedMotion(theme)) {
        return;
    }
    rippleActive_ = true;
    // 重复按下时从当前可见状态平滑转入新波纹；完全淡出后重新展开。
    if (!(rippleFade_.get() > 0.01f)) {
        rippleProgress_.set(0.0f);
        rippleFade_.set(0.0f);
    }
    host_.animateVisual(anim::tween(rippleProgress_, 1.0f,
                                    durationOf(scaledMs(theme, kRippleGrowMs)), kEaseOut));
    host_.animateVisual(anim::tween(rippleFade_, 1.0f,
                                    durationOf(scaledMs(theme, kRippleFadeInMs)), kEaseOut));
}

void InteractionFeedback::released(const Theme& theme) {
    if (!rippleActive_) {
        return;
    }
    rippleActive_ = false;
    if (isHighContrast(theme) || reducedMotion(theme)) {
        rippleFade_.set(0.0f);
        return;
    }
    const float from = std::clamp(rippleFade_.get(), 0.0f, 1.0f);
    const anim::Duration fade = durationOf(scaledMs(theme, kRippleReleaseMs));
    host_.animateVisual(anim::tween(rippleProgress_, 1.0f, fade, kEaseOut));
    if (from >= 1.0f) {
        host_.animateVisual(anim::tween(rippleFade_, 0.0f, fade, kEaseOut));
        return;
    }
    // 快速点击时淡入可能还没走完；先把强度补到目标再淡出，否则同一帧的按下与松开看不见波纹。
    const anim::Duration catchUp = durationOf(scaledMs(theme, kRippleFadeInMs));
    host_.animateVisual(anim::keyframes(
        rippleFade_,
        {anim::Keyframe<float>{anim::Duration{}, from},
         anim::Keyframe<float>{catchUp, 1.0f},
         anim::Keyframe<float>{catchUp + fade, 0.0f}},
        anim::Linear));
}

void InteractionFeedback::cancelled(const Theme& theme) {
    rippleActive_ = false;
    if (isHighContrast(theme) || reducedMotion(theme)) {
        rippleFade_.set(0.0f);
        return;
    }
    const anim::Duration ms = durationOf(scaledMs(theme, kRippleCancelMs));
    host_.animateVisual(anim::tween(rippleFade_, 0.0f, ms, kEaseOut));
}

void InteractionFeedback::paintStateLayers(PaintContext& context,
                                           const Theme& theme,
                                           const Shape& shape,
                                           const FeedbackColors& colors) const {
    if (isHighContrast(theme)) {
        if (pressed_) {
            const Color fill = colors.hcPressFill.a > 0.0f ? colors.hcPressFill
                                                           : colors.press.withAlpha(1.0f);
            context.drawShape(shape, SolidBrush{fill});
        } else if (hovered_) {
            const Color borderColor =
                colors.hcBorder.a > 0.0f ? colors.hcBorder : theme.color(ColorRole::Primary);
            context.drawBorder(shape, uniformBorder(borderColor, kStroke));
        }
        return;
    }
    if (const float hover = hover_.get(); hover > 0.0f) {
        context.drawShape(
            shape, SolidBrush{colors.hover.withAlpha(hoverAlpha(theme, colors.solid) * hover)});
    }
    if (const float press = press_.get(); press > 0.0f) {
        context.drawShape(
            shape, SolidBrush{colors.press.withAlpha(pressAlpha(theme, colors.solid) * press)});
    }
}

void InteractionFeedback::paintRipple(PaintContext& context,
                                      const Theme& theme,
                                      const Shape& shape,
                                      const Rect& box,
                                      const FeedbackColors& colors) const {
    if (isHighContrast(theme) || reducedMotion(theme)) {
        return;
    }
    const float fade = std::clamp(rippleFade_.get(), 0.0f, 1.0f);
    if (!(fade > 0.0f) || box.width <= 0.0f || box.height <= 0.0f) {
        return;
    }
    const float progress = std::clamp(rippleProgress_.get(), 0.0f, 1.0f);
    // 起点限制在目标交互区域内；半径覆盖按压点到区域最远点的距离。
    const float originX = std::clamp(rippleOrigin_.x, box.x, box.right());
    const float originY = std::clamp(rippleOrigin_.y, box.y, box.bottom());
    const float dx = (std::max)(originX - box.x, box.right() - originX);
    const float dy = (std::max)(originY - box.y, box.bottom() - originY);
    const float targetRadius = std::sqrt(dx * dx + dy * dy);
    const float radius = targetRadius * progress;
    if (!(radius > 0.0f)) {
        return;
    }
    const Color tint = colors.ripple;
    const float alpha = rippleAlpha(theme, colors.solid) * fade;
    RadialGradientBrush brush;
    brush.center = Point{(originX - box.x) / box.width, (originY - box.y) / box.height};
    brush.radius = Size{radius / box.width, radius / box.height};
    brush.stops = {GradientStop{0.0f, tint.withAlpha(alpha)},
                   GradientStop{kRippleFadeInEnd, tint.withAlpha(alpha)},
                   GradientStop{1.0f, tint.withAlpha(0.0f)}};
    context.drawShape(shape, brush);
}

void InteractionFeedback::paintFocus(PaintContext& context,
                                     const Theme& theme,
                                     const Shape& shape) const {
    const float offset = kFocusGap + kFocusWidth * 0.5f;
    if (isHighContrast(theme)) {
        if (focused_) {
            StrokeStyle ring;
            ring.width = kFocusWidth;
            ring.offset = offset;
            ring.brush = SolidBrush{theme.color(ColorRole::Primary)};
            context.drawShape(shape, Brush::none(), ring);
        }
        return;
    }
    const float glow = std::clamp(focusGlow_.get(), 0.0f, 1.0f);
    if (glow > 0.0f && !reducedMotion(theme)) {
        StrokeStyle halo;
        halo.width = kFocusWidth * 2.0f + kFocusGap;
        halo.offset = offset;
        halo.brush = SolidBrush{theme.color(ColorRole::Primary).withAlpha(kFocusHaloAlpha * glow)};
        context.drawShape(shape, Brush::none(), halo);
    }
    if (focused_) {
        StrokeStyle ring;
        ring.width = kFocusWidth;
        ring.offset = offset;
        ring.brush = SolidBrush{theme.color(ColorRole::Primary)};
        context.drawShape(shape, Brush::none(), ring);
    }
}

} // namespace jewel::style::everyday::detail
