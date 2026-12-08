#include <jewel/ui/controls/toggle_switch.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>
#include <utility>

#include "ui/controls/control_paint.hpp"
#include "ui/element_payloads.hpp"


namespace jewel {

namespace {

// MD3 开关度量，位于 4 DIP 网格。
constexpr float kTrackWidth = 52.0f;
constexpr float kTrackHeight = 32.0f;
constexpr float kKnobSize = 24.0f;
// 按下时滑块放大，MD3 用它表达"这一下会生效"；放大后仍保持同样的内缩。
constexpr float kKnobGrowth = 4.0f;
constexpr float kKnobInset = 4.0f;
constexpr float kOutlineWidth = 2.0f;

// 状态蒙版强度（设计 08 §5.5 的设计参考值，不是主题 token）。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

const char* nameOf(ToggleSwitch::CommonState state) noexcept {
    switch (state) {
    case ToggleSwitch::CommonState::Normal:
        return "Normal";
    case ToggleSwitch::CommonState::PointerOver:
        return "PointerOver";
    case ToggleSwitch::CommonState::Pressed:
        return "Pressed";
    }
    return "Normal";
}

const char* nameOf(ToggleSwitch::FocusState state) noexcept {
    return state == ToggleSwitch::FocusState::Focused ? "Focused" : "Unfocused";
}

const char* nameOf(ToggleSwitch::CheckState state) noexcept {
    return state == ToggleSwitch::CheckState::On ? "On" : "Off";
}

// 画刷退化成纯色；渐变等无法比较的颜色改用中性兜底，避免绘制出错误的单色。
Color flatOf(const Brush& brush, const Color& fallback) {
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return *flat;
    }
    return fallback;
}

} // namespace

ToggleSwitch::ToggleSwitch(Dispatcher& dispatcher) : Control(dispatcher) {}

VisualStateManager ToggleSwitch::buildStates() {
    // 三组互不干扰：悬停/按下、焦点、勾选可以同时成立，进入动作写的是"这个状态该是什么样"。
    return VisualStateManager::builder("ToggleSwitch")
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
        .group(StateGroupDecl<CheckState>("CheckStates", CheckState::Off)
                   .names([](CheckState state) { return std::string(nameOf(state)); })
                   .onEnter(CheckState::Off, [this] { applyCheckState(CheckState::Off); })
                   .onEnter(CheckState::On, [this] { applyCheckState(CheckState::On); }))
        .onChange([this] { invalidatePaint(); })
        .build();
}

