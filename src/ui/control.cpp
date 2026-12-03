#include <jewel/ui/control.hpp>

#include <algorithm>
#include <memory>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"

namespace jewel {

Behavior::~Behavior() = default;

Control::Control(Dispatcher& dispatcher) : Widget(dispatcher) {}

Control::~Control() {
    // Remaining behaviors see their control go away, mirroring detach().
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
    if (enabled_ == value) {
        return *this;
    }
    enabled_ = value;
    // A disabled control is not interactive and its visuals depend on the flag, so
    // the recording moves; hit testing and focus skip it from here on.
    invalidatePaint();
    return *this;
}

Control& Control::tabIndex(int value) {
    if (tabIndex_ == value) {
        return *this;
    }
    tabIndex_ = value;
    // Tab order is read by the focus manager, nothing to invalidate.
    return *this;
}

Control& Control::focusable(bool value) {
    focusable_ = value;
    return *this;
}

Control& Control::toolTip(Element value) {
    toolTip_ = std::move(value);
    return *this;
}

Control& Control::styleOverrides(StyleOverrides value) {
    if (overrides_ == value) {
        return *this;
    }
    overrides_ = std::move(value);
    // Padding and opacity are not paint-only: forward them to the property that owns
    // them so layout and the compositor see the same value.
    if (overrides_.padding) {
        Widget::padding(*overrides_.padding);
    }
    if (overrides_.opacity) {
        Widget::opacity(*overrides_.opacity);
    }
    // A font or a brush change reaches measure (typography) and paint alike.
    invalidateMeasure();
    return *this;
}

Brush Control::resolveBackground(const Brush& tokenFill) const {
    return overrides_.background ? *overrides_.background : tokenFill;
}

Brush Control::resolveForeground(const Brush& tokenForeground) const {
    return overrides_.foreground ? *overrides_.foreground : tokenForeground;
}

StrokeStyle Control::resolveBorder(const StrokeStyle& tokenBorder) const {
    return overrides_.border ? *overrides_.border : tokenBorder;
}

CornerRadii Control::resolveCornerRadii(const CornerRadii& tokenCorners) const {
    return overrides_.cornerRadii ? *overrides_.cornerRadii : tokenCorners;
}

Font Control::resolveFont(const Font& tokenFont) const {
    return overrides_.font ? *overrides_.font : tokenFont;
}

Control& Control::templateKey(std::string_view value) {
    if (templateKey_ == value) {
        return *this;
    }
    templateKey_.assign(value);
    // The template decides the visual tree, so the reconciler has to rebuild.
    invalidateMeasure();
    return *this;
}

Control& Control::templateOverride(ControlTemplate value) {
    templateOverride_ = std::move(value);
    onApplyTemplate();
    invalidateMeasure();
    return *this;
}

std::shared_ptr<const detail::ElementPayload> Control::snapshotPayload() const {
    auto payload = std::make_shared<detail::ControlPayload>();
    payload->capture(*this);
    payload->captureControl(*this);
    return payload;
}

void Control::applyElement(const detail::ElementPayload& payload) {
    Widget::applyElement(payload);
    if (const auto* control = dynamic_cast<const detail::ControlPayload*>(&payload)) {
        enabled(control->enabled);
        focusable(control->focusable);
        tabIndex(control->tabIndex);
        styleOverrides(control->styleOverrides);
    }
}

BehaviorHandle Control::adoptBehavior(std::shared_ptr<Behavior> behavior) {    AttachedBehavior entry;
    entry.handle = BehaviorHandle(nextBehaviorId_++);
    entry.behavior = std::move(behavior);
    const BehaviorHandle handle = entry.handle;
    behaviors_.push_back(std::move(entry));
    return handle;
}

void Control::detach(BehaviorHandle handle) {
    const auto found =
        std::find_if(behaviors_.begin(), behaviors_.end(), [handle](const AttachedBehavior& entry) {
            return entry.handle == handle;
        });
    if (found == behaviors_.end()) {
        return;
    }
    std::shared_ptr<Behavior> behavior = std::move(found->behavior);
    behaviors_.erase(found);
    behavior->onDetached(*this);
}

} // namespace jewel
