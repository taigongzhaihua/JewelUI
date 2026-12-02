#include "ui/widget_factory.hpp"

#include <utility>

namespace jewel::detail {

void WidgetFactoryRegistry::add(TypeId type, std::string name, Factory factory) {
    if (!type.isValid() || !factory) {
        return;
    }
    entries_[type.tag()] = Entry{std::move(factory), std::move(name)};
}

bool WidgetFactoryRegistry::contains(TypeId type) const {
    return type.isValid() && entries_.find(type.tag()) != entries_.end();
}

Ref<Widget> WidgetFactoryRegistry::create(TypeId type, Dispatcher& dispatcher) const {
    if (!type.isValid()) {
        return {};
    }
    const auto found = entries_.find(type.tag());
    if (found == entries_.end()) {
        return {};
    }
    return found->second.factory(dispatcher);
}

std::string_view WidgetFactoryRegistry::nameOf(TypeId type) const {
    if (!type.isValid()) {
        return {};
    }
    const auto found = entries_.find(type.tag());
    return found != entries_.end() ? std::string_view(found->second.name) : std::string_view{};
}

void WidgetFactoryRegistry::clear() {
    entries_.clear();
}

WidgetFactoryRegistry& defaultWidgetRegistry() {
    static WidgetFactoryRegistry registry;
    return registry;
}

} // namespace jewel::detail
