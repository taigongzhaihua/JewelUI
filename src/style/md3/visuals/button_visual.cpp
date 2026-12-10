#include <jewel/style/control_visual.hpp>

#include <jewel/animation/easing.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

#include "focus_ring.hpp"

namespace jewel::style::md3 {
namespace {

// 按钮度量来自 MD3 令牌：容器 40 DIP、水平内边距 24 DIP（Text 变体 12 DIP）。
constexpr float kHorizontalPadding = 24.0f;
constexpr float kTextHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 64.0f;

// 状态层强度取自 `md.sys.state`：悬停 0.08、焦点 0.12、按下 0.12。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// MD3 禁用态：容器 `on-surface` 12%、标签 38%。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// 轮廓宽度：MD3 `outline-width` 是 1 DIP。
constexpr float kOutlineWidth = 1.0f;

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

// MD3 焦点环（`md.comp.focus-ring`）：`secondary`、静止 3 DIP、脉冲到 8 DIP。外扩取
// 3.5 DIP（规格是 2 DIP）：既让环与容器之间留出 2 DIP 空隙，又让带宽的两条边落在整
// 设备像素上（1x/2x 下是 2..5 DIP），细线因此不会有一圈半像素的灰色台阶。
constexpr float kFocusRingOffset = 3.5f;

// 水波纹的渐变载体是容器本身，所以成长的曲线必须是线性的：标准减速曲线会在头 100 ms
// 就把按钮涂满，看到的效果和整块蒙版没有区别。
constexpr anim::Easing kRippleGrowthEasing = anim::Linear;

// MD3 的五个按钮样式名，由本包解释；框架不认识它们。
enum class Variant : int {
    Filled = 0,
    Tonal = 1,
    Outlined = 2,
    Text = 3,
    Elevated = 4,
};

Variant variantOf(const ButtonView& view) noexcept {
    if (view.variant == "tonal") {
        return Variant::Tonal;
    }
    if (view.variant == "outlined") {
        return Variant::Outlined;
    }
    if (view.variant == "text") {
        return Variant::Text;
    }
    if (view.variant == "elevated") {
        return Variant::Elevated;
    }
    // "filled"、空字符串与不认识的名字都落到默认样式。
    return Variant::Filled;
}

// 两个高度层级之间按进度过渡：SDF 阴影只有颜色 alpha、过渡半径与偏移三项，
// 逐项插值即可，不必为每一帧换一份样式。
ShadowStyle blendShadow(const ShadowStyle& from, const ShadowStyle& to, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    ShadowStyle result;
    result.color = Color{from.color.r + (to.color.r - from.color.r) * clamped,
                         from.color.g + (to.color.g - from.color.g) * clamped,
                         from.color.b + (to.color.b - from.color.b) * clamped,
                         from.color.a + (to.color.a - from.color.a) * clamped};
    result.blurRadius = from.blurRadius + (to.blurRadius - from.blurRadius) * clamped;
    result.offset = Point{from.offset.x + (to.offset.x - from.offset.x) * clamped,
                          from.offset.y + (to.offset.y - from.offset.y) * clamped};
    return result;
}

// 按钮内容盒：内边距盒再按实现自己的内边距内缩。这些度量属于外观，因此不放进
// `Widget::padding`（那是属性）。水平内边距随变体变化（Text 变体按 MD3 收窄）。
Rect innerBox(const Rect& paddingBox, float horizontalPadding) {
    return Rect{paddingBox.x + horizontalPadding,
                paddingBox.y + kVerticalPadding,
                (std::max)(paddingBox.width - 2.0f * horizontalPadding, 0.0f),
                (std::max)(paddingBox.height - 2.0f * kVerticalPadding, 0.0f)};
}

// MD3 的填充/色调/描边/文字/抬升按钮外观。
//
// 动画状态归它自己：悬停与焦点蒙版强度、按压圆角变形、水波纹进度与焦点环脉冲都是
// 成员锚定变量，控件只告诉它"现在是什么状态"。
class Md3ButtonVisual final : public ButtonVisual {
public:
    explicit Md3ButtonVisual(VisualHost& host)
        : host_(host),
          hover_(host.createAnimatedValue(0.0f)),
          press_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)),
          rippleProgress_(host.createAnimatedValue(0.0f)),
          rippleFade_(host.createAnimatedValue(0.0f)),
          morph_(host.createAnimatedValue(0.0f)),
          focusRing_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ButtonView& view, Size available, std::optional<Size> content) override;
    Shape surface(const ButtonView& view) const override;
    void stateChanged(const ButtonView& view) override;
    void paint(PaintContext& context, const ButtonView& view) override;
    void pressed(const ButtonView& view, Point position) override;
    void released(const ButtonView& view) override;

