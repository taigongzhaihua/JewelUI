#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <optional>

#include "focus_ring.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 复选框度量（material-web 的 md-comp-checkbox v0_192）：方框 18×18、圆角 2 DIP、
// 轮廓 2 DIP；标签与方框之间留 8 DIP；状态层是 40 DIP 的圆，因此整行按 48 DIP 的触摸目标
// 撑高，与开关保持一致的无障碍下限。
constexpr float kBoxSize = 18.0f;
constexpr float kBoxCorner = 2.0f;
constexpr float kOutlineWidth = 2.0f;
constexpr float kStateLayerSize = 40.0f;
constexpr float kTouchHeight = 48.0f;
constexpr float kLabelGap = 8.0f;

// 状态层强度：md-sys-state 的 hover 8%、focus 12%、pressed 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// 禁用态：方框轮廓 38% 中性色、填充 12%，文字 38%（MD3 的 disabled 规格）。
constexpr float kDisabledOutlineAlpha = 0.38f;
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledLabelAlpha = 0.38f;

// 对勾的笔画：在 18 DIP 方框里从 (4.5, 9.2) 折到 (7.6, 12.3) 再到 (13.6, 6.3)，
// 2 DIP 宽、圆头圆角；横杠是 10×2 的圆角条。
constexpr float kCheckWidth = 2.0f;
constexpr float kDashWidth = 10.0f;
constexpr float kDashThickness = 2.0f;

// 焦点环沿方框外扩 3.5 DIP（与按钮、开关同一个取舍）：带宽落在整设备像素上，
// 也不会被 40 DIP 的状态层圆盖住。
constexpr float kFocusRingOffset = 3.5f;

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// 按比例缩放颜色自身的不透明度：过渡只调强度，不替换端点色的透明度。
Color withFactor(Color color, float factor) {
    return color.withAlpha(color.a * factor);
}

// MD3 的复选框外观：方框 + 勾选标记 + 状态层圆 + 焦点环 + 标签。
//
// 勾选是"填满方框并画出标记"，悬停/焦点/按下各自独立推进，因此三组状态可以同时成立、
// 互不打断。不确定态没有自己的过渡：它复用"填满"，只是把对勾换成横杠。
class Md3CheckBoxVisual final : public CheckBoxVisual {
public:
    explicit Md3CheckBoxVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          press_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          fill_(host.createAnimatedValue(0.0f)),
          dash_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    TextStyle labelStyle(const CheckBoxView& view) const override;
    float leadingWidth(const CheckBoxView& view) const override;
    Size measure(const CheckBoxView& view, Size available, Size labelSize) override;
    Shape surface(const CheckBoxView& view) const override;
    void stateChanged(const CheckBoxView& view) override;
    void paint(PaintContext& context,
               const CheckBoxView& view,
               const TextLayout& label) override;

private:
    // 方框矩形：竖直居中，左边贴住状态层圆的内侧。
    Rect boxRect(const CheckBoxView& view) const;
    Shape boxShape(const CheckBoxView& view) const;
    // 状态层圆的圆心。
    Point stateLayerCenter(const CheckBoxView& view) const;
    // 状态层强度：三层取最大值，不叠加。
    float stateLayerOpacity() const;
    // 对勾路径与横杠，都已放在方框的本地坐标里。
    Shape checkShape(const CheckBoxView& view) const;
    Rect dashRect(const CheckBoxView& view) const;
    // 方框的填充色与轮廓色。
    Color containerColor(const CheckBoxView& view) const;
    Color outlineColor(const CheckBoxView& view) const;
    // 标记与标签的颜色。
    Color markColor(const CheckBoxView& view) const;
    Color labelColor(const CheckBoxView& view) const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在绘制时被读。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    anim::AnimatedValue<float> fill_;
    anim::AnimatedValue<float> dash_;
    // 焦点环的脉冲进度：与 `focus_` 分开，因为环只做"出现"、失焦直接消失（与按钮一致）。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的状态：三组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
    bool filled_ = false;
    bool indeterminate_ = false;
};

