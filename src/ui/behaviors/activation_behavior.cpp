#include <jewel/ui/behaviors/activation_behavior.hpp>

#include "ui/behaviors/activation.hpp"

namespace jewel {

void ActivationBehavior::onPointerEvent(Control& control, PointerEventArgs& args) {
    if (args.phase != RoutingPhase::Target) {
        return;
    }
    const auto action = detail::pressAction(control, args);
    if (action == detail::PressAction::Down) {
        pointer_ = args.pointerId;
        device_ = args.device;
    } else if (args.action == PointerAction::Cancel || args.action == PointerAction::Up ||
               args.action == PointerAction::Down) {
        const bool matches = pointer_ == args.pointerId && device_ == args.device;
        pointer_.reset();
        if (matches && action == detail::PressAction::Activate) {
            command_();
        }
    }
}

void ActivationBehavior::onKeyEvent(Control& control, KeyEventArgs& args) {
    if (detail::targetKeyDown(control, args) && detail::activationKey(args.code)) {
        command_();
    }
}

} // namespace jewel
