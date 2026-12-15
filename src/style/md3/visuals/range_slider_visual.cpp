#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

#include "focus_ring.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 范围滑杆与单值滑杆共用同一组度量（material-web 的 md-comp-slider v0_192）：
// 轨道 4 DIP、拇指 20 DIP 圆，拇指贴到控件两端时还在界内，因此轨道从半状态层处起算；
// 整行按 44 DIP 的触摸目标撑高。
constexpr float kTrackHeight = 4.0f;
constexpr float kHandleSize = 20.0f;
constexpr float kTouchHeight = 44.0f;
constexpr float kStateLayerSize = 40.0f;

// 状态层强度：md-sys-state 的 hover 8%、focus 12%、pressed 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// 禁用态：选中的一段与两个拇指 38% 中性色，整条轨道 12%。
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

// MD3 的范围滑杆外观：一条圆头轨道（两拇指之间是主色）+ 两个主色圆拇指 + 各自的状态层
// + 沿活动拇指的焦点环。
//
// 值不做过渡：拇指必须严格跟着指针，任何缓动都会让手感和数值对不上。可动画的只有每个
// 拇指的悬停/按下/焦点状态层与焦点环。
class Md3RangeSliderVisual final : public RangeSliderVisual {
public:
    explicit Md3RangeSliderVisual(VisualHost& host)
        : host_(host),
          hoverLow_(host.createAnimatedValue(0.0f)),
          hoverHigh_(host.createAnimatedValue(0.0f)),
          pressLow_(host.createAnimatedValue(0.0f)),
          pressHigh_(host.createAnimatedValue(0.0f)),
          focusLow_(host.createAnimatedValue(0.0f)),
          focusHigh_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    Size measure(const RangeSliderView& view, Size available) override;
    RangeSliderGeometry geometry(const RangeSliderView& view) const override;
    void stateChanged(const RangeSliderView& view) override;
    void paint(PaintContext& context, const RangeSliderView& view) override;

private:
    // 一个拇指的悬停/按下过渡：与单值滑杆同一条规则，只在本组真的变了才重起。
    void animateHoverPress(const RangeSliderView& view,
                           anim::AnimatedValue<float>& hover,
                           anim::AnimatedValue<float>& press,
                           bool& hoveredState,
                           bool& pressedState,
                           bool hovered,
                           bool pressed);
    // 焦点状态层：只在焦点落在本拇指上时亮（活动拇指切换时旧拇指淡出、新拇指淡入）。
    void animateFocus(const RangeSliderView& view,
                      anim::AnimatedValue<float>& focus,
                      bool& focusedState,
                      bool focused);
    Color activeColor(const RangeSliderView& view) const;
    Color inactiveColor(const RangeSliderView& view) const;

    VisualHost& host_;
    anim::AnimatedValue<float> hoverLow_;
    anim::AnimatedValue<float> hoverHigh_;
    anim::AnimatedValue<float> pressLow_;
    anim::AnimatedValue<float> pressHigh_;
    anim::AnimatedValue<float> focusLow_;
    anim::AnimatedValue<float> focusHigh_;
    // 焦点环的脉冲进度：与焦点状态层分开，因为环只做"出现"、失焦直接消失（与按钮一致）。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的每拇指状态：只在本组真的变了时才重起动画。
    bool hoveredLow_ = false;
    bool pressedLow_ = false;
    bool focusedLow_ = false;
    bool hoveredHigh_ = false;
    bool pressedHigh_ = false;
    bool focusedHigh_ = false;
    bool ringFocused_ = false;
};

Size Md3RangeSliderVisual::measure(const RangeSliderView& view, Size available) {
    (void)view;
    // 高度就是一行触摸目标；宽度跟着可用宽度走，没有可用宽度时退化成 0（横向 Row 里需要
    // 显式宽度，与单值滑杆同一个取舍）。
    return Size{std::isfinite(available.width) ? available.width : 0.0f, kTouchHeight};
}

