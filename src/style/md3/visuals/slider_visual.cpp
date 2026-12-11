#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <optional>

#include "focus_ring.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 滑杆度量（material-web 的 md-comp-slider v0_192）：轨道 4 DIP、拇指 20 DIP 圆，
// 拇指贴着控件两端时还在界内，因此轨道从半拇指处起算；整行按 44 DIP 的触摸目标撑高。
constexpr float kTrackHeight = 4.0f;
constexpr float kHandleSize = 20.0f;
constexpr float kTouchHeight = 44.0f;
constexpr float kStateLayerSize = 40.0f;

// 状态层强度：md-sys-state 的 hover 8%、focus 12%、pressed 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// 禁用态：已走过的一段与拇指 38% 中性色，整条轨道 12%。
constexpr float kDisabledAlpha = 0.38f;
constexpr float kDisabledTrackAlpha = 0.12f;

// 焦点环沿拇指外扩 4.5 DIP：环的内侧落在拇指外 2 DIP，正好是 MD3 的 focus indicator。
constexpr float kFocusRingOffset = 4.5f;

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// MD3 的滑杆外观：一条圆头轨道（已走过的一段是主色）+ 主色圆拇指 + 状态层 + 焦点环。
//
// 值不做过渡：拇指必须严格跟着指针，任何缓动都会让手感和数值对不上。可动画的只有悬停、
// 按下与焦点这三层。
class Md3SliderVisual final : public SliderVisual {
public:
    explicit Md3SliderVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          press_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    Size measure(const SliderView& view, Size available) override;
    SliderGeometry geometry(const SliderView& view) const override;
    void stateChanged(const SliderView& view) override;
    void paint(PaintContext& context, const SliderView& view) override;

private:
    // 状态层强度：三层取最大值，不叠加。
    float stateLayerOpacity() const;
    Color activeColor(const SliderView& view) const;
    Color inactiveColor(const SliderView& view) const;
    Color handleColor(const SliderView& view) const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    // 焦点环的脉冲进度：与 `focus_` 分开，因为环只做"出现"、失焦直接消失（与按钮一致）。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的状态：只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
};

Size Md3SliderVisual::measure(const SliderView& view, Size available) {
    (void)view;
    // 高度就是一行触摸目标；宽度跟着可用宽度走，没有可用宽度时退化成 0（横向 Row 里需要
    // 显式宽度，与进度条同一个取舍）。
    return Size{std::isfinite(available.width) ? available.width : 0.0f, kTouchHeight};
}

SliderGeometry Md3SliderVisual::geometry(const SliderView& view) const {
    const float centerY = view.bounds.y + view.bounds.height * 0.5f;
    // 两端各让出状态层的一半：拇指走到头时，40 DIP 的蒙层仍然整个落在控件里，不会被
    // 控件（或父级视口）的边界压成半个圆。拇指本身也因此在界内。
    const float inset = kStateLayerSize * 0.5f;
    const float left = view.bounds.x + inset;
    const float width = (std::max)(view.bounds.width - inset * 2.0f, 0.0f);
    const Rect track{left, centerY - kTrackHeight * 0.5f, width, kTrackHeight};
    const float thumbCenterX = left + width * (std::clamp)(view.progress, 0.0f, 1.0f);
    const Rect thumb{thumbCenterX - kHandleSize * 0.5f, centerY - kHandleSize * 0.5f,
                     kHandleSize, kHandleSize};
    return SliderGeometry{track, thumb};
}

float Md3SliderVisual::stateLayerOpacity() const {
    // 三层取最大值而不是相加：按下的同时必然悬停，相加会画出 MD3 里没有的深色。
    return (std::max)({kHoverAlpha * hover_.get(), kFocusAlpha * focus_.get(),
                       kPressAlpha * press_.get()});
}

Color Md3SliderVisual::activeColor(const SliderView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::Primary);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha);
    }
    // 显式背景覆盖就是"已走过的一段"与拇指的颜色（与进度条同一取舍）。
    const Brush overridden = host_.resolveVisualBackground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    return flatOf(theme.brush(style::ColorRole::Primary), fallback);
}

