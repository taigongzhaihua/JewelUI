#include "ui/widget_factory.hpp"

#include <utility>

#include "ui/controls/builtin_factories.hpp"

namespace jewel::detail {

void WidgetFactoryRegistry::add(TypeId type, std::string name, Factory factory) {
    if (!type.isValid() || !factory) {
        return;
    }
    entries_[type.tag()] = Entry{std::move(factory), std::move(name)};
}

bool WidgetFactoryRegistry::contains(TypeId type) const {
    if (!type.isValid()) {
        return false;
    }
    return entries_.find(type.tag()) != entries_.end() || builtinFactory(type) != nullptr;
}

Ref<Widget> WidgetFactoryRegistry::create(TypeId type, Dispatcher& dispatcher) const {
    if (!type.isValid()) {
        return {};
    }
    if (const auto found = entries_.find(type.tag()); found != entries_.end()) {
        return found->second.factory(dispatcher);
    }
    // Built-in controls are always mountable; a registration for the same type wins.
    if (Factory builtin = builtinFactory(type)) {
        return builtin(dispatcher);
    }
    return {};
}

std::string_view WidgetFactoryRegistry::nameOf(TypeId type) const {
    if (!type.isValid()) {
        return {};
    }
    if (const auto found = entries_.find(type.tag()); found != entries_.end()) {
        return found->second.name;
    }
    return builtinName(type);
}

void WidgetFactoryRegistry::clear() {
    entries_.clear();
}

WidgetFactoryRegistry& defaultWidgetRegistry() {
    static WidgetFactoryRegistry registry;
    return registry;
}

} // namespace jewel::detail
