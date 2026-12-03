#pragma once

// Friends and routing helpers shared by the input router, the focus manager and
// the hit test. Widgets only see the public hooks; everything here is how the
// framework drives them.

#include <jewel/ui/control.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "ui/behaviors/behavior_collection.hpp"
#include "ui/widget_internal.hpp"

namespace jewel::detail {

/// Framework access to the protected input hooks and the private bookkeeping that
/// ties a widget to its window's router.
class InputAccess {
public:
    static void setRouter(Widget& root, InputRouter* router) { root.inputRouter_ = router; }

    /// Router of the tree the widget is mounted in; null when it is detached or
    /// its window never installed one.
    static InputRouter* router(const Widget& widget) {
        const Widget* node = &widget;
        while (node->parent() != nullptr) {
            node = node->parent();
        }
        return node->inputRouter_;
    }

    // A control's behaviors see a routed event first (design 05 §7.5). When one of
    // them handles it and asks to suppress the control, the control's own handler is
    // skipped; otherwise the control still acts on the event.
    static void dispatchPointer(Widget& widget, PointerEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchPointer(*control, args)) {
                return;
            }
        }
        widget.onPointerEvent(args);
    }

    static void dispatchKey(Widget& widget, KeyEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchKey(*control, args)) {
                return;
            }
        }
        widget.onKeyEvent(args);
    }

    static void dispatchText(Widget& widget, TextInputEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchText(*control, args)) {
                return;
            }
        }
        widget.onTextInput(args);
    }

    static void dispatchFocus(Widget& widget, FocusEventArgs& args) {
        if (auto* control = dynamic_cast<Control*>(&widget)) {
            if (BehaviorAccess::dispatchFocus(*control, args)) {
                return;
            }
        }
        widget.onFocusChanged(args);
    }

    static void setFocused(Control& control, bool focused) {
        if (control.focused_ == focused) {
            return;
        }
        control.focused_ = focused;
        // Focus drives the focus ring and the state layer, so the recording moves.
        control.invalidatePaint();
    }

    /// Enabled, focusable control that can take keyboard focus.
    static bool isFocusable(const Widget& widget) {
        const auto* control = dynamic_cast<const Control*>(&widget);
        return control != nullptr && control->isEnabled() && control->isFocusable() &&
               widget.isVisible();
    }

    /// Tab index of a control, zero for plain widgets.
    static int tabIndex(const Widget& widget) {
        const auto* control = dynamic_cast<const Control*>(&widget);
        return control != nullptr ? control->tabIndex() : 0;
    }
};

/// Marks the controls whose recorded visuals depend on hover/press state.
///
/// Hover and press are read from the router, so a change is not a property write on
/// a widget that has to be invalidated. Every control on the path from `widget` to
/// the root can show the state (a button lights up while its label is hovered), and
/// re-recording one display list is cheap, so they are all marked.
inline void invalidateInteraction(Widget* widget) {
    for (Widget* node = widget; node != nullptr; node = node->parent()) {
        if (auto* control = dynamic_cast<Control*>(node); control != nullptr) {
            control->invalidatePaint();
        }
    }
}

/// Root to `widget` chain, empty when the widget is not attached to `root`.
inline std::vector<Ref<Widget>> widgetPath(Widget& root, Widget& widget) {
    std::vector<Ref<Widget>> path;
    for (Widget* node = &widget; node != nullptr; node = node->parent()) {
        path.push_back(acquireWidget(node));
    }
    if (path.empty() || path.back().get() != &root) {
        return {};
    }
    std::reverse(path.begin(), path.end());
    return path;
}

/// Delivers one routed event along capture → target → bubble.
///
/// The dispatcher receives the widget, its index in `path` and the event, which is
/// enough to fill in per-widget coordinates. The route stops as soon as a handler
/// sets `args.handled`.
template <class TArgs, class TDispatch>
void routeAlong(const std::vector<Ref<Widget>>& path, TArgs& args, TDispatch&& dispatch) {
    if (path.empty()) {
        return;
    }
    args.source = path.back().get();
    const std::size_t last = path.size() - 1;
    for (std::size_t index = 0; index < last; ++index) {
        args.phase = RoutingPhase::Capture;
        args.target = path[index].get();
        dispatch(*path[index], index, args);
        if (args.handled) {
            return;
        }
    }
    args.phase = RoutingPhase::Target;
    args.target = path.back().get();
    dispatch(*path.back(), last, args);
    if (args.handled) {
        return;
    }
    for (std::size_t index = last; index-- > 0;) {
        args.phase = RoutingPhase::Bubble;
        args.target = path[index].get();
        dispatch(*path[index], index, args);
        if (args.handled) {
            return;
        }
    }
}

/// Keyboard focus target of a tree: the focused widget, or the root so shortcuts
/// still see unhandled keys.
template <class TArgs, class TDispatch>
void routeToFocus(Widget& root, Widget* focused, TArgs& args, TDispatch&& dispatch) {
    Widget& target = focused != nullptr ? *focused : root;
    const std::vector<Ref<Widget>> path = widgetPath(root, target);
    routeAlong(path, args, std::forward<TDispatch>(dispatch));
}

} // namespace jewel::detail
