#include <jewel/ui/controls/button.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/text/text_layout.hpp>

#include <algorithm>
#include <cmath>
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
}

void Button::applyFocusState(FocusState state) {
    const style::MotionToken token = state == FocusState::Focused
                                         ? style::MotionToken::StandardDecelerate
                                         : style::MotionToken::StandardAccelerate;
    const detail::AnimMotion motion = detail::motionOf(theme(), token);
    animate(anim::tween(focus_, state == FocusState::Focused ? 1.0f : 0.0f, motion.duration,
                        motion.easing));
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
    const float radius = theme().cornerRadius(style::ShapeScale::Full,
                                              (std::min)(bounds.width, bounds.height));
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
    // 状态蒙版是同一轮廓上的第二层半透明填充：不建图层、不改几何，两三种状态叠加就是
    // 几条普通填充，代价可以忽略。颜色跟随变体（MD3 的状态层与标签同色）。
    if (const std::optional<Color> overlay = overlayColor(); overlay.has_value()) {
        const auto mask = [&context, &bounds, &overlay](float progress, float alpha) {
            if (progress > 0.0f) {
                context.drawShape(bounds, SolidBrush{overlay->withAlpha(alpha * progress)});
            }
        };
        mask(hover_.get(), kHoverAlpha);
        mask(focus_.get(), kFocusAlpha);
        mask(press_.get(), kPressAlpha);
    }
    // 键盘焦点指示：MD3 本身只给焦点状态层，这里额外画一圈 2 DIP 的环——纯键盘用户
    // 需要比 12% 蒙版更明确的定位。颜色跟随变体，压在容器之上、标签之下。
    detail::paintFocusRing(context, *this, bounds, stateLayerRole(), focus_.get());
    // 变体给的轮廓（目前只有描边式有）；显式 `border` 覆盖它。
    const BorderStyle border = resolveBorderStyle(tokenBorder());
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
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
        return;
    }
    if (args.action == PointerAction::Up) {
        // The router sends the release to the capture target; the local point decides
        // whether the press ended on the button.
        const bool inside = localBounds().contains(args.position);
        states_.goToState(inside ? CommonState::PointerOver : CommonState::Normal);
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
