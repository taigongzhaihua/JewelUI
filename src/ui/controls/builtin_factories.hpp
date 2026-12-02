#pragma once

// Built-in control types are known to every WidgetFactoryRegistry, so a declarative
// tree can be mounted without the application registering the containers by hand.
// A user registration for the same type still wins over the built-in one.

#include <jewel/ui/element.hpp>

#include <string_view>

#include "ui/widget_factory.hpp"

namespace jewel::detail {

/// Factory that creates a built-in control, or null when `type` is not built in.
WidgetFactoryRegistry::Factory builtinFactory(TypeId type);

/// Diagnostic name of a built-in control; empty when `type` is not built in.
std::string_view builtinName(TypeId type) noexcept;

} // namespace jewel::detail
