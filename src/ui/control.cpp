#include <jewel/ui/control.hpp>

#include <algorithm>
#include <memory>
#include <utility>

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

Control& Control::cornerRadii(std::optional<CornerRadii> value) {
    return static_cast<Control&>(setProperty(CornerRadiiKey, std::move(value)));
}

void Control::writeCornerRadii(std::optional<CornerRadii> value) {
    if (cornerRadii_ == value) {
        return;
    }
    cornerRadii_ = value;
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

void Control::collectProperties(std::vector<PropertyEntry>& properties) const {
    Widget::collectProperties(properties);
    addProperty(properties, EnabledKey, enabled_);
    addProperty(properties, FocusableKey, focusable_);
    addProperty(properties, TabIndexKey, tabIndex_);
    addProperty(properties, BackgroundKey, background_);
    addProperty(properties, ForegroundKey, foreground_);
    addProperty(properties, BorderKey, border_);
    addProperty(properties, CornerRadiiKey, cornerRadii_);
    addProperty(properties, FontKey, font_);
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

CornerRadii Control::resolveCornerRadii(const CornerRadii& tokenCorners) const {
    return cornerRadii_.value_or(tokenCorners);
}

Font Control::resolveFont(const Font& tokenFont) const {
    return font_.isValid() ? font_ : tokenFont;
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
