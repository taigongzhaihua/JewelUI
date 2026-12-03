#pragma once

// Behavior list access (design 05 §7.5). Internal: the input router asks a control's
// behaviors before the control itself, and `BehaviorHandle` detaches through here.

#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/behaviors/behavior_handle.hpp>
#include <jewel/ui/control.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace jewel::detail {

/// Friends of `Control`: behavior ordering, event dispatch and detach. The attachment
/// table stays private, so nothing outside the framework can reorder or remove
/// behaviors behind the handle's back.
class BehaviorAccess {
public:
    /// Runs the behaviors in priority order. Returns true when one of them handled the
    /// event *and* asked to suppress the control's own handler.
    static bool dispatchPointer(Control& control, PointerEventArgs& args);
    static bool dispatchKey(Control& control, KeyEventArgs& args);
    static bool dispatchText(Control& control, TextInputEventArgs& args);
    static bool dispatchFocus(Control& control, FocusEventArgs& args);

    /// Removes one attachment and calls onDetached exactly once.
    static void detach(Control& control, std::uint64_t id);

    /// Control a handle points at, or null when it is empty or the control is gone.
    static Control* controlOf(const BehaviorHandle& handle);

private:
    /// Indices of `behaviors` ordered by priority (higher first), ties in attach order.
    static std::vector<std::size_t>
    ordered(const std::vector<Control::AttachedBehavior>& behaviors);

    template <class Args, class Call>
    static bool dispatch(Control& control, Args& args, Call call) {
        const std::vector<std::size_t> order = ordered(control.behaviors_);
        for (const std::size_t index : order) {
            Control::AttachedBehavior& entry = control.behaviors_[index];
            if (entry.behavior == nullptr) {
                continue;
            }
            call(*entry.behavior, args);
            // Once an event is handled, later behaviors must not see it: two behaviors
            // reacting to the same press is how gestures get applied twice.
            if (args.handled) {
                return entry.behavior->suppressDefault();
            }
        }
        return false;
    }
};

} // namespace jewel::detail
