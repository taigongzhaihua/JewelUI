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

// MD3 开关度量，位于 4 DIP 网格（material-web 的 md-comp-switch v0_192）：
// 轨道 52×32、outline 2 DIP；滑块未选中 16 DIP（内缩 8）、选中 24 DIP（内缩 4）、
// 按下两种状态都放大到 28 DIP；状态层是压在滑块下面的 40 DIP 圆，不铺满轨道。
constexpr float kTrackWidth = 52.0f;
constexpr float kTrackHeight = 32.0f;
// MD3 的 touch-target-size 是 48：控件本体比轨道大一圈，40 DIP 的状态层圆因此完整落在
// 控件内部（不会被控件边界切掉），命中区域也达到 48 的无障碍下限。水平方向同样留出
// `kHaloMargin`，圆在未选中时正好贴着左边缘。
constexpr float kTouchHeight = 48.0f;
constexpr float kHaloMargin = 4.0f;
constexpr float kKnobSizeOff = 16.0f;
constexpr float kKnobSizeOn = 24.0f;
constexpr float kKnobSizePressed = 28.0f;
constexpr float kKnobInsetOff = 8.0f;
constexpr float kKnobInsetOn = 4.0f;
constexpr float kOutlineWidth = 2.0f;
constexpr float kStateLayerSize = 40.0f;

// 状态层强度：md-sys-state 的 hover 8%、focus 12%、pressed 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kFocusAlpha = 0.12f;
constexpr float kPressAlpha = 0.12f;

// 焦点环沿轨道外扩 3.5 DIP（与按钮同一个取舍）：带宽 2..5 DIP，与轨道自己的 2 DIP
// 轮廓之间留出 1 DIP，两条边也都落在整设备像素上。水平方向会伸出控件本体 1 DIP——
// 控件不裁剪，命中与失效区域都按描边宽度扩张过，因此无碍。
constexpr float kFocusRingOffset = 3.5f;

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
    // 焦点环与按钮同一套：只做"出现"，失焦直接消失。
    if (state == FocusState::Focused) {
        animate(detail::md3FocusRingPulse(theme(), focusRing_));
    } else {
        animate(detail::md3FocusRingHide(focusRing_));
    }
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
    // 显式前景覆盖就是滑块的颜色，交互时不再改色。
    const Brush& explicitForeground = foreground();
    if (!explicitForeground.isNone()) {
        return flatOf(explicitForeground, fallback);
    }
    // 交互中滑块换成"活动色"：未选中 on-surface-variant、选中 primary-container（MD3 的
    // *-hover/focus/pressed-handle-color，三者同色，因此取最强的那一个插值）。
    const float active = (std::max)({hover_.get(), focus_.get(), press_.get()});
    const Color idleOff = flatOf(theme.brush(style::ColorRole::Outline), fallback);
    const Color activeOff = flatOf(theme.brush(style::ColorRole::OnSurfaceVariant), fallback);
    const Color idleOn = flatOf(theme.brush(style::ColorRole::OnPrimary), fallback);
    const Color activeOn = flatOf(theme.brush(style::ColorRole::PrimaryContainer), fallback);
    const Color off = anim::Lerp<Color>{}(idleOff, activeOff, active);
    const Color on = anim::Lerp<Color>{}(idleOn, activeOn, active);
    return anim::Lerp<Color>{}(off, on, on_.get());
}

