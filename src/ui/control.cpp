#include <jewel/ui/control.hpp>

#include <jewel/animation/scheduler.hpp>

#include <algorithm>
#include <chrono>
#include <initializer_list>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "ui/behaviors/behavior_collection.hpp"
#include "ui/input_internal.hpp"
#include "ui/property_snapshot.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

// 模板副本共享元素与绑定描述；重复协调同一份声明时不能卸载已挂载的内容。
struct TemplateOverrideValue {
    ControlTemplate value;

    bool operator==(const TemplateOverrideValue& other) const {
        return value.content() == other.value.content() &&
               std::ranges::equal(value.bindings(), other.value.bindings()) &&
               std::ranges::equal(value.parts(), other.value.parts(),
                                  [](const TemplatePart& a, const TemplatePart& b) {
                                      return a.name == b.name && a.type == b.type &&
                                             a.required == b.required;
                                  });
    }
};

} // namespace

Control::Control(Dispatcher& dispatcher) : Widget(dispatcher) {}

Control::~Control() {
    // 先摘下整表，再通知，避免回调重入时重复分离或向析构中的控件附加行为。
    nextBehaviorId_ = 0;
    const auto remaining = std::exchange(behaviors_, {});
    for (const auto& entry : remaining) {
        entry.behavior->onDetached(*this);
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

anim::AnimationHandle Control::animate(anim::Animation animation,
                                       anim::AnimationOptions options) {
    anim::AnimationScheduler* scheduler = animationScheduler();
    if (scheduler == nullptr) {
        // 还没有得到时钟（控件没挂进窗口）：直接落到终点。循环动画没有终点，跳过。
        const anim::Duration duration = animation.duration();
        if (duration != anim::Duration::max()) {
            animation.sampleFinal(duration);
        }
        return {};
    }
    // 句柄是播放状态的唯一所有者，丢开就停；控件因此把它们留在自己身上，播完再清理。
    animations_.erase(std::remove_if(animations_.begin(), animations_.end(),
                                     [](const anim::AnimationHandle& handle) {
                                         const anim::PlayState state = handle.state();
                                         return state == anim::PlayState::Completed ||
                                                state == anim::PlayState::Stopped;
                                     }),
                      animations_.end());
    animations_.push_back(scheduler->start(std::move(animation), options));
    return animations_.back();
}

Control& Control::enabled(bool value) {
    return static_cast<Control&>(setProperty(EnabledProperty, value));
}

void Control::writeEnabled(bool value) {
    if (enabled_ == value) {
        return;
    }
    enabled_ = value;
    // A disabled control is not interactive and its visuals depend on the flag, so
    // the recording moves; hit testing and focus skip it from here on.
    invalidatePaint();
    onEnabledChanged(enabled_);
}

Control& Control::tabIndex(int value) {
    return static_cast<Control&>(setProperty(TabIndexProperty, value));
}

void Control::writeTabIndex(int value) {
    if (tabIndex_ == value) {
        return;
    }
    tabIndex_ = value;
    // Tab order is read by the focus manager, nothing to invalidate.
}

Control& Control::focusable(bool value) {
    return static_cast<Control&>(setProperty(FocusableProperty, value));
}

void Control::writeFocusable(bool value) {
    focusable_ = value;
}

Control& Control::focusOnPress(bool value) {
    return static_cast<Control&>(setProperty(FocusOnPressProperty, value));
}

void Control::writeFocusOnPress(bool value) {
    // 只读给路由器看，没有布局或绘制后果。
    focusOnPress_ = value;
}

Control& Control::name(std::string value) {
    return static_cast<Control&>(setProperty(NameProperty, std::move(value)));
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
    return static_cast<Control&>(setProperty(BackgroundProperty, std::move(value)));
}

void Control::writeBackground(Brush value) {
    if (background_ == value) {
        return;
    }
    background_ = std::move(value);
    invalidatePaint();
}

Control& Control::foreground(Brush value) {
    return static_cast<Control&>(setProperty(ForegroundProperty, std::move(value)));
}

void Control::writeForeground(Brush value) {
    if (foreground_ == value) {
        return;
    }
    foreground_ = std::move(value);
    invalidatePaint();
}

Control& Control::shadow(ShadowStyle value) {
    return static_cast<Control&>(setProperty(ShadowProperty, std::move(value)));
}

void Control::writeShadow(ShadowStyle value) {
    shadow_ = std::move(value);
    invalidatePaint();
}

Control& Control::elevation(style::ElevationLevel value) {
    return static_cast<Control&>(setProperty(ElevationProperty, value));
}

void Control::writeElevation(style::ElevationLevel value) {
    if (elevation_ == value) {
        return;
    }
    elevation_ = value;
    invalidatePaint();
}

Control& Control::borderBrush(Brush value) {
    return static_cast<Control&>(setProperty(BorderBrushProperty, std::move(value)));
}

void Control::writeBorderBrush(Brush value) {
    if (borderBrush_ == value) {
        return;
    }
    borderBrush_ = std::move(value);
    invalidatePaint();
}

Control& Control::borderThickness(std::optional<Thickness> value) {
    return static_cast<Control&>(setProperty(BorderThicknessProperty, std::move(value)));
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
    return static_cast<Control&>(setProperty(CornerRadiiProperty, std::move(value)));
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
    return static_cast<Control&>(setProperty(CornerSmoothingProperty, std::move(value)));
}

void Control::writeCornerSmoothing(std::optional<CornerSmoothing> value) {
    if (cornerSmoothing_ == value) {
        return;
    }
    cornerSmoothing_ = value;
    invalidatePaint();
}

Control& Control::font(Font value) {
    return static_cast<Control&>(setProperty(FontProperty, std::move(value)));
}

void Control::writeFont(Font value) {
    if (font_ == value) {
        return;
    }
    font_ = std::move(value);
    invalidateMeasure();
}

Control& Control::fontFamily(std::optional<FontFamily> value) {
    return static_cast<Control&>(setProperty(FontFamilyProperty, std::move(value)));
}

void Control::writeFontFamily(std::optional<FontFamily> value) {
    if (fontFamily_ == value) {
        return;
    }
    fontFamily_ = value;
    invalidateMeasure();
}

Control& Control::fontSize(std::optional<float> value) {
    return static_cast<Control&>(setProperty(FontSizeProperty, std::move(value)));
}

void Control::writeFontSize(std::optional<float> value) {
    if (fontSize_ == value) {
        return;
    }
    fontSize_ = value;
    invalidateMeasure();
}

Control& Control::fontWeight(std::optional<FontWeight> value) {
    return static_cast<Control&>(setProperty(FontWeightProperty, std::move(value)));
}

void Control::writeFontWeight(std::optional<FontWeight> value) {
    if (fontWeight_ == value) {
        return;
    }
    fontWeight_ = value;
    invalidateMeasure();
}

Control& Control::fontStyle(std::optional<FontStyle> value) {
    return static_cast<Control&>(setProperty(FontStyleProperty, std::move(value)));
}

void Control::writeFontStyle(std::optional<FontStyle> value) {
    if (fontStyle_ == value) {
        return;
    }
    fontStyle_ = value;
    invalidateMeasure();
}

void Control::collectProperties(std::vector<PropertyEntry>& properties) const {
    detail::WidgetAccess::collectControlProperties(*this, properties, nullptr);
}

void detail::WidgetAccess::collectControlProperties(const Control& source,
                                                    std::vector<PropertyEntry>& properties,
                                                    const PropertyDefaults* sparse) {
    // 基类共 43 项，给常见派生控件留出少量追加空间。
    if (!sparse) {
        properties.reserve(properties.size() + 47);
    }
    collectWidgetProperties(source, properties, sparse);
    // 先暂存实例覆盖，再解析模板键。协调器在属性写完后统一挂载，避免先装一次中间模板。
    static const PropertyDescriptor<TemplateOverrideValue> overrideProperty{
        "Control.TemplateOverride",
        [](Widget& widget, const TemplateOverrideValue& entry) {
            auto& control = static_cast<Control&>(widget);
            if (!control.templateOverride_.isValid() && !entry.value.isValid()) {
                return false;
            }
            control.templateOverride_ = entry.value;
            control.templateApplied_ = false;
            control.invalidateMeasure();
            return true;
        },
        [](const Widget& widget) {
            return TemplateOverrideValue{static_cast<const Control&>(widget).templateOverride_};
        },
        &detail::bindPropertyThrough<TemplateOverrideValue>, Invalidation::Measure};
    static const auto emptyOverride = std::make_shared<const TemplateOverrideValue>();
    if (source.templateOverride_.isValid()) {
        addProperty(properties, overrideProperty, TemplateOverrideValue{source.templateOverride_});
    } else if (!sparse) {
        properties.push_back({&overrideProperty, emptyOverride, nullptr});
    }
    const auto defaults = [](bool passive, auto read) {
        Control base;
        base.focusable_ = !passive;
        return read(base);
    };
    snapshotBaseProperties(
        source, properties, sparse, !source.focusable_, defaults, Control::TemplateKeyProperty,
        Control::EnabledProperty, Control::FocusableProperty, Control::FocusOnPressProperty, Control::TabIndexProperty,
        Control::NameProperty, Control::BackgroundProperty, Control::ForegroundProperty, Control::ShadowProperty,
        Control::BorderBrushProperty, Control::BorderThicknessProperty, Control::CornerRadiiProperty,
        Control::CornerSmoothingProperty, Control::ElevationProperty, Control::FontProperty,
        Control::FontFamilyProperty, Control::FontSizeProperty, Control::FontWeightProperty, Control::FontStyleProperty);
}

Brush Control::resolveBackground(const Brush& tokenFill) const {
    return background_.isNone() ? tokenFill : background_;
}

Brush Control::resolveForeground(const Brush& tokenForeground) const {
    return foreground_.isNone() ? tokenForeground : foreground_;
}

namespace {

template <class Stroke>
void applyBorderOverrides(const Control& control, std::initializer_list<Stroke*> strokes, bool emptyToken) {
    if (!control.borderBrush().isNone()) {
        for (auto* stroke : strokes) {
            stroke->brush = control.borderBrush();
            if (emptyToken && !control.borderThickness()) {
                stroke->width = 1.0f;
            }
        }
    }
    if (!detail::WidgetAccess::hasAttachments(control)) {
        return;
    }
    // 未指定时保留每条边自己的主题值，显式指定默认值也算覆盖。
    const auto apply = [&](const auto& property, auto member) {
        if (control.hasAttached(property)) {
            const auto value = control.getProperty(property);
            for (auto* stroke : strokes) {
                stroke->*member = value;
            }
        }
    };
    apply(Control::BorderDashProperty, &Stroke::dash);
    apply(Control::BorderLineCapProperty, &Stroke::cap);
    apply(Control::BorderLineJoinProperty, &Stroke::join);
    apply(Control::BorderMiterLimitProperty, &Stroke::miterLimit);
    apply(Control::BorderScalingProperty, &Stroke::scaling);
    if constexpr (std::is_same_v<Stroke, StrokeStyle>) {
        apply(Control::BorderOffsetProperty, &Stroke::offset);
    }
}

} // namespace

StrokeStyle Control::resolveBorder(const StrokeStyle& tokenBorder) const {
    StrokeStyle result = tokenBorder;
    if (borderThickness_) {
        const auto& t = *borderThickness_;
        result.width = (std::max)({0.0f, t.left, t.top, t.right, t.bottom});
    }
    applyBorderOverrides(*this, {&result}, tokenBorder.isEmpty());
    return result;
}

ShadowStyle Control::resolveShadow(const ShadowStyle& tokenShadow) const {
    return shadow_.isEmpty() ? tokenShadow : shadow_;
}

ShadowStyle Control::elevationShadow() const {
    return theme().elevation(elevation_).toShadow();
}

BorderStyle Control::resolveBorderStyle(const BorderStyle& tokenBorder) const {
    // 没有任何覆盖时直接用令牌：设计语言给的边框可能带各边不同的画刷。
    if (borderBrush_.isNone() && !borderThickness_ && !cornerRadii_ && !detail::WidgetAccess::hasAttachments(*this)) {
        return tokenBorder;
    }
    BorderStyle result = tokenBorder;
    if (borderThickness_) {
        result.top.width = borderThickness_->top;
        result.right.width = borderThickness_->right;
        result.bottom.width = borderThickness_->bottom;
        result.left.width = borderThickness_->left;
    }
    applyBorderOverrides(*this, {&result.top, &result.right, &result.bottom, &result.left}, tokenBorder.isEmpty());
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
    return static_cast<Control&>(setProperty(TemplateKeyProperty, std::string(value)));
}

void Control::writeTemplateKey(std::string value) {
    if (templateKey_ == value) {
        return;
    }
    templateKey_.assign(std::move(value));
    templateApplied_ = false;
    invalidateMeasure();
    if (isAttached()) {
        detail::TemplateAccess::applyTemplate(*this);
    }
}

Control& Control::templateOverride(ControlTemplate value) {
    templateOverride_ = std::move(value);
    templateApplied_ = false;
    invalidateMeasure();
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
