#include <jewel/ui/control.hpp>

#include <algorithm>
#include <utility>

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

Control& Control::enabled(bool value) {
    if (enabled_ == value) {
        return *this;
    }
    enabled_ = value;
    // A disabled control is not interactive; the visual state that shows it arrives
    // with the design language, so only the compositor channel is marked here.
    invalidateVisual();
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

BehaviorHandle Control::adoptBehavior(std::shared_ptr<Behavior> behavior) {
    AttachedBehavior entry;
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