void ToggleSwitch::applyCommonState(CommonState state) {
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

void ToggleSwitch::applyFocusState(FocusState state) {
    const style::MotionToken token = state == FocusState::Focused
                                         ? style::MotionToken::StandardDecelerate
                                         : style::MotionToken::StandardAccelerate;
    const detail::AnimMotion motion = detail::motionOf(theme(), token);
    animate(anim::tween(focus_, state == FocusState::Focused ? 1.0f : 0.0f, motion.duration,
                        motion.easing));
}

void ToggleSwitch::applyCheckState(CheckState state) {
    // 选中是"值移到新的静止位置"，两个方向都用标准减速，手感对称。
    const detail::AnimMotion motion =
        detail::motionOf(theme(), style::MotionToken::StandardDecelerate);
    animate(anim::tween(on_, state == CheckState::On ? 1.0f : 0.0f, motion.duration,
                        motion.easing));
}

Color ToggleSwitch::trackColor() const {
    const Theme& theme = this->theme();
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color off = flatOf(resolveBackground(theme.brush(style::ColorRole::SurfaceContainerHighest)),
                            fallback);
    const Color on = flatOf(resolveBackground(theme.brush(style::ColorRole::Primary)), fallback);
    return anim::Lerp<Color>{}(off, on, on_.get());
}

Color ToggleSwitch::knobColor() const {
    const Theme& theme = this->theme();
    const Color fallback = theme.color(style::ColorRole::OnSurface);
    const Color off = flatOf(resolveForeground(theme.brush(style::ColorRole::Outline)), fallback);
    const Color on = flatOf(resolveForeground(theme.brush(style::ColorRole::OnPrimary)), fallback);
    return anim::Lerp<Color>{}(off, on, on_.get());
}

ToggleSwitch& ToggleSwitch::checked(bool value) {
    setProperty(CheckedKey, value);
    return *this;
}

void ToggleSwitch::writeChecked(bool value) {
    if (checked_ == value) {
        return;
    }
    checked_ = value;
    // 首次挂载前的程序化取值直接落位：控件还没上屏，不需要看着它滑过去。
    if (!isLoaded()) {
        on_.set(value ? 1.0f : 0.0f);
    }
    states_.goToState(value ? CheckState::On : CheckState::Off);
    invalidatePaint();
}

void ToggleSwitch::toggle() {
    checked(!checked_);
    if (toggled_) {
        toggled_(checked_);
    }
}

ToggleSwitch& ToggleSwitch::onToggled(ToggleHandler handler) {
    toggled_ = std::move(handler);
    return *this;
}

Shape ToggleSwitch::trackShape() const {
    const Rect bounds = localBounds();
    const float radius = theme().cornerRadius(style::ShapeScale::Full,
                                              (std::min)(bounds.width, bounds.height));
    return rectShape(bounds,
                     resolveCornerRadii(CornerRadii::uniform(radius)),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

Shape ToggleSwitch::knobShape() const {
    const Rect bounds = localBounds();
    // 滑块以**静止状态的圆心**为锚点：位置由选中进度在两端圆心之间插值，按下放大时向两侧
    // 同时长（而不是从一侧顶出去）。放大后内缩会从 4 DIP 收到 2 DIP，这正是 MD3 的表达。
    const float inset = kKnobInset;
    const float travel = (std::max)(bounds.width - 2.0f * inset - kKnobSize, 0.0f);
    const float centerX = inset + kKnobSize * 0.5f + travel * on_.get();
    const float size = kKnobSize + kKnobGrowth * press_.get();
    const float x = centerX - size * 0.5f;
    const float y = (bounds.height - size) * 0.5f;
    return rectShape(Rect{x, y, size, size}, CornerRadii::uniform(size * 0.5f),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

Size ToggleSwitch::measure(Size availableSize) {
    (void)availableSize;
    return Size{kTrackWidth, kTrackHeight};
}

void ToggleSwitch::paint(PaintContext& context) {
    const Theme& theme = this->theme();
    const Shape track = trackShape();
    const Shape knob = knobShape();
    const float on = on_.get();

    if (!isEnabled()) {
        // Disabled: 12% track, 38% knob, like the MD3 disabled container.
        context.drawShape(
            track, SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.12f)});
        context.drawShape(knob,
                          SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.38f)});
        return;
    }

    context.drawShape(track, SolidBrush{trackColor()});
    // 状态蒙版叠在轨道上，颜色取滑块那一侧的对比色：关时压暗浅色轨道，开时提亮主色轨道。
    const Color overlay = knobColor();
    const auto mask = [&context, &track, &overlay](float progress, float alpha) {
        if (progress > 0.0f) {
            context.drawShape(track, SolidBrush{overlay.withAlpha(alpha * progress)});
        }
    };
    mask(hover_.get(), kHoverAlpha);
    mask(focus_.get(), kFocusAlpha);
    mask(press_.get(), kPressAlpha);
    // 未选中的描边随选中进度淡出：开状态没有轮廓。
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        EdgeStroke& target = outline.edge(edge);
        target.width = kOutlineWidth;
        target.brush = theme.brush(style::ColorRole::Outline).withOpacity(1.0f - on);
    }
    const BorderStyle border = resolveBorderStyle(outline);
    if (on < 1.0f && !border.isEmpty()) {
        context.drawBorder(track, border);
    }
    // 焦点环画在轨道上。
    detail::paintFocusRing(context, *this, track, style::ColorRole::Primary, focus_.get());
    context.drawShape(knob, SolidBrush{knobColor()});
}

void ToggleSwitch::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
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
        args.handled = true;
        states_.goToState(CommonState::Pressed);
        return;
    }
    if (args.action == PointerAction::Up) {
        const bool inside = localBounds().contains(args.position);
        states_.goToState(inside ? CommonState::PointerOver : CommonState::Normal);
        if (inside) {
            toggle();
        }
        args.handled = true;
    }
}

void ToggleSwitch::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        toggle();
        args.handled = true;
    }
}

void ToggleSwitch::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    // 祖先也会收到这个事件，因此读自己的焦点标志而不是事件里的方向。
    states_.goToState(isFocused() ? FocusState::Focused : FocusState::Unfocused);
}

void ToggleSwitch::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onToggled([command](bool) { command(); });
}

void ToggleSwitch::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, CheckedKey, checked_);
}

std::shared_ptr<const detail::ElementPayload> ToggleSwitch::snapshotPayload() const {
    // Handlers are behaviour, not data: a key cannot compare `std::function`, so the
    // callback travels in the payload while every observable value lives in a key.
    auto payload = std::make_shared<detail::ToggleSwitchPayload>();
    payload->onToggled = toggled_;
    return payload;
}

void ToggleSwitch::applyElement(const detail::ElementPayload& payload) {
    if (const auto* toggle = dynamic_cast<const detail::ToggleSwitchPayload*>(&payload)) {
        onToggled(toggle->onToggled);
    }
}

} // namespace jewel
