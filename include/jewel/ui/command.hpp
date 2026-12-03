#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>

#include <functional>
#include <utility>

namespace jewel {

/// What a declarative element asks its control to do when the user acts on it
/// (design 05 §7.5).
///
/// A command is behaviour, not a value: `std::function` has no equality, so it cannot be
/// a property key and rides on the element next to the property table the way behaviour
/// payloads do. `Element::withCommand` attaches one; a control that can act on it
/// (`Button` on click, `ToggleSwitch` on toggle) picks it up when the element is
/// mounted, so a declaration can drive state without any imperative wiring.
class JEWEL_API Command {
public:
    Command() = default;

    /// Any callable with no arguments; the control supplies the meaning of "acted on".
    template <class Fn>
        requires(!std::is_same_v<std::decay_t<Fn>, Command>)
    Command(Fn&& handler) : handler_(std::forward<Fn>(handler)) {}

    explicit operator bool() const noexcept { return static_cast<bool>(handler_); }

    void operator()() const {
        if (handler_) {
            handler_();
        }
    }

private:
    std::function<void()> handler_;
};

} // namespace jewel