TextStyle Md3CheckBoxVisual::labelStyle(const CheckBoxView& view) const {
    // 标签是 MD3 的 body-large；字体与行高来自排版 token，颜色取 on-surface（显式前景覆盖优先）。
    const style::TypeStyle& token = view.theme.typography(style::TypeScale::BodyLarge);
    TextStyle result;
    result.font = host_.resolveVisualFont(token.font);
    result.lineHeight = token.lineHeight;
    result.letterSpacing = token.letterSpacing;
    result.foreground = host_.resolveVisualForeground(view.theme.brush(style::ColorRole::OnSurface));
    return result;
}

float Md3CheckBoxVisual::leadingWidth(const CheckBoxView& view) const {
    (void)view;
    // 状态层圆比方框宽，整行从圆的左边缘起算，标签再往后让出一个间隙。
    return kStateLayerSize + kLabelGap;
}

Size Md3CheckBoxVisual::measure(const CheckBoxView& view, Size available, Size labelSize) {
    (void)view;
    (void)available;
    return Size{leadingWidth(view) + labelSize.width,
                (std::max)(kTouchHeight, labelSize.height)};
}

Shape Md3CheckBoxVisual::surface(const CheckBoxView& view) const {
    // 整行都可点：标签也是开关的一部分（与 WPF / MD3 一致）。
    return rectShape(view.bounds, CornerRadii{});
}

Rect Md3CheckBoxVisual::boxRect(const CheckBoxView& view) const {
    // 竖直居中，水平方向让状态层圆贴着控件左边缘。
    const float x = (kStateLayerSize - kBoxSize) * 0.5f;
    return Rect{x, (view.bounds.height - kBoxSize) * 0.5f, kBoxSize, kBoxSize};
}

Shape Md3CheckBoxVisual::boxShape(const CheckBoxView& view) const {
    const Rect box = boxRect(view);
    return rectShape(box, CornerRadii::uniform(kBoxCorner),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Point Md3CheckBoxVisual::stateLayerCenter(const CheckBoxView& view) const {
    return Point{kStateLayerSize * 0.5f, view.bounds.height * 0.5f};
}

float Md3CheckBoxVisual::stateLayerOpacity() const {
    // 三层取最大值而不是相加：按下的同时必然悬停，相加会画出 MD3 里没有的深色。
    return (std::max)({kHoverAlpha * hover_.get(), kFocusAlpha * focus_.get(),
                       kPressAlpha * press_.get()});
}

Shape Md3CheckBoxVisual::checkShape(const CheckBoxView& view) const {
    const Rect box = boxRect(view);
    const PathShape check{.figures = {PathFigure{
                              .startPoint = Point{box.x + 4.5f, box.y + 9.2f},
                              .segments = {LineSegment{Point{box.x + 7.6f, box.y + 12.3f}},
                                           LineSegment{Point{box.x + 13.6f, box.y + 6.3f}}},
                              .isClosed = false,
                          }}};
    return check;
}

Rect Md3CheckBoxVisual::dashRect(const CheckBoxView& view) const {
    const Rect box = boxRect(view);
    return Rect{box.x + (kBoxSize - kDashWidth) * 0.5f,
                box.y + (kBoxSize - kDashThickness) * 0.5f, kDashWidth, kDashThickness};
}

Color Md3CheckBoxVisual::containerColor(const CheckBoxView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha);
    }
    // 显式背景覆盖就是方框的填充色，交互时不再改色。
    const Brush overridden = host_.resolveVisualBackground(Brush::none());
    if (!overridden.isNone()) {
        return flatOf(overridden, fallback);
    }
    return flatOf(theme.brush(style::ColorRole::Primary), fallback);
}

Color Md3CheckBoxVisual::outlineColor(const CheckBoxView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const float alpha = view.enabled ? 1.0f : kDisabledOutlineAlpha;
    // 未选中时轮廓是 on-surface-variant；交互中不变色（MD3 只动状态层）。
    return flatOf(theme.brush(style::ColorRole::OnSurfaceVariant), fallback).withAlpha(alpha);
}

