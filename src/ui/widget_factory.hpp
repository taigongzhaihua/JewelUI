#pragma once

// Type registry the reconciler uses to turn declarative elements into retained
// widgets. Controls register themselves (M3-S3.5 exposes this through the public
// control base classes); tests register their own types.

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace jewel::detail {

/// Maps an element type to a factory that creates an empty widget of that type.
class WidgetFactoryRegistry {
public:
    using Factory = std::function<Ref<Widget>(Dispatcher&)>;

    /// Registers `factory` for `type`; registering the same type twice replaces the
    /// entry. `name` is only used in diagnostics.
    void add(TypeId type, std::string name, Factory factory);

    /// Convenience overload for widgets constructible from a dispatcher.
    template <class T>
    void add(TypeId type, std::string name) {
        add(type, std::move(name), [](Dispatcher& dispatcher) -> Ref<Widget> {
            return Ref<Widget>(new T(dispatcher));
        });
    }

    bool contains(TypeId type) const;
    /// Empty when nothing is registered for `type`.
    Ref<Widget> create(TypeId type, Dispatcher& dispatcher) const;
    std::string_view nameOf(TypeId type) const;

    std::size_t size() const noexcept { return entries_.size(); }

    void clear();

private:
    struct Entry {
        Factory factory;
        std::string name;
    };

    std::unordered_map<const void*, Entry> entries_;
};

/// Process wide registry; controls add themselves at startup (M3-S3.5).
WidgetFactoryRegistry& defaultWidgetRegistry();

} // namespace jewel::detail
