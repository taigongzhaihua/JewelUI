#include <jewel/ui/controls/button.hpp>

#include <jewel/animation/easing.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/text/text_layout.hpp>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <utility>

#include "ui/controls/control_paint.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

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
// 起始半径取长边的 20%，软边取短边的 35%（不小于 75 DIP）。
constexpr std::chrono::milliseconds kRippleGrow{450};
constexpr std::chrono::milliseconds kRippleFadeIn{105};
constexpr std::chrono::milliseconds kRippleFadeOut{375};
constexpr float kRippleInitialScale = 0.2f;
constexpr float kRipplePadding = 10.0f;
constexpr float kRippleSoftEdgeMinimum = 75.0f;
constexpr float kRippleSoftEdgeRatio = 0.35f;
// 软边之外的一半用径向渐变收尾：`radial-gradient(closest-side, color 65%, transparent)`。
constexpr float kRippleSolidStop = 0.65f;

// MD3 焦点环（`md.comp.focus-ring`）：`secondary` 颜色、静止 3 DIP、脉冲到 8 DIP、
// 外扩 2 DIP；时长与曲线取主题的强调动效（`long4`）。
constexpr float kFocusRingWidth = 3.0f;
constexpr float kFocusRingActiveWidth = 8.0f;
constexpr float kFocusRingOffset = 2.0f;

// 水波纹的成长曲线用 Material 的 standard：先快后慢地铺开。
constexpr anim::Easing kStandardEasing{0.2f, 0.0f, 0.0f, 1.0f};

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

const char* nameOf(Button::CommonState state) noexcept {
    switch (state) {
    case Button::CommonState::Normal:
        return "Normal";
    case Button::CommonState::PointerOver:
        return "PointerOver";
    case Button::CommonState::Pressed:
        return "Pressed";
    }
    return "Normal";
}

const char* nameOf(Button::FocusState state) noexcept {
    return state == Button::FocusState::Focused ? "Focused" : "Unfocused";
}

// 按钮内容盒：内边距盒再按控件自身内边距内缩。这些度量属于控件，因此不放进
// `Widget::padding`（那是属性）。水平内边距随变体变化（Text 变体按 MD3 收窄）。
Rect innerBox(const Rect& paddingBox, float horizontalPadding) {
    return Rect{paddingBox.x + horizontalPadding,
                paddingBox.y + kVerticalPadding,
                (std::max)(paddingBox.width - 2.0f * horizontalPadding, 0.0f),
                (std::max)(paddingBox.height - 2.0f * kVerticalPadding, 0.0f)};
}

} // namespace

Button::Button(std::string text) : text_(std::move(text)) {}

Button::Button(Element content) {
    ContentControl::content(std::move(content));
}

Button::Button(Dispatcher& dispatcher) : ContentControl(dispatcher) {}

VisualStateManager Button::buildStates() {
    // 每组一个枚举、一组进入动作：动作写的是"这个状态该是什么样"，不是"从上一个
    // 状态怎么变过来"，因此切换幂等、可以任意打断。
    return VisualStateManager::builder("Button")
        .group(StateGroupDecl<CommonState>("CommonStates", CommonState::Normal)
                   .names([](CommonState state) { return std::string(nameOf(state)); })
                   .onEnter(CommonState::Normal, [this] { applyCommonState(CommonState::Normal); })
                   .onEnter(CommonState::PointerOver,
                            [this] { applyCommonState(CommonState::PointerOver); })
                   .onEnter(CommonState::Pressed,
                            [this] { applyCommonState(CommonState::Pressed); }))
        .group(StateGroupDecl<FocusState>("FocusStates", FocusState::Unfocused)
                   .names([](FocusState state) { return std::string(nameOf(state)); })
                   .onEnter(FocusState::Unfocused, [this] { applyFocusState(FocusState::Unfocused); })
                   .onEnter(FocusState::Focused, [this] { applyFocusState(FocusState::Focused); }))
        .onChange([this] { invalidatePaint(); })
        // 状态只在 UI 线程的输入回调里切换，因此就地处理即可；不绑定调度器，声明式构建
        // （先建控件、后挂调度器）也不会踩到空调度器。
        .build();
}