Color Md3CheckBoxVisual::markColor(const CheckBoxView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    if (!view.enabled) {
        // 禁用的已选方框是 38% 中性色填充 + 不透明 surface 标记，与开关的禁用滑块一致。
        return theme.color(style::ColorRole::Surface);
    }
    return flatOf(theme.brush(style::ColorRole::OnPrimary), fallback);
}

Color Md3CheckBoxVisual::labelColor(const CheckBoxView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color base =
        flatOf(host_.resolveVisualForeground(theme.brush(style::ColorRole::OnSurface)), fallback);
    return view.enabled ? base : base.withAlpha(kDisabledLabelAlpha);
}

void Md3CheckBoxVisual::stateChanged(const CheckBoxView& view) {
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
    // 不确定态也是"填满"，只是标记不同：填充只看是否两种确定/不确定之一。
    const bool filled = view.checked || view.indeterminate;
    if (filled != filled_) {
        filled_ = filled;
        // 勾选是"值移到新的静止位置"，两个方向都用标准减速，手感对称。
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, style::MotionToken::StandardDecelerate);
        host_.animateVisual(anim::tween(fill_, filled ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
    if (view.indeterminate != indeterminate_) {
        indeterminate_ = view.indeterminate;
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, style::MotionToken::StandardDecelerate);
        host_.animateVisual(
            anim::tween(dash_, view.indeterminate ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
}

void Md3CheckBoxVisual::paint(PaintContext& context,
                              const CheckBoxView& view,
                              const TextLayout& label) {
    const Theme& theme = view.theme;
    const Shape box = boxShape(view);
    const float fill = fill_.get();

    // 状态层压在方框下面：40 DIP 的圆，颜色按勾选状态取 on-surface / primary。
    if (view.enabled) {
        const float layer = stateLayerOpacity();
        if (layer > 0.0f) {
            const Point center = stateLayerCenter(view);
            const float radius = kStateLayerSize * 0.5f;
            const Shape halo = rectShape(
                Rect{center.x - radius, center.y - radius, kStateLayerSize, kStateLayerSize},
                CornerRadii::uniform(radius), CornerSmoothing{});
            const Color color = anim::Lerp<Color>{}(theme.color(style::ColorRole::OnSurface),
                                                    theme.color(style::ColorRole::Primary), fill);
            context.drawShape(halo, SolidBrush{color.withAlpha(layer)});
        }
    }
    // 方框：未选中是 2 DIP 轮廓，勾上之后轮廓淡出、换成主色实心；禁用态只换配色。
    if (fill > 0.0f) {
        context.drawShape(box, SolidBrush{withFactor(containerColor(view), fill)});
    }
    if (fill < 1.0f) {
        BorderStyle outline;
        for (const BorderEdge edge :
             {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
            EdgeStroke& target = outline.edge(edge);
            target.width = kOutlineWidth;
            target.brush = SolidBrush{withFactor(outlineColor(view), 1.0f - fill)};
        }
        const BorderStyle border = host_.resolveVisualBorder(outline);
        if (!border.isEmpty()) {
            context.drawBorder(box, border);
        }
    }
    // MD3 焦点环：环跟随方框那一条轮廓（与按钮、开关同一份实现）。
    paintFocusRing(context, theme, box, kFocusRingOffset, focusRing_.get());

    // 标记：填满之后才有内容，对勾与横杠按不确定进度交叉淡入淡出。
    const float dash = dash_.get();
    const Color mark = markColor(view);
    StrokeStyle stroke;
    stroke.width = kCheckWidth;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    stroke.brush = SolidBrush{mark.withAlpha(fill * (1.0f - dash))};
    if (fill * (1.0f - dash) > 0.0f) {
        context.drawShape(checkShape(view), Brush::none(), stroke);
    }
    if (dash > 0.0f) {
        const Rect bar = dashRect(view);
        context.drawShape(rectShape(bar, CornerRadii::uniform(kDashThickness * 0.5f)),
                          SolidBrush{mark.withAlpha(fill * dash)});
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

std::unique_ptr<CheckBoxVisual> createCheckBoxVisual(VisualHost& host) {
    return std::make_unique<md3::Md3CheckBoxVisual>(host);
}

} // namespace jewel::style