RangeSliderGeometry Md3RangeSliderVisual::geometry(const RangeSliderView& view) const {
    const float centerY = view.bounds.y + view.bounds.height * 0.5f;
    // 两端各让出状态层的一半：拇指走到头时，40 DIP 的蒙层仍然整个落在控件里，不会被
    // 控件（或父级视口）的边界压成半个圆。拇指本身也因此在界内。
    const float inset = kStateLayerSize * 0.5f;
    const float left = view.bounds.x + inset;
    const float width = (std::max)(view.bounds.width - inset * 2.0f, 0.0f);
    const Rect track{left, centerY - kTrackHeight * 0.5f, width, kTrackHeight};
    const float lowRatio = (std::clamp)(view.lowProgress, 0.0f, 1.0f);
    const float highRatio = (std::clamp)(view.highProgress, 0.0f, 1.0f);
    const float lowCenter = left + width * lowRatio;
    const float highCenter = left + width * highRatio;
    const float half = kHandleSize * 0.5f;
    return RangeSliderGeometry{
        track,
        Rect{lowCenter - half, centerY - half, kHandleSize, kHandleSize},
        Rect{highCenter - half, centerY - half, kHandleSize, kHandleSize},
    };
}

void Md3RangeSliderVisual::animateHoverPress(const RangeSliderView& view,
                                             anim::AnimatedValue<float>& hover,
                                             anim::AnimatedValue<float>& press,
                                             bool& hoveredState,
                                             bool& pressedState,
                                             bool hovered,
                                             bool pressed) {
    if (hovered == hoveredState && pressed == pressedState) {
        return;
    }
    hoveredState = hovered;
    pressedState = pressed;
    // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
    const bool normal = !hovered && !pressed;
    const style::MotionToken token = normal ? style::MotionToken::StandardAccelerate
                                            : style::MotionToken::StandardDecelerate;
    const detail::AnimMotion animation = detail::motionOf(view.theme, token);
    host_.animateVisual(
        anim::tween(hover, hovered ? 1.0f : 0.0f, animation.duration, animation.easing));
    host_.animateVisual(
        anim::tween(press, pressed ? 1.0f : 0.0f, animation.duration, animation.easing));
}

void Md3RangeSliderVisual::animateFocus(const RangeSliderView& view,
                                        anim::AnimatedValue<float>& focus,
                                        bool& focusedState,
                                        bool focused) {
    if (focused == focusedState) {
        return;
    }
    focusedState = focused;
    const style::MotionToken token = focused ? style::MotionToken::StandardDecelerate
                                             : style::MotionToken::StandardAccelerate;
    const detail::AnimMotion animation = detail::motionOf(view.theme, token);
    host_.animateVisual(
        anim::tween(focus, focused ? 1.0f : 0.0f, animation.duration, animation.easing));
}

void Md3RangeSliderVisual::stateChanged(const RangeSliderView& view) {
    const bool lowHovered = view.hoveredThumb == RangeSliderView::kLowThumb;
    const bool lowPressed = view.pressedThumb == RangeSliderView::kLowThumb;
    const bool highHovered = view.hoveredThumb == RangeSliderView::kHighThumb;
    const bool highPressed = view.pressedThumb == RangeSliderView::kHighThumb;
    const bool lowFocused = view.focused && view.activeThumb == RangeSliderView::kLowThumb;
    const bool highFocused = view.focused && view.activeThumb == RangeSliderView::kHighThumb;
    animateHoverPress(view, hoverLow_, pressLow_, hoveredLow_, pressedLow_, lowHovered,
                      lowPressed);
    animateHoverPress(view, hoverHigh_, pressHigh_, hoveredHigh_, pressedHigh_, highHovered,
                      highPressed);
    animateFocus(view, focusLow_, focusedLow_, lowFocused);
    animateFocus(view, focusHigh_, focusedHigh_, highFocused);
    if (view.focused != ringFocused_) {
        ringFocused_ = view.focused;
        // 焦点环与按钮同一套：只做"出现"，失焦直接消失。
        if (view.focused) {
            host_.animateVisual(focusRingPulse(view.theme, focusRing_));
        } else {
            host_.animateVisual(focusRingHide(focusRing_));
        }
    }
}

Color Md3RangeSliderVisual::activeColor(const RangeSliderView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::Primary);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha);
    }
    // 显式背景覆盖就是"选中一段"与拇指的颜色（与单值滑杆同一取舍）。
    const Brush overridden = host_.resolveVisualBackground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    return flatOf(theme.brush(style::ColorRole::Primary), fallback);
}

