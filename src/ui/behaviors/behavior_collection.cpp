#include "ui/behaviors/behavior_collection.hpp"

#include <jewel/core/log.hpp>

#include <algorithm>

namespace jewel::detail {

void BehaviorAccess::reconcile(Widget& widget, std::shared_ptr<const Declarations> declarations) {
    auto* control = dynamic_cast<Control*>(&widget);
    if (!control) {
        log(LogLevel::Warning, "Declarative behaviors require a Control");
        return;
    }
    auto& attached = control->behaviors_;
    // 用户回调可以改变附加表；仅按稳定标识摘除，不跨回调持有迭代器。
    const auto limit = control->nextBehaviorId_;
    for (std::size_t i = 0; i < attached.size() && attached[i].id < limit;) {
        const auto id = attached[i].id;
        const auto current = attached[i].declaration;
        if (!current) {
            ++i;
            continue;
        }
        bool keep = false;
        if (declarations) {
            const auto next = std::ranges::find(*declarations, current->type, &BehaviorDeclaration::type);
            keep = next != declarations->end() && current->matches(**next);
        }
        if (widget.getProperty(declarationsProperty) != declarations) {
            return;
        }
        if (!keep) {
            detach(*control, id);
            if (widget.getProperty(declarationsProperty) != declarations) {
                return;
            }
        }
        if (i < attached.size() && attached[i].id == id) {
            ++i;
        } else {
            i = std::ranges::upper_bound(attached, id, {}, &Control::AttachedBehavior::id)
                - attached.begin();
        }
    }
    if (!declarations) {
        return;
    }
    for (const auto& config : *declarations) {
        if (control->nextBehaviorId_ == 0 || control->hasBehaviorType(config->type)) {
            continue;
        }
        auto behavior = config->create();
        if (widget.getProperty(declarationsProperty) != declarations) {
            return;
        }
        if (!control->hasBehaviorType(config->type)) {
            control->adoptBehavior(config->type, behavior).release();
            attached.back().declaration = config;
            behavior->onAttached(*control);
            if (widget.getProperty(declarationsProperty) != declarations) {
                return;
            }
        }
    }
}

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
