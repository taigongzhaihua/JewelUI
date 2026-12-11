#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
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

// 度量与 MD3 按钮同一套：容器 40 DIP、水平内边距 24 DIP、最小宽度 64 DIP。
constexpr float kHorizontalPadding = 24.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 64.0f;

// 状态层强度取自 `md.sys.state`：悬停 0.08、焦点 0.12、按下 0.12。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// MD3 禁用态：容器与轮廓是 `on-surface` 的 12%、标签 38%。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// 轮廓宽度：MD3 `outline-width` 是 1 DIP。
constexpr float kOutlineWidth = 1.0f;

// 焦点环外扩 3.5 DIP（与按钮同一个取舍）：既留出 2 DIP 间隙，又让带宽的两条边落在整
// 设备像素上，细线因此不会有一圈半像素的灰边。
constexpr float kFocusRingOffset = 3.5f;

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

// 未选中 → 选中之间按进度插值；曲线方向由控件给的快照决定，实现只负责"走完这段"。
Color blend(const Color& from, const Color& to, float progress) {
    return anim::Lerp<Color>{}(from, to, std::clamp(progress, 0.0f, 1.0f));
}

// 标签盒：内边距盒再按实现自己的内边距内缩。这些度量属于外观，因此不放进
// `Widget::padding`（那是属性）。
Rect innerBox(const Rect& paddingBox) {
    return Rect{paddingBox.x + kHorizontalPadding,
                paddingBox.y + kVerticalPadding,
                (std::max)(paddingBox.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(paddingBox.height - 2.0f * kVerticalPadding, 0.0f)};
}

// MD3 的切换按钮外观：一套药丸容器，未选中像描边式按钮（surface + 1 DIP
// `outline-variant` + `on-surface` 标签），选中换成 `secondary-container` 容器、
// 没有轮廓、标签走 `on-secondary-container`。
//
// 悬停、焦点、按下与勾选各自一条进度：四者可以同时成立，互不打断。按下反馈这里是
// 12% 状态层而不是按钮的水波纹——切换按钮的语义是"状态"，按下本来就该让位给切换后的
// 容器色。
class Md3ToggleButtonVisual final : public ToggleButtonVisual {
public:
    explicit Md3ToggleButtonVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          press_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          selection_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ToggleButtonView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const ToggleButtonView& view) const override;
    void stateChanged(const ToggleButtonView& view) override;
    void paint(PaintContext& context, const ToggleButtonView& view) override;

private:
    // 未选中态的轮廓令牌；选中或已经淡出时为空。
    BorderStyle tokenBorder(const ToggleButtonView& view) const;
    // 容器与标签的颜色：未选中 → 选中的两套令牌按勾选进度插值。
    Color containerColor(const ToggleButtonView& view) const;
    // 合并显式 `background()` 之后的容器画刷。
    Brush resolvedContainer(const ToggleButtonView& view) const;
    Color labelColor(const ToggleButtonView& view) const;
    // 状态层颜色与标签同色（MD3 如此）。
    Color stateLayerColor(const ToggleButtonView& view) const;
    // 主题 `LabelLarge` 字号下的标签布局，按 `width` 换行。
    TextLayout labelLayout(const ToggleButtonView& view, float width) const;
    // 合并显式 `foreground()` 之后的前景。
    Brush resolvedForeground(const ToggleButtonView& view) const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在 `paint()` 里被读成蒙版强度、容器色与焦点环透明度。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    // 勾选进度：0 未选中、1 选中；容器、轮廓与标签都按它插值。
    anim::AnimatedValue<float> selection_;
    // 焦点环的脉冲进度：0 → 1 走过"涨到 8 DIP 再回落到 3 DIP"的整条曲线。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的状态：四组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
    bool checkedFlag_ = false;
};

