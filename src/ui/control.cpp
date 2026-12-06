#include <jewel/ui/control.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>
#include <vector>

#include "ui/animation_internal.hpp"
#include "ui/behaviors/behavior_collection.hpp"
#include "ui/input_internal.hpp"
#include "ui/templates/template_instantiation.hpp"

namespace jewel {

Control::Control(Dispatcher& dispatcher) : Widget(dispatcher) {}

Control::~Control() {
    // Remaining behaviors see their control go away, mirroring detach(). The handles
    // their owners still hold go inert once this control is gone.
    for (AttachedBehavior& entry : behaviors_) {
        if (entry.behavior) {
            entry.behavior->onDetached(*this);
        }
    }
}

bool Control::isPointerOver() const {
    const InputRouter* router = detail::InputAccess::router(*this);
    if (router == nullptr) {
        return false;
    }
    // Hovering a descendant counts: a button whose label is hit-test transparent is
    // still hovered when the pointer is on the label's pixels.
    for (const Widget* node = router->hovered(); node != nullptr; node = node->parent()) {
        if (node == this) {
            return true;
        }
    }
    return false;
}

bool Control::isPressed() const {
    const InputRouter* router = detail::InputAccess::router(*this);
    return router != nullptr && router->captured() == this;
}

ControlState Control::controlState() const {
    if (!enabled_) {
        return ControlState::Disabled;
    }
    if (isPressed()) {
        return ControlState::Pressed;
    }
    if (isPointerOver()) {
        return ControlState::PointerOver;
    }
    if (focused_) {
        return ControlState::Focused;
    }
    return ControlState::Normal;
}

Shape Control::hitGeometry() const {
    const Shape& explicitShape = hitTestShape();
    return explicitShape.isEmpty() ? surfaceGeometry() : explicitShape;
}

namespace {

// 状态层目标：按下与悬停各自取主题 token，其余状态没有状态层。
float stateLayerTargetFor(const Theme& theme, ControlState state) {
    switch (state) {
    case ControlState::Pressed:
        return theme.stateLayerOpacity(style::StateLayer::Pressed);
    case ControlState::PointerOver:
        return theme.stateLayerOpacity(style::StateLayer::Hover);
    case ControlState::Focused:
    case ControlState::Disabled:
    case ControlState::Normal:
    case ControlState::Checked:
    case ControlState::Indeterminate:
        break;
    }
    return 0.0f;
}

} // namespace

namespace detail {

namespace {

// 测试用的时钟偏移：控件动画据此在虚拟时间里前进，生产环境恒为零。
thread_local FrameDuration animationClockOffset{};

// 正在过渡的控件。弱引用：控件被卸载或销毁后条目自动失效。
std::vector<WeakRef<Widget>>& animatingControls() {
    static thread_local std::vector<WeakRef<Widget>> registry;
    return registry;
}

} // namespace

FrameTimePoint animationNow() {
    return FrameClock::now() + animationClockOffset;
}

void advanceAnimationClock(float seconds) {
    animationClockOffset += std::chrono::duration_cast<FrameDuration>(
        std::chrono::duration<double>(static_cast<double>(seconds)));
}

void registerStateLayerAnimation(Control& control) {
    std::vector<WeakRef<Widget>>& registry = animatingControls();
    for (const WeakRef<Widget>& entry : registry) {
        if (entry.lock().get() == &control) {
            return;
        }
    }
    registry.push_back(control.weakSelf());
}

bool advanceControlAnimations() {
    std::vector<WeakRef<Widget>>& registry = animatingControls();
    bool requested = false;
    std::size_t kept = 0;
    for (std::size_t index = 0; index < registry.size(); ++index) {
        const Ref<Widget> widget = registry[index].lock();
        auto* control = widget != nullptr ? dynamic_cast<Control*>(widget.get()) : nullptr;
        if (control == nullptr) {
            continue;
        }
        // 这一帧画的是当前采样值；不透明度是烘进显示列表的，所以必须重录一次。
        control->invalidatePaint();
        requested = true;
        if (control->isStateLayerAnimating()) {
            registry[kept++] = registry[index];
        }
    }
    registry.resize(kept);
    return requested;
}

} // namespace detail

void Control::updateStateLayerTarget() {
    const float current = stateLayerOpacity();
    const float target = stateLayerTargetFor(theme(), controlState());
    if (target == stateLayerTarget_) {
        return;
    }
    // 淡入用减速曲线、淡出用加速曲线：与 MD3 状态层的进出方向一致。
    const style::MotionSpec spec =
        theme().motion(target > current ? style::MotionToken::StandardDecelerate
                                        : style::MotionToken::StandardAccelerate);
    stateLayerFrom_ = current;
    stateLayerTo_ = target;
    stateLayerTarget_ = target;
    stateLayerStart_ = detail::animationNow();
    stateLayerDuration_ = static_cast<double>(spec.duration.count()) / 1000.0;
    stateLayerEasing_ = anim::Easing{spec.easing.x1, spec.easing.y1, spec.easing.x2, spec.easing.y2};
    detail::registerStateLayerAnimation(*this);
    // 过渡中的值每帧都不同，显示列表要跟着重录；这块半透明图形本来就是要画出来的。
    invalidatePaint();
}

float Control::stateLayerOpacity() const noexcept {
    if (stateLayerDuration_ <= 0.0) {
        return stateLayerTo_;
    }
    const double elapsed =
        std::chrono::duration<double>(detail::animationNow() - stateLayerStart_).count();
    const double progress = std::min(elapsed / stateLayerDuration_, 1.0);
    if (progress >= 1.0) {
        return stateLayerTo_;
    }
    return stateLayerFrom_ +
           (stateLayerTo_ - stateLayerFrom_) * stateLayerEasing_(static_cast<float>(progress));
}

bool Control::isStateLayerAnimating() const noexcept {
    if (stateLayerDuration_ <= 0.0) {
        return false;
    }
    const double elapsed =
        std::chrono::duration<double>(detail::animationNow() - stateLayerStart_).count();
    return elapsed < stateLayerDuration_;
}

Control& Control::enabled(bool value) {
    return static_cast<Control&>(setProperty(EnabledKey, value));
}

void Control::writeEnabled(bool value) {
    if (enabled_ == value) {
        return;
    }
    enabled_ = value;
    // A disabled control is not interactive and its visuals depend on the flag, so
    // the recording moves; hit testing and focus skip it from here on.
    invalidatePaint();
}

Control& Control::tabIndex(int value) {
    return static_cast<Control&>(setProperty(TabIndexKey, value));
}

void Control::writeTabIndex(int value) {
    if (tabIndex_ == value) {
        return;
    }
    tabIndex_ = value;
    // Tab order is read by the focus manager, nothing to invalidate.
}

Control& Control::focusable(bool value) {
    return static_cast<Control&>(setProperty(FocusableKey, value));
}

void Control::writeFocusable(bool value) {
    focusable_ = value;
}

Control& Control::focusOnPress(bool value) {
    return static_cast<Control&>(setProperty(FocusOnPressKey, value));
}

void Control::writeFocusOnPress(bool value) {
    // 只读给路由器看，没有布局或绘制后果。
    focusOnPress_ = value;
}

Control& Control::name(std::string value) {
    return static_cast<Control&>(setProperty(NameKey, std::move(value)));
}

void Control::writeName(std::string value) {
    // Presentation only: nothing laid out or painted depends on it, so no invalidation.
    name_ = std::move(value);
}

Control& Control::toolTip(Element value) {
    toolTip_ = std::move(value);
    return *this;
}

Control& Control::background(Brush value) {
    return static_cast<Control&>(setProperty(BackgroundKey, std::move(value)));
}

void Control::writeBackground(Brush value) {
    if (background_ == value) {
        return;
    }
    background_ = std::move(value);
    invalidatePaint();
}

Control& Control::foreground(Brush value) {
    return static_cast<Control&>(setProperty(ForegroundKey, std::move(value)));
}

void Control::writeForeground(Brush value) {
    if (foreground_ == value) {
        return;
    }
    foreground_ = std::move(value);
    invalidatePaint();
}

Control& Control::shadow(ShadowStyle value) {
    return static_cast<Control&>(setProperty(ShadowKey, std::move(value)));
}

void Control::writeShadow(ShadowStyle value) {
    shadow_ = std::move(value);
    invalidatePaint();
}

Control& Control::elevation(style::ElevationLevel value) {
    return static_cast<Control&>(setProperty(ElevationKey, value));
}

void Control::writeElevation(style::ElevationLevel value) {
    if (elevation_ == value) {
        return;
    }
    elevation_ = value;
    invalidatePaint();
}

Control& Control::border(StrokeStyle value) {
    return static_cast<Control&>(setProperty(BorderKey, std::move(value)));
}

void Control::writeBorder(StrokeStyle value) {
    if (border_ == value) {
        return;
    }
    border_ = std::move(value);
    invalidatePaint();
}

Control& Control::borderBrush(Brush value) {
    return static_cast<Control&>(setProperty(BorderBrushKey, std::move(value)));
}

void Control::writeBorderBrush(Brush value) {
    if (borderBrush_ == value) {
        return;
    }
    borderBrush_ = std::move(value);
    invalidatePaint();
}

Control& Control::borderThickness(std::optional<Thickness> value) {
    return static_cast<Control&>(setProperty(BorderThicknessKey, std::move(value)));
}

Control& Control::borderWidth(float value) {
    const float clamped = (std::max)(value, 0.0f);
    return borderThickness(Thickness::all(clamped));
}

void Control::writeBorderThickness(std::optional<Thickness> value) {
    if (borderThickness_ == value) {
        return;
    }
    borderThickness_ = value;
    invalidatePaint();
}

Control& Control::cornerRadii(std::optional<CornerRadii> value) {
    return static_cast<Control&>(setProperty(CornerRadiiKey, std::move(value)));
}

Control& Control::cornerRadius(float value) {
    return cornerRadii(CornerRadii::uniform((std::max)(value, 0.0f)));
}

Control& Control::cornerRadius(CornerRadii value) {
    return cornerRadii(value);
}

Control& Control::cornerRadius(CornerRadii radii, float smoothing) {
    cornerRadii(radii);
    const float clamped = std::clamp(smoothing, 0.0f, 1.0f);
    cornerSmoothing(CornerSmoothing{clamped, clamped, clamped, clamped});
    return *this;
}

void Control::writeCornerRadii(std::optional<CornerRadii> value) {
    if (cornerRadii_ == value) {
        return;
    }
    cornerRadii_ = value;
    invalidatePaint();
}

Control& Control::cornerSmoothing(std::optional<CornerSmoothing> value) {
    return static_cast<Control&>(setProperty(CornerSmoothingKey, std::move(value)));
}

void Control::writeCornerSmoothing(std::optional<CornerSmoothing> value) {
    if (cornerSmoothing_ == value) {
        return;
    }
    cornerSmoothing_ = value;
    invalidatePaint();
}

Control& Control::font(Font value) {
    return static_cast<Control&>(setProperty(FontKey, std::move(value)));
}

void Control::writeFont(Font value) {
    if (font_ == value) {
        return;
    }
    font_ = std::move(value);
    invalidateMeasure();
}

Control& Control::fontFamily(std::optional<FontFamily> value) {
    return static_cast<Control&>(setProperty(FontFamilyKey, std::move(value)));
}

void Control::writeFontFamily(std::optional<FontFamily> value) {
    if (fontFamily_ == value) {
        return;
    }
    fontFamily_ = value;
    invalidateMeasure();
}

Control& Control::fontSize(std::optional<float> value) {
    return static_cast<Control&>(setProperty(FontSizeKey, std::move(value)));
}

void Control::writeFontSize(std::optional<float> value) {
    if (fontSize_ == value) {
        return;
    }
    fontSize_ = value;
    invalidateMeasure();
}

Control& Control::fontWeight(std::optional<FontWeight> value) {
    return static_cast<Control&>(setProperty(FontWeightKey, std::move(value)));
}

void Control::writeFontWeight(std::optional<FontWeight> value) {
    if (fontWeight_ == value) {
        return;
    }
    fontWeight_ = value;
    invalidateMeasure();
}

Control& Control::fontStyle(std::optional<FontStyle> value) {
    return static_cast<Control&>(setProperty(FontStyleKey, std::move(value)));
}

void Control::writeFontStyle(std::optional<FontStyle> value) {
    if (fontStyle_ == value) {
        return;
    }
    fontStyle_ = value;
    invalidateMeasure();
}

void Control::collectProperties(std::vector<PropertyEntry>& properties) const {
    Widget::collectProperties(properties);
    addProperty(properties, EnabledKey, enabled_);
    addProperty(properties, FocusableKey, focusable_);
    addProperty(properties, TabIndexKey, tabIndex_);
    addProperty(properties, BackgroundKey, background_);
    addProperty(properties, ForegroundKey, foreground_);
    addProperty(properties, BorderKey, border_);
    addProperty(properties, ShadowKey, shadow_);
    addProperty(properties, BorderBrushKey, borderBrush_);
    addProperty(properties, BorderThicknessKey, borderThickness_);
    addProperty(properties, CornerRadiiKey, cornerRadii_);
    addProperty(properties, CornerSmoothingKey, cornerSmoothing_);
    addProperty(properties, ElevationKey, elevation_);
    addProperty(properties, FontKey, font_);
    addProperty(properties, FontFamilyKey, fontFamily_);
    addProperty(properties, FontSizeKey, fontSize_);
    addProperty(properties, FontWeightKey, fontWeight_);
    addProperty(properties, FontStyleKey, fontStyle_);
}

Brush Control::resolveBackground(const Brush& tokenFill) const {
    return background_.isNone() ? tokenFill : background_;
}

Brush Control::resolveForeground(const Brush& tokenForeground) const {
    return foreground_.isNone() ? tokenForeground : foreground_;
}

StrokeStyle Control::resolveBorder(const StrokeStyle& tokenBorder) const {
    return border_.isEmpty() ? tokenBorder : border_;
}

ShadowStyle Control::resolveShadow(const ShadowStyle& tokenShadow) const {
    return shadow_.isEmpty() ? tokenShadow : shadow_;
}

ShadowStyle Control::elevationShadow() const {
    return theme().elevation(elevation_).toShadow();
}

BorderStyle Control::resolveBorderStyle(const BorderStyle& tokenBorder) const {
    // 没有任何覆盖时直接用令牌：设计语言给的边框可能带各边不同的画刷。
    if (border_.isEmpty() && borderBrush_.isNone() && !borderThickness_) {
        return tokenBorder;
    }
    BorderStyle result = tokenBorder;
    const bool hasThickness = borderThickness_.has_value();
    const bool hasBrush = !borderBrush_.isNone();
    // 四边顺序与 `BorderStyle::edge()` 一致，逐边取 `Thickness` 的对应分量。
    const std::pair<BorderEdge, float Thickness::*> edges[] = {
        {BorderEdge::Top, &Thickness::top},
        {BorderEdge::Right, &Thickness::right},
        {BorderEdge::Bottom, &Thickness::bottom},
        {BorderEdge::Left, &Thickness::left},
    };
    for (const auto& [edge, width] : edges) {
        EdgeStroke& target = result.edge(edge);
        target.width = hasThickness ? (*borderThickness_).*width : border_.width;
        target.brush = hasBrush ? borderBrush_ : border_.brush;
        target.cap = border_.cap;
        target.join = border_.join;
        target.miterLimit = border_.miterLimit;
        target.dash = border_.dash;
        target.scaling = border_.scaling;
    }
    if (cornerRadii_) {
        result.radii = *cornerRadii_;
    }
    return result;
}

CornerRadii Control::resolveCornerRadii(const CornerRadii& tokenCorners) const {
    return cornerRadii_.value_or(tokenCorners);
}

CornerSmoothing Control::resolveCornerSmoothing(const CornerSmoothing& tokenSmoothing) const {
    return cornerSmoothing_.value_or(tokenSmoothing);
}

Font Control::resolveFont(const Font& tokenFont) const {
    // 完整字体是基准（未设置时用 token），细分属性在其上逐项叠加；
    // 这一层与 Flutter 的 `TextStyle.copyWith`/`merge` 同构。
    Font resolved = font_.isValid() ? font_ : tokenFont;
    if (fontFamily_) {
        resolved = resolved.withPrimaryFamily(*fontFamily_);
    }
    if (fontSize_) {
        resolved = resolved.withSize(*fontSize_);
    }
    if (fontWeight_) {
        resolved = resolved.withWeight(*fontWeight_);
    }
    if (fontStyle_) {
        resolved = resolved.withStyle(*fontStyle_);
    }
    return resolved;
}

Control& Control::templateKey(std::string_view value) {
    return static_cast<Control&>(setProperty(TemplateKeyKey, std::string(value)));
}

void Control::writeTemplateKey(std::string value) {
    if (templateKey_ == value) {
        return;
    }
    templateKey_.assign(std::move(value));
    // The template decides the visual tree: bump the version so the reconciler (or the
    // eager application below) rebuilds the instance.
    ++templateVersion_;
    invalidateMeasure();
    if (isAttached()) {
        detail::TemplateAccess::applyTemplate(*this);
    }
}

Control& Control::templateOverride(ControlTemplate value) {
    templateOverride_ = std::move(value);
    ++templateVersion_;
    invalidateMeasure();
    // An instance lives outside the declarative snapshot, so nothing else would trigger
    // the rebuild while the control keeps its identity.
    if (isAttached()) {
        detail::TemplateAccess::applyTemplate(*this);
    }
    return *this;
}

BehaviorHandle Control::adoptBehavior(TypeId type, std::shared_ptr<Behavior> behavior) {
    AttachedBehavior entry;
    entry.id = nextBehaviorId_++;
    entry.type = type;
    entry.behavior = std::move(behavior);
    behaviors_.push_back(std::move(entry));
    return BehaviorHandle(this, entry.id);
}

void Control::detach(BehaviorHandle&& handle) {
    const std::uint64_t id = handle.release();
    detachById(id);
}

void Control::detachById(std::uint64_t id) {
    detail::BehaviorAccess::detach(*this, id);
}

bool Control::hasBehaviorType(TypeId type) const {
    if (!type.isValid()) {
        return false;
    }
    return std::any_of(behaviors_.begin(), behaviors_.end(), [type](const AttachedBehavior& entry) {
        return entry.type == type;
    });
}

} // namespace jewel