Color Md3SliderVisual::inactiveColor(const SliderView& view) const {
    const Theme& theme = view.theme;
    const Color base = flatOf(theme.brush(style::ColorRole::SecondaryContainer),
                              theme.color(style::ColorRole::SecondaryContainer));
    return view.enabled ? base : base.withAlpha(base.a * kDisabledTrackAlpha);
}

Color Md3SliderVisual::handleColor(const SliderView& view) const {
    return activeColor(view);
}

void Md3SliderVisual::stateChanged(const SliderView& view) {
    // 两组状态各自独立：只有本组真的变了才重起动画。
    if (view.hovered != hovered_ || view.pressed != pressed_) {
        hovered_ = view.hovered;
        pressed_ = view.pressed;
        // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
        const bool normal = !view.hovered && !view.pressed;
        const style::MotionToken token = normal ? style::MotionToken::StandardAccelerate
                                                : style::MotionToken::StandardDecelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(hover_, view.hovered ? 1.0f : 0.0f, motion.duration, motion.easing));
        host_.animateVisual(
            anim::tween(press_, view.pressed ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
    if (view.focused != focused_) {
        focused_ = view.focused;
        const style::MotionToken token = view.focused ? style::MotionToken::StandardDecelerate
                                                      : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(focus_, view.focused ? 1.0f : 0.0f, motion.duration, motion.easing));
        // 焦点环与按钮同一套：只做"出现"，失焦直接消失。
        if (view.focused) {
            host_.animateVisual(focusRingPulse(view.theme, focusRing_));
        } else {
            host_.animateVisual(focusRingHide(focusRing_));
        }
    }
}

void Md3SliderVisual::paint(PaintContext& context, const SliderView& view) {
    const SliderGeometry shape = geometry(view);
    if (shape.track.isEmpty() && shape.thumb.isEmpty()) {
        return;
    }
    const Theme& theme = view.theme;
    const CornerRadii pill = CornerRadii::uniform(kTrackHeight * 0.5f);
    const CornerSmoothing smoothing = host_.resolveVisualSmoothing(CornerSmoothing{});
    const float centerX = shape.thumb.x + shape.thumb.width * 0.5f;
    const float centerY = shape.thumb.y + shape.thumb.height * 0.5f;

    // 状态层压在拇指下面：40 DIP 的圆，颜色取主色。
    if (view.enabled) {
        const float layer = stateLayerOpacity();
        if (layer > 0.0f) {
            const float radius = kStateLayerSize * 0.5f;
            const Shape halo = rectShape(
                Rect{centerX - radius, centerY - radius, kStateLayerSize, kStateLayerSize},
                CornerRadii::uniform(radius), CornerSmoothing{});
            context.drawShape(halo, SolidBrush{activeColor(view).withAlpha(layer)});
        }
    }
    // 整条轨道（未走过的一段），再盖上已走过的一段；拇指走到头时后者与前者等长。
    context.drawShape(rectShape(shape.track, pill, smoothing), SolidBrush{inactiveColor(view)});
    const float activeWidth = (std::max)(centerX - shape.track.x, 0.0f);
    if (activeWidth > 0.0f) {
        context.drawShape(rectShape(Rect{shape.track.x, shape.track.y, activeWidth,
                                        shape.track.height},
                                    pill, smoothing),
                          SolidBrush{activeColor(view)});
    }
    // 拇指：实心圆。
    context.drawShape(rectShape(shape.thumb, CornerRadii::uniform(kHandleSize * 0.5f), smoothing),
                      SolidBrush{handleColor(view)});
    // MD3 焦点环：环跟随拇指那一条轮廓（与按钮、开关同一份实现）。
    paintFocusRing(context, theme, rectShape(shape.thumb, CornerRadii::uniform(kHandleSize * 0.5f),
                                             smoothing),
                   kFocusRingOffset, focusRing_.get());
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<SliderVisual> createSliderVisual(VisualHost& host) {
    return std::make_unique<md3::Md3SliderVisual>(host);
}

} // namespace jewel::style