private:
    float horizontalPadding(const ButtonView& view) const noexcept;
    // 变体给的轮廓令牌；空表示没有轮廓。
    BorderStyle tokenBorder(const ButtonView& view) const;
    // 变体与状态决定的高度层级，按悬停/按下进度在两级之间过渡。
    ShadowStyle tokenShadow(const ButtonView& view) const;
    Brush resolvedBackground(const ButtonView& view) const;
    Brush resolvedForeground(const ButtonView& view) const;
    // 状态层（悬停蒙版）的颜色角色：与标签同色，MD3 如此。
    style::ColorRole stateLayerRole(const ButtonView& view) const;
    // 状态蒙版的叠加色；前景不是纯色时退回 `OnSurface`。
    std::optional<Color> overlayColor(const ButtonView& view) const;
    // 主题 `LabelLarge` 字号下的标签布局，按 `width` 换行。
    TextLayout labelLayout(const ButtonView& view, float width) const;
    // 把水波纹画在容器内部：径向渐变的软边由药丸轮廓自己裁掉。
    void paintRipple(PaintContext& context, const ButtonView& view, const Shape& bounds) const;

    VisualHost& host_;
    // 过渡进度：不是属性，只在 `paint()` 里被读成蒙版强度与焦点环透明度。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> press_;
    anim::AnimatedValue<float> focus_;
    // MD3 按压反馈是水波纹而不是整块蒙版：按住时从按压点长满整个按钮（450 ms），
    // 松开后 375 ms 淡出。两个进度分开，因为淡入淡出的时长不同。
    anim::AnimatedValue<float> rippleProgress_;
    anim::AnimatedValue<float> rippleFade_;
    Point rippleOrigin_{};
    // 形状变形：按下时圆角从 `full` 收到 `medium`（M3 Expressive 的 shape morph）。
    anim::AnimatedValue<float> morph_;
    // 焦点环的脉冲进度：0 → 1 走过"涨到 8 DIP 再回落到 3 DIP"的整条曲线。
    anim::AnimatedValue<float> focusRing_;
    // 上一次见到的交互状态：两组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool pressed_ = false;
    bool focused_ = false;
};

float Md3ButtonVisual::horizontalPadding(const ButtonView& view) const noexcept {
    return variantOf(view) == Variant::Text ? kTextHorizontalPadding : kHorizontalPadding;
}

