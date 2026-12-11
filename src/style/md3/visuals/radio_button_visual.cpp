#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <optional>

#include "focus_ring.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 单选按钮度量（material-web 的 md-comp-radio v0_192）：圆圈 20 DIP、轮廓 2 DIP、
// 选中圆点 10 DIP；标签与圆圈之间留 8 DIP；状态层是 40 DIP 的圆，因此整行按 48 DIP 的
// 触摸目标撑高，与复选框、开关保持一致的无障碍下限。
constexpr float kCircleSize = 20.0f;
constexpr float kOutlineWidth = 2.0f;
constexpr float kDotSize = 10.0f;
constexpr float kStateLayerSize = 40.0f;
constexpr float kTouchHeight = 48.0f;
constexpr float kLabelGap = 8.0f;

// 状态层强度：md-sys-state 的 hover 8%、focus 12%、pressed 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// 禁用态：轮廓与圆点都是 38% 中性色，文字 38%（MD3 的 disabled 规格）。
constexpr float kDisabledAlpha = 0.38f;
constexpr float kDisabledLabelAlpha = 0.38f;

// 焦点环沿圆圈外扩 3.5 DIP（与复选框、按钮同一个取舍）：带宽落在整设备像素上，
// 也不会被 40 DIP 的状态层圆盖住。
constexpr float kFocusRingOffset = 3.5f;

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// MD3 的单选按钮外观：圆圈 + 选中圆点 + 状态层圆 + 焦点环 + 标签。
//
// 选中是"圆点从圆心长出来 + 轮廓从 on-surface-variant 换成 primary"，两者共用一条进度，
// 因此来回切换都不会出现圆点还在、轮廓已经变回去的半截状态。悬停/焦点/按下各自独立推进，
// 三组状态可以同时成立、互不打断。
class Md3RadioButtonVisual final : public RadioButtonVisual {
public:
    explicit Md3RadioButtonVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          press_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          selected_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    TextStyle labelStyle(const RadioButtonView& view) const override;
    float leadingWidth(const RadioButtonView& view) const override;
    Size measure(const RadioButtonView& view, Size available, Size labelSize) override;
    Shape surface(const RadioButtonView& view) const override;
    void stateChanged(const RadioButtonView& view) override;
    void paint(PaintContext& context,
               const RadioButtonView& view,
               const TextLayout& label) override;

private:
    // 圆圈矩形：竖直居中，左边贴住状态层圆的内侧。
    Rect circleRect(const RadioButtonView& view) const;
    // 圆圈形状，也是焦点环跟随的轮廓。
    Shape circleShape(const RadioButtonView& view) const;
    // 状态层圆的圆心。
    Point stateLayerCenter(const RadioButtonView& view) const;
    // 状态层强度：三层取最大值，不叠加。
    float stateLayerOpacity() const;
    // 轮廓色与圆点色。
    Color outlineColor(const RadioButtonView& view, float progress) const;
    Color dotColor(const RadioButtonView& view) const;
    Color labelColor(const RadioButtonView& view) const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    anim::AnimatedValue<float> selected_;
    // 焦点环的脉冲进度：与 `focus_` 分开，因为环只做"出现"、失焦直接消失（与按钮一致）。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的状态：三组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
    bool selectedState_ = false;
};

TextStyle Md3RadioButtonVisual::labelStyle(const RadioButtonView& view) const {
    // 标签是 MD3 的 body-large；字体与行高来自排版 token，颜色取 on-surface（显式前景覆盖优先）。
    const style::TypeStyle& token = view.theme.typography(style::TypeScale::BodyLarge);
    TextStyle result;
    result.font = host_.resolveVisualFont(token.font);
    result.lineHeight = token.lineHeight;
    result.letterSpacing = token.letterSpacing;
    result.foreground = host_.resolveVisualForeground(view.theme.brush(style::ColorRole::OnSurface));
    return result;
}

float Md3RadioButtonVisual::leadingWidth(const RadioButtonView& view) const {
    (void)view;
    // 状态层圆比圆圈宽，整行从圆的左边缘起算，标签再往后让出一个间隙。
    return kStateLayerSize + kLabelGap;
}

Size Md3RadioButtonVisual::measure(const RadioButtonView& view, Size available, Size labelSize) {
    (void)view;
    (void)available;
    return Size{leadingWidth(view) + labelSize.width,
                (std::max)(kTouchHeight, labelSize.height)};
}

Shape Md3RadioButtonVisual::surface(const RadioButtonView& view) const {
    // 整行都可点：标签也是单选按钮的一部分（与 WPF / MD3 一致）。
    return rectShape(view.bounds, CornerRadii{});
}

Rect Md3RadioButtonVisual::circleRect(const RadioButtonView& view) const {
    // 竖直居中，水平方向让状态层圆贴着控件左边缘。
    const float x = (kStateLayerSize - kCircleSize) * 0.5f;
    return Rect{x, (view.bounds.height - kCircleSize) * 0.5f, kCircleSize, kCircleSize};
}