Shape Md3ToggleButtonVisual::surface(const ToggleButtonView& view) const {
    // 与按钮同一个药丸：`Full` 是按短边的比例，所以轮廓永远跟着尺寸走。
    const Rect bounds = view.bounds;
    const float full = view.theme.cornerRadius(style::ShapeScale::Full,
                                               (std::min)(bounds.width, bounds.height));
    return rectShape(bounds, host_.resolveVisualCorners(CornerRadii::uniform(full)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Color Md3ToggleButtonVisual::containerColor(const ToggleButtonView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    if (!view.enabled) {
        return theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha);
    }
    // 未选中坐在基础表面上，选中抬到次色容器；过渡只在这两个令牌之间走。
    const Color base = flatOf(theme.brush(style::ColorRole::Surface), fallback);
    const Color selected = flatOf(theme.brush(style::ColorRole::SecondaryContainer), fallback);
    return blend(base, selected, selection_.get());
}

Color Md3ToggleButtonVisual::labelColor(const ToggleButtonView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color base = flatOf(theme.brush(style::ColorRole::OnSurface), fallback);
    if (!view.enabled) {
        return base.withAlpha(kDisabledContentAlpha);
    }
    const Color selected =
        flatOf(theme.brush(style::ColorRole::OnSecondaryContainer), fallback);
    return blend(base, selected, selection_.get());
}

Color Md3ToggleButtonVisual::stateLayerColor(const ToggleButtonView& view) const {
    const Theme& theme = view.theme;
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color base = flatOf(theme.brush(style::ColorRole::OnSurface), fallback);
    const Color selected =
        flatOf(theme.brush(style::ColorRole::OnSecondaryContainer), fallback);
    // 蒙版跟着标签色走：选中之后按下的是 `on-secondary-container` 的 12%。
    return blend(base, selected, selection_.get());
}

BorderStyle Md3ToggleButtonVisual::tokenBorder(const ToggleButtonView& view) const {
    // 选中态没有轮廓；未选中的轮廓随勾选进度淡出，禁用时压到 12%。
    const float alpha = (view.enabled ? 1.0f : kDisabledContainerAlpha) *
                        (1.0f - std::clamp(selection_.get(), 0.0f, 1.0f));
    if (!(alpha > 0.0f)) {
        return BorderStyle{};
    }
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush =
            SolidBrush{view.theme.color(style::ColorRole::OutlineVariant).withAlpha(alpha)};
    }
    return outline;
}

Brush Md3ToggleButtonVisual::resolvedContainer(const ToggleButtonView& view) const {
    if (!view.enabled) {
        // 禁用态不认显式 `background()`：与按钮同一条规则——禁用是"用不了"，不是"换个颜色"。
        return SolidBrush{containerColor(view)};
    }
    return host_.resolveVisualBackground(SolidBrush{containerColor(view)});
}

Brush Md3ToggleButtonVisual::resolvedForeground(const ToggleButtonView& view) const {
    return host_.resolveVisualForeground(SolidBrush{labelColor(view)});
}

TextLayout Md3ToggleButtonVisual::labelLayout(const ToggleButtonView& view,
                                              float width) const {
    const style::TypeStyle& label = view.theme.typography(style::TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground(view);
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size Md3ToggleButtonVisual::measure(const ToggleButtonView& view,
                                    Size available,
                                    std::optional<Size> content) {
    Size desired;
    if (content.has_value()) {
        desired = *content;
    } else {
        // 标签自己报宽度，只在被挤压时收缩；`TextLayout` 把传入的宽度当成盒宽，因此
        // 自然宽度要从"不限宽"的那一份里取。
        const TextLayout natural = labelLayout(view, 0.0f);
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float inset = 2.0f * kHorizontalPadding;
        const float room = bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), room);
        desired = Size{labelWidth + inset,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

void Md3ToggleButtonVisual::stateChanged(const ToggleButtonView& view) {
    // 四组状态各自独立：只有本组真的变了才重起动画，另一组正在跑的过渡不受影响。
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
        // 焦点环只做"出现"：涨到 8 DIP 再回落到 3 DIP 并停在那里；失焦直接消失。
        if (view.focused) {
            host_.animateVisual(focusRingPulse(view.theme, focusRing_));
        } else {
            host_.animateVisual(focusRingHide(focusRing_));
        }
    }
    if (view.checked != checkedFlag_) {
        checkedFlag_ = view.checked;
        // 勾选是"值移到新的静止位置"，两个方向都用标准减速，手感对称（与复选框一致）。
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, style::MotionToken::StandardDecelerate);
        host_.animateVisual(
            anim::tween(selection_, view.checked ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
}

void Md3ToggleButtonVisual::paint(PaintContext& context, const ToggleButtonView& view) {
    const Shape bounds = surface(view);
    // 切换按钮自己只有一层容器，没有高度层级；显式 `shadow()` 仍然优先。
    const ShadowStyle shadow = host_.resolveVisualShadow(ShadowStyle{});
    if (!shadow.isEmpty()) {
        context.drawShadow(bounds, shadow);
    }
    const Brush container = resolvedContainer(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    // 状态蒙版：悬停 8%、焦点 12%、按下 12%，颜色与标签同色。禁用控件不给交互反馈。
    if (view.enabled) {
        const Color layer = stateLayerColor(view);
        const auto mask = [&context, &bounds, &layer](float progress, float alpha) {
            if (progress > 0.0f) {
                context.drawShape(bounds, SolidBrush{layer.withAlpha(alpha * progress)});
            }
        };
        mask(hover_.get(), kHoverAlpha);
        mask(focus_.get(), kFocusAlpha);
        mask(press_.get(), kPressAlpha);
    }
    // 未选中的 1 DIP 轮廓随勾选淡出；显式 `border()` 覆盖它。
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    // MD3 焦点环：容器外 3.5 DIP 的 `secondary` 环。禁用时不画——焦点可能还留在控件上
    // （它刚被禁用），但禁用控件不该再显示键盘焦点指示。
    if (view.enabled) {
        paintFocusRing(context, view.theme, bounds, kFocusRingOffset, focusRing_.get());
    }
    if (!view.text.empty()) {
        const Rect inner = innerBox(view.contentBounds);
        // 居中要的是墨迹宽度而不是盒宽：限宽的那份排版把宽度报成上限，因此文字自己的
        // 宽度从"不限宽"的布局里取。放不下时按限宽的那份从左边缘排。
        const TextLayout label = labelLayout(view, inner.width);
        const float inkWidth = (std::min)(labelLayout(view, 0.0f).width(), inner.width);
        const Point origin{inner.x + (inner.width - inkWidth) * 0.5f,
                           inner.y + (std::max)((inner.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin, resolvedForeground(view));
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ToggleButtonVisual> createToggleButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ToggleButtonVisual>(host);
}

} // namespace jewel::style
