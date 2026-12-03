#pragma once

// Declarative snapshots of the parts of a widget that are not properties.
//
// Everything a PropertyKey can carry lives in the element property table, so what is
// left here is behaviour only: `std::function` has no equality, so a callback cannot be
// a key. The public headers know the payload type opaquely, which lets a control fill
// in and apply its own struct without adding fields to the API.

#include <jewel/ui/input.hpp>

#include <functional>

#include "ui/element_internal.hpp"

namespace jewel::detail {

struct ToggleSwitchPayload : ElementPayload {
    std::function<void(bool)> onToggled;
};

struct ButtonPayload : ElementPayload {
    std::function<void(const RoutedEventArgs&)> onClick;
};

} // namespace jewel::detail
