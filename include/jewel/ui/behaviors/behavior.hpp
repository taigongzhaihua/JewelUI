#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/type_id.hpp>

#include <type_traits>

namespace jewel {

class Control;

/// A reusable piece of control behavior: input handling, gestures, state machines
/// (design 05 §7.5).
///
/// Behaviors are attached to a control and receive its lifetime. They see the routed
/// events *before* the control's own handler, ordered by `priority()`, and decide
/// whether the control should still act on an event (`suppressDefault()`).
///
/// A behavior owns logic only; it never paints. Visual structure belongs to the
/// template, which keeps the two replaceable independently.
class JEWEL_API Behavior {
public:
    virtual ~Behavior();

    Behavior(const Behavior&) = delete;
    Behavior& operator=(const Behavior&) = delete;

    /// Higher runs first; ties keep attach order. Read on every event, so a behavior
    /// may change its priority at runtime.
    virtual int priority() const { return 0; }

    /// When this behavior marks an event handled, the control's own handler is
    /// skipped. False lets the control act on the event as well, which is what an
    /// observing behavior wants.
    virtual bool suppressDefault() const { return false; }

    /// Called once the behavior is attached to `control`. Attaching another behavior
    /// from here is allowed; attaching the same behavior type again is rejected.
    virtual void onAttached(Control& control) { (void)control; }

    /// Called when the behavior is detached or the control is destroyed.
    virtual void onDetached(Control& control) { (void)control; }

    virtual void onPointerEvent(Control& control, PointerEventArgs& args) {
        (void)control;
        (void)args;
    }

    virtual void onKeyEvent(Control& control, KeyEventArgs& args) {
        (void)control;
        (void)args;
    }

    virtual void onTextInput(Control& control, TextInputEventArgs& args) {
        (void)control;
        (void)args;
    }

    virtual void onFocusChanged(Control& control, FocusEventArgs& args) {
        (void)control;
        (void)args;
    }

protected:
    Behavior() = default;
};

/// Identity of a behavior type, for conflict detection: one behavior type attaches to a
/// control at most once, because two instances of the same gesture handler would fight
/// over the same events with no way to order them.
template <class B>
TypeId behaviorTypeOf() noexcept {
    static_assert(std::is_base_of_v<Behavior, B>, "behaviorTypeOf<T> requires a Behavior type");
    static const char tag = 0;
    return TypeId(&tag);
}

} // namespace jewel
