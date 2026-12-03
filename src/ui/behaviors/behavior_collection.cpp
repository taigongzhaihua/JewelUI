#include "ui/behaviors/behavior_collection.hpp"

#include <algorithm>
#include <numeric>

namespace jewel::detail {

std::vector<std::size_t>
BehaviorAccess::ordered(const std::vector<Control::AttachedBehavior>& behaviors) {
    std::vector<std::size_t> order(behaviors.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    // Higher priority first; stable_sort keeps attach order for equal priorities, so the
    // same control always produces the same sequence.
    std::stable_sort(order.begin(), order.end(), [&behaviors](std::size_t lhs, std::size_t rhs) {
        const Behavior* left = behaviors[lhs].behavior.get();
        const Behavior* right = behaviors[rhs].behavior.get();
        if (left == nullptr || right == nullptr) {
            return false;
        }
        return left->priority() > right->priority();
    });
    return order;
}

void BehaviorAccess::detach(Control& control, std::uint64_t id) {
    const auto found =
        std::find_if(control.behaviors_.begin(),
                     control.behaviors_.end(),
                     [id](const Control::AttachedBehavior& entry) { return entry.id == id; });
    if (found == control.behaviors_.end()) {
        return;
    }
    std::shared_ptr<Behavior> behavior = std::move(found->behavior);
    control.behaviors_.erase(found);
    if (behavior != nullptr) {
        behavior->onDetached(control);
    }
}

Control* BehaviorAccess::controlOf(const BehaviorHandle& handle) {
    return handle.control_.lock().get();
}

bool BehaviorAccess::dispatchPointer(Control& control, PointerEventArgs& args) {
    return dispatch(control, args, [&control](Behavior& behavior, PointerEventArgs& event) {
        behavior.onPointerEvent(control, event);
    });
}

bool BehaviorAccess::dispatchKey(Control& control, KeyEventArgs& args) {
    return dispatch(control, args, [&control](Behavior& behavior, KeyEventArgs& event) {
        behavior.onKeyEvent(control, event);
    });
}

bool BehaviorAccess::dispatchText(Control& control, TextInputEventArgs& args) {
    return dispatch(control, args, [&control](Behavior& behavior, TextInputEventArgs& event) {
        behavior.onTextInput(control, event);
    });
}

bool BehaviorAccess::dispatchFocus(Control& control, FocusEventArgs& args) {
    return dispatch(control, args, [&control](Behavior& behavior, FocusEventArgs& event) {
        behavior.onFocusChanged(control, event);
    });
}

} // namespace jewel::detail