float ToggleSwitch::stateLayerOpacity() const {
    // 三层取最大值而不是相加：按下的同时必然悬停，相加会画出 MD3 里没有的深色。
    return (std::max)({kHoverAlpha * hover_.get(), kFocusAlpha * focus_.get(),
                       kPressAlpha * press_.get()});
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

Rect ToggleSwitch::trackRect() const {
    const Rect bounds = localBounds();
    // 控件本体比轨道大一圈：上下留给 40 DIP 的状态层圆（48 的触摸目标），左右各留
    // `kHaloMargin`，圆在未选中时正好贴着控件左边缘，不会被边界切掉。
    const float height = (std::min)(kTrackHeight, bounds.height);
    const float width = (std::max)(bounds.width - 2.0f * kHaloMargin, 0.0f);
    return Rect{kHaloMargin, (bounds.height - height) * 0.5f, width, height};
}

Shape ToggleSwitch::trackShape() const {
    const Rect track = trackRect();
    const float radius =
        theme().cornerRadius(style::ShapeScale::Full, (std::min)(track.width, track.height));
    return rectShape(track, resolveCornerRadii(CornerRadii::uniform(radius)),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

float ToggleSwitch::knobCenterX() const {
    const Rect track = trackRect();
    // 圆心先按"静止尺寸"在两端之间插值（未选中 8+8、选中 4+12），再按尺寸向两侧各扩半径：
    // 因此放大以圆心为锚，位置与尺寸互不干扰。
    const float centerOff = track.x + kKnobInsetOff + kKnobSizeOff * 0.5f;
    const float centerOn =
        (std::max)(track.x + track.width - kKnobInsetOn - kKnobSizeOn * 0.5f, centerOff);
    return centerOff + (centerOn - centerOff) * on_.get();
}

float ToggleSwitch::knobSize() const {
    const float resting = kKnobSizeOff + (kKnobSizeOn - kKnobSizeOff) * on_.get();
    // 按下时两种状态都放大到同一个直径，因此未选中长得更多（16 → 28，选中只有 24 → 28）。
    return resting + (kKnobSizePressed - resting) * press_.get();
}

Shape ToggleSwitch::knobShape() const {
    const float size = knobSize();
    const float centerX = knobCenterX();
    const float y = (localBounds().height - size) * 0.5f;
    return rectShape(Rect{centerX - size * 0.5f, y, size, size},
                     CornerRadii::uniform(size * 0.5f),
                     resolveCornerSmoothing(CornerSmoothing{}));
}

Shape ToggleSwitch::surfaceGeometry() const {
    return rectShape(localBounds(), CornerRadii{});
}

Size ToggleSwitch::measure(Size availableSize) {
    (void)availableSize;
    return Size{kTrackWidth + 2.0f * kHaloMargin, kTouchHeight};
}

void ToggleSwitch::paint(PaintContext& context) {
    const Theme& theme = this->theme();
    const Shape track = trackShape();
    const float on = on_.get();

    if (!isEnabled()) {
        // 禁用：轨道是 12% 的中性色；未选中滑块 38% 中性色，选中滑块是实心 surface
        // （MD3 的 disabled-selected-handle 不降透明度）。
        context.drawShape(
            track, SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.12f)});
        const Color knob = on >= 0.5f
                               ? theme.color(style::ColorRole::Surface)
                               : theme.color(style::ColorRole::OnSurface).withAlpha(0.38f);
        context.drawShape(knobShape(), SolidBrush{knob});
        return;
    }

    // 轨道只跟选中状态有关：MD3 的 hover/focus/pressed 轨道色与静止态相同。
    context.drawShape(track, SolidBrush{trackColor()});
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
    // 状态层是滑块下面的 40 DIP 圆（MD3 的 state-layer-size/shape），不铺满轨道：颜色按
    // 选中状态取 on-surface/primary，强度取当前交互状态的目标值（取最大，不叠加）。
    const float layer = stateLayerOpacity();
    if (layer > 0.0f) {
        const float centerX = knobCenterX();
        const float centerY = localBounds().height * 0.5f;
        const float radius = kStateLayerSize * 0.5f;
        const Shape halo =
            rectShape(Rect{centerX - radius, centerY - radius, kStateLayerSize, kStateLayerSize},
                      CornerRadii::uniform(radius), CornerSmoothing{});
        const Color color = anim::Lerp<Color>{}(
            theme.color(style::ColorRole::OnSurface), theme.color(style::ColorRole::Primary), on);
        context.drawShape(halo, SolidBrush{color.withAlpha(layer)});
    }
    // MD3 焦点环：沿轨道外扩，环跟随的是轨道那一条轮廓（与按钮同一份实现）。
    detail::paintMd3FocusRing(context, theme, track, kFocusRingOffset, focusRing_.get());
    context.drawShape(knobShape(), SolidBrush{knobColor()});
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
