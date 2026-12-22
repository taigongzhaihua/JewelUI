#include "ui/behaviors/behavior_collection.hpp"

#include <algorithm>

namespace jewel::detail {

template <class Args>
bool BehaviorAccess::dispatch(Control& control, Args& args, void (Behavior::*call)(Control&, Args&)) {
    const auto& attached = control.behaviors_;
    if (attached.empty()) {
        return false;
    }
    if (attached.size() == 1) {
        const auto current = attached.front().behavior;
        (current.get()->*call)(control, args);
        return args.handled && current->suppressDefault();
    }

    // 附加标识单调递增，删除不改变其余项的顺序。即使 priority() 重入也不借用旧下标。
    struct Pending {
        std::uint64_t id;
        int priority;
    };
    std::vector<Pending> order;
    order.reserve(attached.size());
    for (const auto& entry : attached) {
        order.push_back({entry.id, 0});
    }
    const auto resolve = [&](std::uint64_t id) -> std::shared_ptr<Behavior> {
        const auto found = std::ranges::lower_bound(attached, id, {}, &Control::AttachedBehavior::id);
        return found != attached.end() && found->id == id ? found->behavior : nullptr;
    };
    for (auto& item : order) {
        if (const auto current = resolve(item.id)) {
            item.priority = current->priority();
        }
    }
    std::ranges::sort(order, [](const Pending& a, const Pending& b) {
        return a.priority != b.priority ? a.priority > b.priority : a.id < b.id;
    });
    for (const auto& item : order) {
        if (const auto current = resolve(item.id)) {
            (current.get()->*call)(control, args);
            if (args.handled) {
                return current->suppressDefault();
            }
        }
    }
    return false;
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

bool BehaviorAccess::dispatchPointer(Control& control, PointerEventArgs& args) {
    return dispatch(control, args, &Behavior::onPointerEvent);
}

bool BehaviorAccess::dispatchKey(Control& control, KeyEventArgs& args) {
    return dispatch(control, args, &Behavior::onKeyEvent);
}

bool BehaviorAccess::dispatchText(Control& control, TextInputEventArgs& args) {
    return dispatch(control, args, &Behavior::onTextInput);
}

bool BehaviorAccess::dispatchFocus(Control& control, FocusEventArgs& args) {
    return dispatch(control, args, &Behavior::onFocusChanged);
}

} // namespace jewel::detail