void Button::applyCommonState(CommonState state) {
    // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
    const style::MotionToken token = state == CommonState::Normal
                                         ? style::MotionToken::StandardAccelerate
                                         : style::MotionToken::StandardDecelerate;
    const detail::AnimMotion motion = detail::motionOf(theme(), token);
    const float hover = state == CommonState::Normal ? 0.0f : 1.0f;
    const float press = state == CommonState::Pressed ? 1.0f : 0.0f;
    animate(anim::tween(hover_, hover, motion.duration, motion.easing));
    animate(anim::tween(press_, press, motion.duration, motion.easing));
    // 形状变形跟着按下走：M3 Expressive 的按钮按下时圆角收紧，松开恢复。
    animate(anim::tween(morph_, press, motion.duration, motion.easing));
}

void Button::applyFocusState(FocusState state) {
    const style::MotionToken token = state == FocusState::Focused
                                         ? style::MotionToken::StandardDecelerate
                                         : style::MotionToken::StandardAccelerate;
    const detail::AnimMotion motion = detail::motionOf(theme(), token);
    animate(anim::tween(focus_, state == FocusState::Focused ? 1.0f : 0.0f, motion.duration,
                        motion.easing));
    // 焦点环只做"出现"：涨到 8 DIP 再回落到 3 DIP 并停在那里。失焦直接消失，
    // 与 `md-focus-ring` 一致（它也只有 grow/shrink 两条关键帧）。时长与曲线取主题的
    // 强调动效，因此跟随动效缩放（减少动效时几乎瞬间到位）。
    if (state == FocusState::Focused) {
        const detail::AnimMotion ring = detail::motionOf(theme(), style::MotionToken::Emphasized);
        focusRing_.set(0.0f);
        animate(anim::tween(focusRing_, 1.0f, ring.duration, ring.easing));
    } else {
        focusRing_.set(0.0f);
    }
}

void Button::startRipple(Point origin) {
    rippleOrigin_ = origin;
    rippleProgress_.set(0.0f);
    rippleFade_.set(0.0f);
    animate(anim::tween(rippleProgress_, 1.0f,
                        std::chrono::duration_cast<anim::Duration>(kRippleGrow),
                        kStandardEasing));
    animate(anim::tween(rippleFade_, 1.0f,
                        std::chrono::duration_cast<anim::Duration>(kRippleFadeIn),
                        anim::Linear));
}

void Button::fadeRipple() {
    // 淡出比淡入慢得多：松开之后水波纹还要在画面上消失一会儿。
    animate(anim::tween(rippleFade_, 0.0f,
                        std::chrono::duration_cast<anim::Duration>(kRippleFadeOut),
                        anim::Linear));
}

Button& Button::text(std::string value) {
    setProperty(TextKey, std::move(value));
    return *this;
}

void Button::writeText(std::string value) {
    if (text_ == value) {
        return;
    }
    text_ = std::move(value);
    invalidateMeasure();
}

Button& Button::onClick(ClickHandler handler) {
    click_ = std::move(handler);
    return *this;
}

Button& Button::variant(Variant value) {
    setProperty(VariantKey, value);
    return *this;
}

void Button::writeVariant(Variant value) {
    if (variant_ == value) {
        return;
    }
    variant_ = value;
    // Text 变体的水平内边距不同，因此变体切换要重新测量；其余变体尺寸一致，
    // 多跑一次测量只是缓存未命中，代价可以忽略。
    invalidateMeasure();
}

float Button::horizontalPadding() const noexcept {
    return variant_ == Variant::Text ? kTextHorizontalPadding : kHorizontalPadding;
}

