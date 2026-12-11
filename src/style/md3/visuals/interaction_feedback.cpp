#include "interaction_feedback.hpp"

#include <jewel/animation/easing.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "focus_ring.hpp"

namespace jewel::style::md3 {
namespace {

// 状态层强度取自 `md.sys.state`：悬停 0.08、焦点 0.12、按下 0.12。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// 水波纹（Material Web `ripple`）：按压 450 ms 涨满、淡入 105 ms、淡出 375 ms，
// 起始半径取长边的 20%，实色到半径的 65%、再往外淡到透明。
constexpr std::chrono::milliseconds kRippleGrow{450};
constexpr std::chrono::milliseconds kRippleFadeIn{105};
constexpr std::chrono::milliseconds kRippleFadeOut{375};
// 松开时先把波纹补到满强度再淡出：点得快的时候淡入还没走完，直接把当前强度淡下去
// 等于没画。Material 的 ripple 用 `MINIMUM_PRESS_MS` 保证同一件事。
constexpr std::chrono::milliseconds kRippleCatchUp{80};
constexpr float kRippleInitialScale = 0.2f;
constexpr float kRipplePadding = 10.0f;
// 实色与软边的分界：中心到 65% 是实色，往外淡到透明。
constexpr float kRippleSolidStop = 0.65f;

// 水波纹的渐变载体是容器本身，所以成长的曲线必须是线性的：标准减速曲线会在头 100 ms
// 就把容器涂满，看到的效果和整块蒙版没有区别。
constexpr anim::Easing kRippleGrowthEasing = anim::Linear;

} // namespace

InteractionFeedback::InteractionFeedback(VisualHost& host)
    : host_(host),
      hover_(host.createAnimatedValue(0.0f)),
      press_(host.createAnimatedValue(0.0f)),
      focus_(host.createAnimatedValue(0.0f)),
      rippleProgress_(host.createAnimatedValue(0.0f)),
      rippleFade_(host.createAnimatedValue(0.0f)),
      focusRing_(host.createAnimatedValue(0.0f)) {}

void InteractionFeedback::stateChanged(const Theme& theme,
                                       bool hovered,
                                       bool pressed,
                                       bool focused) {
    // 两组状态各自独立：只有本组真的变了才重起动画，另一组正在跑的过渡不受影响。
    if (hovered != hovered_ || pressed != pressed_) {
        hovered_ = hovered;
        pressed_ = pressed;
        // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
        const bool normal = !hovered && !pressed;
        const style::MotionToken token = normal ? style::MotionToken::StandardAccelerate
                                                : style::MotionToken::StandardDecelerate;
        const detail::AnimMotion motion = detail::motionOf(theme, token);
        host_.animateVisual(
            anim::tween(hover_, hovered ? 1.0f : 0.0f, motion.duration, motion.easing));
        host_.animateVisual(
            anim::tween(press_, pressed ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
    if (focused != focused_) {
        focused_ = focused;
        const style::MotionToken token = focused ? style::MotionToken::StandardDecelerate
                                                 : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(theme, token);
        host_.animateVisual(anim::tween(focus_, focused ? 1.0f : 0.0f, motion.duration,
                                        motion.easing));
        // 焦点环只做"出现"：涨到 8 DIP 再回落到 3 DIP 并停在那里。失焦直接消失，
        // 与 `md-focus-ring` 一致（它也只有 grow/shrink 两条关键帧）。
        if (focused) {
            host_.animateVisual(focusRingPulse(theme, focusRing_));
        } else {
            host_.animateVisual(focusRingHide(focusRing_));
        }
    }
}

void InteractionFeedback::pressed(Point position) {
    rippleOrigin_ = position;
    rippleProgress_.set(0.0f);
    rippleFade_.set(0.0f);
    host_.animateVisual(anim::tween(rippleProgress_, 1.0f,
                                    std::chrono::duration_cast<anim::Duration>(kRippleGrow),
                                    kRippleGrowthEasing));
    host_.animateVisual(anim::tween(rippleFade_, 1.0f,
                                    std::chrono::duration_cast<anim::Duration>(kRippleFadeIn),
                                    anim::Linear));
}

void InteractionFeedback::released() {
    // 点得快的时候淡入还没走完，甚至同一帧里就按下又松开了：先补到完全不透明再按
    // 375 ms 淡出，否则"点一下"出来的只是几个百分点。
    const float from = std::clamp(rippleFade_.get(), 0.0f, 1.0f);
    const anim::Duration hold = std::chrono::duration_cast<anim::Duration>(kRippleCatchUp);
    const anim::Duration end =
        std::chrono::duration_cast<anim::Duration>(kRippleCatchUp + kRippleFadeOut);
    host_.animateVisual(anim::keyframes(rippleFade_,
                                        {anim::Keyframe<float>{anim::Duration{}, from},
                                         anim::Keyframe<float>{hold, 1.0f},
                                         anim::Keyframe<float>{end, 0.0f}},
                                        anim::Linear));
}

void InteractionFeedback::paintStateLayers(PaintContext& context,
                                           const Shape& bounds,
                                           const Color& tint) const {
    // 悬停用整块 8% 蒙版（MD3 的 hover state layer）；按下交给水波纹，不再有整块蒙版
    // ——那是 M2 的做法。焦点也用状态层（12%）。
    const auto mask = [&context, &bounds, &tint](float progress, float alpha) {
        if (progress > 0.0f) {
            context.drawShape(bounds, SolidBrush{tint.withAlpha(alpha * progress)});
        }
    };
    mask(hover_.get(), kHoverAlpha);
    mask(focus_.get(), kFocusAlpha);
}

void InteractionFeedback::paintRipple(PaintContext& context,
                                      const Shape& bounds,
                                      const Rect& box,
                                      const Color& tint) const {
    const float fade = std::clamp(rippleFade_.get(), 0.0f, 1.0f);
    if (!(fade > 0.0f)) {
        return;
    }
    if (box.width <= 0.0f || box.height <= 0.0f) {
        return;
    }
    // 起始半径按长边的 20%，终点让实色边正好圈住整个容器：整段动画里都能看到一条明确
    // 的边界在扩散。终点取"中心到角"的一半对角线除以实色占比，软边因此恰好落在容器外沿
    // 之外一点点。
    const float halfDiagonal = std::sqrt(box.width * box.width + box.height * box.height) * 0.5f;
    const float initial = (std::max)(box.width, box.height) * kRippleInitialScale;
    const float target = halfDiagonal / kRippleSolidStop + kRipplePadding;
    const float progress = std::clamp(rippleProgress_.get(), 0.0f, 1.0f);
    // 圆心同时向容器中心收：起点是按压点，终点是正中，半径同步长大。
    // `rippleOrigin_` 是控件本地坐标（指针事件给的），而 `box` 可以是控件里的一块子区域
    // （分段按钮的某一段）：先换到 `box` 自己的坐标系，圆心才真的落在按点上。
    const Point origin{rippleOrigin_.x - box.x, rippleOrigin_.y - box.y};
    const float centreX = origin.x + (box.width * 0.5f - origin.x) * progress;
    const float centreY = origin.y + (box.height * 0.5f - origin.y) * progress;
    const float radius = initial + (target - initial) * progress;
    if (radius <= 0.0f) {
        return;
    }
    // 载体直接用容器本身：径向渐变的软边被容器轮廓裁掉，不必再套一层裁剪，
    // 也不会有半透明的水波纹漏到控件外面。相对半径按两轴分别归一化，圆才是圆。
    RadialGradientBrush brush;
    brush.center = Point{centreX / box.width, centreY / box.height};
    brush.radius = Size{radius / box.width, radius / box.height};
    brush.stops = {GradientStop{0.0f, tint.withAlpha(kPressAlpha * fade)},
                   GradientStop{kRippleSolidStop, tint.withAlpha(kPressAlpha * fade)},
                   GradientStop{1.0f, tint.withAlpha(0.0f)}};
    context.drawShape(bounds, brush);
}

void InteractionFeedback::paintFocus(PaintContext& context,
                                     const Theme& theme,
                                     const Shape& bounds,
                                     float offset) const {
    paintFocusRing(context, theme, bounds, offset, focusRing_.get());
}

} // namespace jewel::style::md3