Color Md3RangeSliderVisual::inactiveColor(const RangeSliderView& view) const {
    const Theme& theme = view.theme;
    const Color base = flatOf(theme.brush(style::ColorRole::SecondaryContainer),
                              theme.color(style::ColorRole::SecondaryContainer));
    return view.enabled ? base : base.withAlpha(base.a * kDisabledTrackAlpha);
}

void Md3RangeSliderVisual::paint(PaintContext& context, const RangeSliderView& view) {
    const RangeSliderGeometry shape = geometry(view);
    if (shape.track.isEmpty() && shape.lowThumb.isEmpty() && shape.highThumb.isEmpty()) {
        return;
    }
    const Theme& theme = view.theme;
    const CornerRadii pill = CornerRadii::uniform(kTrackHeight * 0.5f);
    const CornerRadii handleCorners = CornerRadii::uniform(kHandleSize * 0.5f);
    const CornerSmoothing smoothing = host_.resolveVisualSmoothing(CornerSmoothing{});
    const float lowX = shape.lowThumb.x + shape.lowThumb.width * 0.5f;
    const float highX = shape.highThumb.x + shape.highThumb.width * 0.5f;
    const float centerY = shape.lowThumb.y + shape.lowThumb.height * 0.5f;

    // 状态层压在轨道下面：每个拇指一个 40 DIP 的圆，颜色取主色；两个拇指重合时合成一个
    // 取较强者，避免半透明圆叠两次。
    if (view.enabled) {
        const float lowLayer = (std::max)({kHoverAlpha * hoverLow_.get(),
                                           kFocusAlpha * focusLow_.get(),
                                           kPressAlpha * pressLow_.get()});
        const float highLayer = (std::max)({kHoverAlpha * hoverHigh_.get(),
                                            kFocusAlpha * focusHigh_.get(),
                                            kPressAlpha * pressHigh_.get()});
        const float radius = kStateLayerSize * 0.5f;
        const Color tint = activeColor(view);
        const auto drawHalo = [&context, &tint, radius, centerY, &smoothing](float centerX,
                                                                             float alpha) {
            if (!(alpha > 0.0f)) {
                return;
            }
            const Shape halo = rectShape(
                Rect{centerX - radius, centerY - radius, kStateLayerSize, kStateLayerSize},
                CornerRadii::uniform(radius), smoothing);
            context.drawShape(halo, SolidBrush{tint.withAlpha(alpha)});
        };
        if (std::abs(lowX - highX) < 0.001f) {
            drawHalo(lowX, (std::max)(lowLayer, highLayer));
        } else {
            drawHalo(lowX, lowLayer);
            drawHalo(highX, highLayer);
        }
    }
    // 整条轨道（未选中的部分），再盖上两拇指之间选中的一段。
    context.drawShape(rectShape(shape.track, pill, smoothing), SolidBrush{inactiveColor(view)});
    const float activeWidth = (std::max)(highX - lowX, 0.0f);
    if (activeWidth > 0.0f) {
        context.drawShape(rectShape(Rect{lowX, shape.track.y, activeWidth, shape.track.height},
                                    pill, smoothing),
                          SolidBrush{activeColor(view)});
    }
    // 两个拇指：实心圆，先下界后上界（重合时上界画在上面）。
    const Shape lowShape = rectShape(shape.lowThumb, handleCorners, smoothing);
    const Shape highShape = rectShape(shape.highThumb, handleCorners, smoothing);
    const Color handle = activeColor(view);
    context.drawShape(lowShape, SolidBrush{handle});
    context.drawShape(highShape, SolidBrush{handle});
    // MD3 焦点环：环跟随活动拇指那一条轮廓（与按钮、开关同一份实现）。
    const Shape& activeShape =
        view.activeThumb == RangeSliderView::kHighThumb ? highShape : lowShape;
    paintFocusRing(context, theme, activeShape, kFocusRingOffset, focusRing_.get());
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<RangeSliderVisual> createRangeSliderVisual(VisualHost& host) {
    return std::make_unique<md3::Md3RangeSliderVisual>(host);
}

} // namespace jewel::style