Shape Button::surface() const {
    // A fully rounded (pill) surface: `Full` is a ratio of the shorter side.
    const Rect bounds = localBounds();
    const float full = theme().cornerRadius(style::ShapeScale::Full,
                                            (std::min)(bounds.width, bounds.height));
    // 按压时圆角收到 `medium`：M3 Expressive 的按钮按下会"变形"，不是只换蒙版。
    const float pressed = theme().cornerRadius(style::ShapeScale::Medium);
    const float radius = full + (pressed - full) * std::clamp(morph_.get(), 0.0f, 1.0f);
    return rectShape(bounds,
                     resolveCornerRadii(CornerRadii::uniform(radius)),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

style::ColorRole Button::stateLayerRole() const {
    // 状态层与标签同色（`md.comp.*-button.*-state-layer-color`），因此由变体决定。
    switch (variant_) {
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

Brush Button::resolvedBackground() const {
    if (!isEnabled()) {
        // 描边式与纯文字没有容器；其余变体是 `on-surface` 的 12%。
        if (variant_ == Variant::Outlined || variant_ == Variant::Text) {
            return Brush::none();
        }
        return SolidBrush{
            theme().color(style::ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    // 变体给的令牌；显式 `background()` 仍然优先。
    switch (variant_) {
    case Variant::Filled:
        return resolveBackground(theme().brush(style::ColorRole::Primary));
    case Variant::Tonal:
        return resolveBackground(theme().brush(style::ColorRole::SecondaryContainer));
    case Variant::Outlined:
    case Variant::Text:
        // 两者都没有容器：背景透明，内容就是标签本身。
        return resolveBackground(Brush::none());
    case Variant::Elevated:
        return resolveBackground(theme().brush(style::ColorRole::SurfaceContainerLow));
    }
    return resolveBackground(theme().brush(style::ColorRole::Primary));
}

Brush Button::resolvedForeground() const {
    if (!isEnabled()) {
        return SolidBrush{
            theme().color(style::ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    switch (variant_) {
    case Variant::Filled:
        return resolveForeground(theme().brush(style::ColorRole::OnPrimary));
    case Variant::Tonal:
        return resolveForeground(theme().brush(style::ColorRole::OnSecondaryContainer));
    case Variant::Outlined:
    case Variant::Text:
    case Variant::Elevated:
        return resolveForeground(theme().brush(style::ColorRole::Primary));
    }
    return resolveForeground(theme().brush(style::ColorRole::OnPrimary));
}

BorderStyle Button::tokenBorder() const {
    if (variant_ != Variant::Outlined) {
        return BorderStyle{};
    }
    // MD3：1 DIP `outline`，聚焦转 `primary`；悬停保持 `outline`。
    const style::ColorRole role = !isEnabled()               ? style::ColorRole::OnSurface
                                  : isFocused()              ? style::ColorRole::Primary
                                                             : style::ColorRole::Outline;
    const float alpha = !isEnabled() ? kDisabledContainerAlpha : 1.0f;
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{theme().color(role).withAlpha(alpha)};
    }
    return outline;
}

ShadowStyle Button::tokenShadow() const {
    // 只有 `Elevated` 有静止高度；`Filled`/`Tonal` 悬停时抬到 level1（MD3 的
    // `hover-container-elevation`）。禁用时一律 level0。
    if (!isEnabled()) {
        return ShadowStyle{};
    }
    const float hover = hover_.get();
    const float press = press_.get();
    switch (variant_) {
    case Variant::Elevated: {
        const ShadowStyle base = theme().elevation(style::ElevationLevel::Level1).toShadow();
        const ShadowStyle hovered = theme().elevation(style::ElevationLevel::Level2).toShadow();
        // 按下回到 level1：按下的进度把悬停的高度抵消掉。
        const float raised = hover * (1.0f - press);
        return blendShadow(base, hovered, raised);
    }
    case Variant::Filled:
    case Variant::Tonal: {
        const ShadowStyle base = theme().elevation(style::ElevationLevel::Level0).toShadow();
        const ShadowStyle hovered = theme().elevation(style::ElevationLevel::Level1).toShadow();
        return blendShadow(base, hovered, hover * (1.0f - press));
    }
    case Variant::Outlined:
    case Variant::Text:
        return ShadowStyle{};
    }
    return ShadowStyle{};
}

TextLayout Button::labelLayout(float width) const {
    const style::TypeStyle& label = theme().typography(style::TypeScale::LabelLarge);
    TextStyle style;
    style.font = resolveFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground();
    return TextLayout::create(text_, style, width, dpiScale());
}

Size Button::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    if (content().isValid()) {
        // A content child brings its own size; the button only guarantees its minimum.
        desired = ContentControl::measure(availableSize);
    } else {
        // A label asks for its own width and only shrinks when the button is squeezed.
        // `TextLayout` reports the width it was given as its box width, so the natural
        // width comes from a layout built without a width limit.
        const TextLayout natural = labelLayout(0.0f);
        const float bounded = std::isfinite(inner.width) ? inner.width : 0.0f;
        const float inset = 2.0f * horizontalPadding();
        const float available =
            bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), available);
        desired = Size{labelWidth + inset,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

std::optional<Color> Button::overlayColor() const {
    // 状态层与标签同色（`md.comp.*-button.*-state-layer-color`）：填充式用 `on-primary`，
    // 色调式 `on-secondary-container`，描边/文字/抬升用 `primary`。
    return theme().color(stateLayerRole());
}

void Button::paintRipple(PaintContext& context, const Shape& bounds) const {
    const float fade = std::clamp(rippleFade_.get(), 0.0f, 1.0f);
    if (!(fade > 0.0f)) {
        return;
    }
    const Rect box = localBounds();
    if (box.width <= 0.0f || box.height <= 0.0f) {
        return;
    }
    const std::optional<Color> tint = overlayColor();
    if (!tint.has_value()) {
        return;
    }
    // 起始半径按长边的 20%，最终盖住对角线与软边——与 Material Web 的 ripple 同算法。
    const float maxDim = (std::max)(box.width, box.height);
    const float initial = maxDim * kRippleInitialScale;
    const float softEdge = (std::max)(maxDim * kRippleSoftEdgeRatio, kRippleSoftEdgeMinimum);
    const float diagonal = std::sqrt(box.width * box.width + box.height * box.height);
    const float target = diagonal + kRipplePadding + softEdge;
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

void Button::paintFocusRingMd3(PaintContext& context) const {
    const float progress = std::clamp(focusRing_.get(), 0.0f, 1.0f);
    if (!(progress > 0.0f)) {
        return;
    }
    // 脉冲：前 1/4 从 0 涨到 8 DIP，后 3/4 回落到 3 DIP（`md-focus-ring` 的两条关键帧）。
    const float width = progress < 0.25f
                            ? kFocusRingActiveWidth * (progress / 0.25f)
                            : kFocusRingActiveWidth +
                                  (kFocusRingWidth - kFocusRingActiveWidth) *
                                      ((progress - 0.25f) / 0.75f);
    if (width <= 0.0f) {
        return;
    }
    // 环在容器之外 2 DIP：用外扩过的同一药丸轮廓描边，颜色取 `secondary`。
    // 注意 `rectShape()` 用 `edgeInsets` 表达原点，负坐标会被夹回 0，因此这里先画在
    // 原点再整体平移，环才真的落在容器外面。
    const Rect box = localBounds();
    const float full = theme().cornerRadius(style::ShapeScale::Full,
                                            (std::min)(box.width, box.height));
    const Shape shape =
        rectShape(Rect{0.0f, 0.0f, box.width + 2.0f * kFocusRingOffset,
                       box.height + 2.0f * kFocusRingOffset},
                  CornerRadii::uniform(full + kFocusRingOffset),
                  resolveCornerSmoothing(CornerSmoothing{}))
            .transformed(Transform2D::translation(
                Point{-kFocusRingOffset, -kFocusRingOffset}));
    StrokeStyle stroke;
    stroke.width = width;
    stroke.brush = SolidBrush{theme().color(style::ColorRole::Secondary)};
    context.drawShape(shape, Brush{}, stroke);
}

void Button::paint(PaintContext& context) {
    const Shape bounds = surface();
    // 高度层级先画：阴影必须压在容器**下面**，否则会把按钮自己涂暗。
    // `Elevated` 常驻 level1、悬停 level2；填充/色调悬停抬到 level1，两者都按进度插值，
    // 因此抬升是过渡而不是跳变。显式 `shadow()` 仍然优先。
    const ShadowStyle shadow = resolveShadow(tokenShadow());
    if (!shadow.isEmpty()) {
        context.drawShadow(bounds, shadow);
    }
    const Brush container = resolvedBackground();
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    // 状态蒙版：悬停用整块 8% 蒙版（MD3 的 hover state layer）；按下交给水波纹，
    // 不再有整块蒙版——那是 M2 的做法。焦点也用状态层（12%）。
    if (const std::optional<Color> overlay = overlayColor(); overlay.has_value()) {
        const auto mask = [&context, &bounds, &overlay](float progress, float alpha) {
            if (progress > 0.0f) {
                context.drawShape(bounds, SolidBrush{overlay->withAlpha(alpha * progress)});
            }
        };
        mask(hover_.get(), kHoverAlpha);
        mask(focus_.get(), kFocusAlpha);
    }
    // 水波纹画在容器之上、内容之下，并按药丸轮廓裁剪。
    paintRipple(context, bounds);
    // 变体给的轮廓（目前只有描边式有）；显式 `border` 覆盖它。
    const BorderStyle border = resolveBorderStyle(tokenBorder());
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    // MD3 焦点环：容器外 2 DIP 的 `secondary` 环，宽度按脉冲曲线回落。
    paintFocusRingMd3(context);
    if (!text_.empty()) {
        const Rect inner = innerBox(contentSlot(), horizontalPadding());
        // Centring needs the ink width, not the box width: a layout built with a width
        // limit reports that limit as its width, so the text's own width comes from an
        // unconstrained layout. When the label does not fit, the constrained layout
        // fills the box and starts at its left edge.
        const TextLayout label = labelLayout(inner.width);
        const float inkWidth = (std::min)(labelLayout(0.0f).width(), inner.width);
        const Point origin{inner.x + (inner.width - inkWidth) * 0.5f,
                           inner.y + (std::max)((inner.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin, resolvedForeground());
    }
}

void Button::performClick() {
    if (!isEnabled()) {
        return;
    }
    if (click_) {
        RoutedEventArgs args;
        args.source = this;
        args.target = this;
        args.phase = RoutingPhase::Target;
        click_(args);
    }
}

void Button::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    // 悬停是"指针在不在"的问题，按下是"捕获在谁手里"的问题，两者属于同一组互斥状态，
    // 因此在这里翻译成组内状态，绘制那边只认状态。
    if (args.action == PointerAction::Enter) {
        states_.goToState(isPressed() ? CommonState::Pressed : CommonState::PointerOver);
        return;
    }
    if (args.action == PointerAction::Leave) {
        states_.goToState(CommonState::Normal);
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        // Consumed so an ancestor does not start a drag from a press on the button.
        args.handled = true;
        states_.goToState(CommonState::Pressed);
        // 水波纹从按压点长出来，而不是整块蒙版淡入。
        startRipple(args.position);
        return;
    }
    if (args.action == PointerAction::Up) {
        // The router sends the release to the capture target; the local point decides
        // whether the press ended on the button.
        const bool inside = localBounds().contains(args.position);
        states_.goToState(inside ? CommonState::PointerOver : CommonState::Normal);
        fadeRipple();
        if (inside) {
            performClick();
        }
        args.handled = true;
    }
}

void Button::onFocusChanged(FocusEventArgs& args) {
    ContentControl::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
}

void Button::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        performClick();
        args.handled = true;
    }
}

std::shared_ptr<const detail::ElementPayload> Button::snapshotPayload() const {
    auto payload = std::make_shared<detail::ButtonPayload>();
    payload->onClick = click_;
    return payload;
}

void Button::applyElement(const detail::ElementPayload& payload) {
    if (const auto* button = dynamic_cast<const detail::ButtonPayload*>(&payload)) {
        onClick(button->onClick);
    }
}

void Button::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    // The control supplies the meaning of "acted on": a declared command is a click.
    onClick([command](const RoutedEventArgs&) { command(); });
}

void Button::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, TextKey, text_);
    addProperty(properties, VariantKey, variant_);
}

} // namespace jewel
