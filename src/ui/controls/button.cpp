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

// 按钮度量位于 4 DIP 网格（设计 08 §8.1 允许控件局部比例落在网格上；颜色与
// 圆角仍来自 token）。
constexpr float kHorizontalPadding = 24.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 64.0f;

// 状态蒙版强度（设计 08 §5.5 的设计参考值，不是主题 token）。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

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
// `Widget::padding`（那是属性）。
Rect innerBox(const Rect& paddingBox) {
    return Rect{paddingBox.x + kHorizontalPadding,
                paddingBox.y + kVerticalPadding,
                (std::max)(paddingBox.width - 2.0f * kHorizontalPadding, 0.0f),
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


Shape Button::surface() const {
    // A fully rounded (pill) surface: `Full` is a ratio of the shorter side.
    const Rect bounds = localBounds();
    const float radius = theme().cornerRadius(style::ShapeScale::Full,
                                              (std::min)(bounds.width, bounds.height));
    return rectShape(bounds,
                     resolveCornerRadii(CornerRadii::uniform(radius)),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

Brush Button::resolvedBackground() const {
    if (!isEnabled()) {
        // MD3 disabled container: 12% of the on-surface colour over whatever is below.
        return SolidBrush{theme().color(style::ColorRole::OnSurface).withAlpha(0.12f)};
    }
    // No property of its own: the fill is the token, unless the control is overridden.
    return resolveBackground(theme().brush(style::ColorRole::Primary));
}

Brush Button::resolvedForeground() const {
    if (!isEnabled()) {
        return SolidBrush{theme().color(style::ColorRole::OnSurface).withAlpha(0.38f)};
    }
    return resolveForeground(theme().brush(style::ColorRole::OnPrimary));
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
        const float available = bounded > 0.0f
                                    ? (std::max)(bounded - 2.0f * kHorizontalPadding, 0.0f)
                                    : natural.width();
        const float labelWidth = (std::min)(natural.width(), available);
        desired = Size{labelWidth + 2.0f * kHorizontalPadding,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

std::optional<Color> Button::overlayColor() const {
    const Brush foreground = resolvedForeground();
    if (const std::optional<Color> flat = foreground.flatColor(); flat.has_value()) {
        return flat;
    }
    return theme().color(style::ColorRole::OnSurface);
}

void Button::paint(PaintContext& context) {
    const Shape bounds = surface();
    context.drawShape(bounds, resolvedBackground());
    // 状态蒙版是同一轮廓上的第二层半透明填充：不建图层、不改几何，两三种状态叠加就是
    // 几条普通填充，代价可以忽略。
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
    // 焦点环画在填充之上，标签仍然压在最上层。
    detail::paintFocusRing(context, *this, bounds, style::ColorRole::OnPrimary, focus_.get());
    // An outlined variant is just an override away; the control keeps no border of
    // its own, so the two never fight. Per-edge thickness keeps working here too.
    const BorderStyle border = resolveBorderStyle(BorderStyle{});
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    if (!text_.empty()) {
        const Rect inner = innerBox(contentSlot());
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
}

} // namespace jewel