Shape Md3ButtonVisual::surface(const ButtonView& view) const {
    // A fully rounded (pill) surface: `Full` is a ratio of the shorter side.
    const Rect bounds = view.bounds;
    const float full = view.theme.cornerRadius(style::ShapeScale::Full,
                                               (std::min)(bounds.width, bounds.height));
    // 按压时圆角收到 `medium`：M3 Expressive 的按钮按下会"变形"，不是只换蒙版。
    const float pressed = view.theme.cornerRadius(style::ShapeScale::Medium);
    const float radius = full + (pressed - full) * std::clamp(morph_.get(), 0.0f, 1.0f);
    return rectShape(bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

style::ColorRole Md3ButtonVisual::stateLayerRole(const ButtonView& view) const {
    // 状态层与标签同色（`md.comp.*-button.*-state-layer-color`），因此由变体决定。
    switch (variantOf(view)) {
    case Variant::Filled:
        return style::ColorRole::OnPrimary;
    case Variant::Tonal:
        return style::ColorRole::OnSecondaryContainer;
    case Variant::Outlined:
    case Variant::Text:
    case Variant::Elevated:
        return style::ColorRole::Primary;
    }
    return style::ColorRole::OnSurface;
}

Brush Md3ButtonVisual::resolvedBackground(const ButtonView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        // 描边式与纯文字没有容器；其余变体是 `on-surface` 的 12%。
        if (variantOf(view) == Variant::Outlined || variantOf(view) == Variant::Text) {
            return Brush::none();
        }
        return SolidBrush{
            theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    // 变体给的令牌；显式 `background()` 仍然优先。
    switch (variantOf(view)) {
    case Variant::Filled:
        return host_.resolveVisualBackground(theme.brush(style::ColorRole::Primary));
    case Variant::Tonal:
        return host_.resolveVisualBackground(theme.brush(style::ColorRole::SecondaryContainer));
    case Variant::Outlined:
    case Variant::Text:
        // 两者都没有容器：背景透明，内容就是标签本身。
        return host_.resolveVisualBackground(Brush::none());
    case Variant::Elevated:
        return host_.resolveVisualBackground(theme.brush(style::ColorRole::SurfaceContainerLow));
    }
    return host_.resolveVisualBackground(theme.brush(style::ColorRole::Primary));
}

Brush Md3ButtonVisual::resolvedForeground(const ButtonView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return SolidBrush{
            theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    switch (variantOf(view)) {
    case Variant::Filled:
        return host_.resolveVisualForeground(theme.brush(style::ColorRole::OnPrimary));
    case Variant::Tonal:
        return host_.resolveVisualForeground(theme.brush(style::ColorRole::OnSecondaryContainer));
    case Variant::Outlined:
    case Variant::Text:
    case Variant::Elevated:
        return host_.resolveVisualForeground(theme.brush(style::ColorRole::Primary));
    }
    return host_.resolveVisualForeground(theme.brush(style::ColorRole::OnPrimary));
}

BorderStyle Md3ButtonVisual::tokenBorder(const ButtonView& view) const {
    if (variantOf(view) != Variant::Outlined) {
        return BorderStyle{};
    }
    // MD3：1 DIP `outline`，聚焦转 `primary`；悬停保持 `outline`。
    const style::ColorRole role = !view.enabled  ? style::ColorRole::OnSurface
                                  : view.focused ? style::ColorRole::Primary
                                                 : style::ColorRole::Outline;
    const float alpha = view.enabled ? 1.0f : kDisabledContainerAlpha;
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{view.theme.color(role).withAlpha(alpha)};
    }
    return outline;
}

ShadowStyle Md3ButtonVisual::tokenShadow(const ButtonView& view) const {
    // 只有 `Elevated` 有静止高度；`Filled`/`Tonal` 悬停时抬到 level1（MD3 的
    // `hover-container-elevation`）。禁用时一律 level0。
    if (!view.enabled) {
        return ShadowStyle{};
    }
    const float hover = hover_.get();
    const float press = press_.get();
    const Theme& theme = view.theme;
    switch (variantOf(view)) {
    case Variant::Elevated: {
        const ShadowStyle base = theme.elevation(style::ElevationLevel::Level1).toShadow();
        const ShadowStyle hovered = theme.elevation(style::ElevationLevel::Level2).toShadow();
        // 按下回到 level1：按下的进度把悬停的高度抵消掉。
        const float raised = hover * (1.0f - press);
        return blendShadow(base, hovered, raised);
    }
    case Variant::Filled:
    case Variant::Tonal: {
        const ShadowStyle base = theme.elevation(style::ElevationLevel::Level0).toShadow();
        const ShadowStyle hovered = theme.elevation(style::ElevationLevel::Level1).toShadow();
        return blendShadow(base, hovered, hover * (1.0f - press));
    }
    case Variant::Outlined:
    case Variant::Text:
        return ShadowStyle{};
    }
    return ShadowStyle{};
}

std::optional<Color> Md3ButtonVisual::overlayColor(const ButtonView& view) const {
    // 状态层与标签同色（`md.comp.*-button.*-state-layer-color`）：填充式用 `on-primary`，
    // 色调式 `on-secondary-container`，描边/文字/抬升用 `primary`。
    return view.theme.color(stateLayerRole(view));
}

TextLayout Md3ButtonVisual::labelLayout(const ButtonView& view, float width) const {
    const style::TypeStyle& label = view.theme.typography(style::TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground(view);
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size Md3ButtonVisual::measure(const ButtonView& view,
                              Size available,
                              std::optional<Size> content) {
    Size desired;
    if (content.has_value()) {
        // A content child brings its own size; the button only guarantees its minimum.
        desired = *content;
    } else {
        // A label asks for its own width and only shrinks when the button is squeezed.
        // `TextLayout` reports the width it was given as its box width, so the natural
        // width comes from a layout built without a width limit.
        const TextLayout natural = labelLayout(view, 0.0f);
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float inset = 2.0f * horizontalPadding(view);
        const float room = bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), room);
        desired = Size{labelWidth + inset,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

void Md3ButtonVisual::stateChanged(const ButtonView& view) {
    // 两组状态各自独立：只有本组真的变了才重起动画，另一组正在跑的过渡不受影响。
    if (view.hovered != hovered_ || view.pressed != pressed_) {
        hovered_ = view.hovered;
        pressed_ = view.pressed;
        // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
        const bool normal = !view.hovered && !view.pressed;
        const style::MotionToken token = normal ? style::MotionToken::StandardAccelerate
                                                : style::MotionToken::StandardDecelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        const float hover = view.hovered ? 1.0f : 0.0f;
        const float press = view.pressed ? 1.0f : 0.0f;
        host_.animateVisual(anim::tween(hover_, hover, motion.duration, motion.easing));
        host_.animateVisual(anim::tween(press_, press, motion.duration, motion.easing));
        // 形状变形跟着按下走：M3 Expressive 的按钮按下时圆角收紧，松开恢复。
        host_.animateVisual(anim::tween(morph_, press, motion.duration, motion.easing));
    }
    if (view.focused != focused_) {
        focused_ = view.focused;
        const style::MotionToken token = view.focused ? style::MotionToken::StandardDecelerate
                                                      : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(focus_, view.focused ? 1.0f : 0.0f, motion.duration, motion.easing));
        // 焦点环只做"出现"：涨到 8 DIP 再回落到 3 DIP 并停在那里。失焦直接消失，
        // 与 `md-focus-ring` 一致（它也只有 grow/shrink 两条关键帧）。
        if (view.focused) {
            host_.animateVisual(focusRingPulse(view.theme, focusRing_));
        } else {
            host_.animateVisual(focusRingHide(focusRing_));
        }
    }
}

void Md3ButtonVisual::pressed(const ButtonView& view, Point position) {
    (void)view;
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

void Md3ButtonVisual::released(const ButtonView& view) {
    (void)view;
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

void Md3ButtonVisual::paintRipple(PaintContext& context,
                                  const ButtonView& view,
                                  const Shape& bounds) const {
    const float fade = std::clamp(rippleFade_.get(), 0.0f, 1.0f);
    if (!(fade > 0.0f)) {
        return;
    }
    const Rect box = view.bounds;
    if (box.width <= 0.0f || box.height <= 0.0f) {
        return;
    }
    const std::optional<Color> tint = overlayColor(view);
    if (!tint.has_value()) {
        return;
    }
    // 起始半径按长边的 20%，终点让实色边正好圈住整个按钮：整段动画里都能看到一条明确
    // 的边界在扩散。终点取"中心到角"的一半对角线除以实色占比，软边因此恰好落在按钮外沿
    // 之外一点点。
    const float halfDiagonal = std::sqrt(box.width * box.width + box.height * box.height) * 0.5f;
    const float initial = (std::max)(box.width, box.height) * kRippleInitialScale;
    const float target = halfDiagonal / kRippleSolidStop + kRipplePadding;
    const float progress = std::clamp(rippleProgress_.get(), 0.0f, 1.0f);
    // 圆心同时向按钮中心收：起点是按压点，终点是正中，半径同步长大。
    const float centreX = rippleOrigin_.x + (box.width * 0.5f - rippleOrigin_.x) * progress;
    const float centreY = rippleOrigin_.y + (box.height * 0.5f - rippleOrigin_.y) * progress;
    const float radius = initial + (target - initial) * progress;
    if (radius <= 0.0f) {
        return;
    }
    // 载体直接用容器本身：径向渐变的软边被药丸轮廓裁掉，不必再套一层裁剪，
    // 也不会有半透明的水波纹漏到按钮外面。相对半径按两轴分别归一化，圆才是圆。
    RadialGradientBrush brush;
    brush.center = Point{centreX / box.width, centreY / box.height};
    brush.radius = Size{radius / box.width, radius / box.height};
    brush.stops = {GradientStop{0.0f, tint->withAlpha(kPressAlpha * fade)},
                   GradientStop{kRippleSolidStop, tint->withAlpha(kPressAlpha * fade)},
                   GradientStop{1.0f, tint->withAlpha(0.0f)}};
    context.drawShape(bounds, brush);
}

void Md3ButtonVisual::paint(PaintContext& context, const ButtonView& view) {
    const Shape bounds = surface(view);
    // 高度层级先画：阴影必须压在容器**下面**，否则会把按钮自己涂暗。
    // `Elevated` 常驻 level1、悬停 level2；填充/色调悬停抬到 level1，两者都按进度插值，
    // 因此抬升是过渡而不是跳变。显式 `shadow()` 仍然优先。
    const ShadowStyle shadow = host_.resolveVisualShadow(tokenShadow(view));
    if (!shadow.isEmpty()) {
        context.drawShadow(bounds, shadow);
    }
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    // 状态蒙版：悬停用整块 8% 蒙版（MD3 的 hover state layer）；按下交给水波纹，
    // 不再有整块蒙版——那是 M2 的做法。焦点也用状态层（12%）。
    if (const std::optional<Color> overlay = overlayColor(view); overlay.has_value()) {
        const auto mask = [&context, &bounds, &overlay](float progress, float alpha) {
            if (progress > 0.0f) {
                context.drawShape(bounds, SolidBrush{overlay->withAlpha(alpha * progress)});
            }
        };
        mask(hover_.get(), kHoverAlpha);
        mask(focus_.get(), kFocusAlpha);
    }
    // 水波纹画在容器之上、内容之下，并按药丸轮廓裁剪。
    paintRipple(context, view, bounds);
    // 变体给的轮廓（目前只有描边式有）；显式 `border` 覆盖它。
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    // MD3 焦点环：容器外 2 DIP 的 `secondary` 环，宽度按脉冲曲线回落。禁用时不画——
    // 焦点可能还留在控件上（例如它刚被禁用），但禁用控件不应再显示键盘焦点指示。
    if (view.enabled) {
        paintFocusRing(context, view.theme, bounds, kFocusRingOffset, focusRing_.get());
    }
    if (!view.text.empty()) {
        const Rect inner = innerBox(view.contentBounds, horizontalPadding(view));
        // Centring needs the ink width, not the box width: a layout built with a width
        // limit reports that limit as its width, so the text's own width comes from an
        // unconstrained layout. When the label does not fit, the constrained layout
        // fills the box and starts at its left edge.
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

std::unique_ptr<ButtonVisual> createButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ButtonVisual>(host);
}

} // namespace jewel::style