Shape Md3RadioButtonVisual::circleShape(const RadioButtonView& view) const {
    const Rect circle = circleRect(view);
    return rectShape(circle, CornerRadii::uniform(kCircleSize * 0.5f),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Point Md3RadioButtonVisual::stateLayerCenter(const RadioButtonView& view) const {
    return Point{kStateLayerSize * 0.5f, view.bounds.height * 0.5f};
}

float Md3RadioButtonVisual::stateLayerOpacity() const {
    // 三层取最大值而不是相加：按下的同时必然悬停，相加会画出 MD3 里没有的深色。
    return (std::max)({kHoverAlpha * hover_.get(), kFocusAlpha * focus_.get(),
                       kPressAlpha * press_.get()});
}

Color Md3RadioButtonVisual::outlineColor(const RadioButtonView& view, float progress) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha);
    }
    // 显式前景覆盖就是轮廓与圆点的颜色，交互时不再改色（与复选框的背景覆盖同一取舍）。
    const Brush overridden = host_.resolveVisualForeground(Brush::none());
    const Color active = overridden.isNone() ? flatOf(theme.brush(style::ColorRole::Primary), fallback)
                                             : flatOf(overridden, fallback);
    const Color idle = flatOf(theme.brush(style::ColorRole::OnSurfaceVariant), fallback);
    return anim::Lerp<Color>{}(idle, active, progress);
}

Color Md3RadioButtonVisual::dotColor(const RadioButtonView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha);
    }
    const Brush overridden = host_.resolveVisualForeground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    return flatOf(theme.brush(style::ColorRole::Primary), fallback);
}

Color Md3RadioButtonVisual::labelColor(const RadioButtonView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color base =
        flatOf(host_.resolveVisualForeground(theme.brush(style::ColorRole::OnSurface)), fallback);
    return view.enabled ? base : base.withAlpha(kDisabledLabelAlpha);
}

void Md3RadioButtonVisual::stateChanged(const RadioButtonView& view) {
    // 三组状态各自独立：只有本组真的变了才重起动画。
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
    if (view.checked != selectedState_) {
        selectedState_ = view.checked;
        // 选中是"圆点长出来 + 轮廓换色"，两个方向都用标准减速，手感对称。
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, style::MotionToken::StandardDecelerate);
        host_.animateVisual(
            anim::tween(selected_, view.checked ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
}

void Md3RadioButtonVisual::paint(PaintContext& context,
                                 const RadioButtonView& view,
                                 const TextLayout& label) {
    const Theme& theme = view.theme;
    const Shape circle = circleShape(view);
    const float progress = selected_.get();

    // 状态层压在圆圈下面：40 DIP 的圆，颜色按选中状态取 on-surface / primary。
    if (view.enabled) {
        const float layer = stateLayerOpacity();
        if (layer > 0.0f) {
            const Point center = stateLayerCenter(view);
            const float radius = kStateLayerSize * 0.5f;
            const Shape halo = rectShape(
                Rect{center.x - radius, center.y - radius, kStateLayerSize, kStateLayerSize},
                CornerRadii::uniform(radius), CornerSmoothing{});
            const Color color = anim::Lerp<Color>{}(theme.color(style::ColorRole::OnSurface),
                                                    theme.color(style::ColorRole::Primary), progress);
            context.drawShape(halo, SolidBrush{color.withAlpha(layer)});
        }
    }
    // 轮廓：未选中是 on-surface-variant，选中换成 primary 主色。
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        EdgeStroke& target = outline.edge(edge);
        target.width = kOutlineWidth;
        target.brush = SolidBrush{outlineColor(view, progress)};
    }
    const BorderStyle border = host_.resolveVisualBorder(outline);
    if (!border.isEmpty()) {
        context.drawBorder(circle, border);
    }
    // MD3 焦点环：环跟随圆圈那一条轮廓（与按钮、开关同一份实现）。
    paintFocusRing(context, theme, circle, kFocusRingOffset, focusRing_.get());

    // 圆点：从圆心按进度长到 10 DIP。进度接近 0 时半径也接近 0，画出来只会是一条噪点，
    // 因此直接跳过（淡入的观感由轮廓换色承担）。
    const float radius = kDotSize * 0.5f * progress;
    if (radius > 0.05f) {
        const Point center = stateLayerCenter(view);
        const Shape dot = rectShape(Rect{center.x - radius, center.y - radius, radius * 2.0f,
                                        radius * 2.0f},
                                    CornerRadii::uniform(radius), host_.resolveVisualSmoothing(
                                                                      CornerSmoothing{}));
        context.drawShape(dot, SolidBrush{dotColor(view)});
    }

    // 标签：竖直居中排在状态层圆之后；颜色按可用状态压暗，字号与字体由 `labelStyle()` 决定。
    if (label.width() > 0.0f) {
        const float labelX = leadingWidth(view);
        const float labelY = (view.bounds.height - label.height()) * 0.5f;
        context.drawText(label, Point{labelX, labelY}, SolidBrush{labelColor(view)});
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<RadioButtonVisual> createRadioButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3RadioButtonVisual>(host);
}

} // namespace jewel::style
