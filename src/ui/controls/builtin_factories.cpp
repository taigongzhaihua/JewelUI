#include "ui/controls/builtin_factories.hpp"

#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/wrap.hpp>

#include <array>
#include <cstddef>

namespace jewel::detail {

namespace {

struct BuiltinEntry {
    TypeId type;
    std::string_view name;
    Ref<Widget> (*create)(Dispatcher& dispatcher);
};

/// One row per built-in control. Adding a control here is what makes it mountable
/// from an `Element`; the layout containers were the first to need it (S3.7).
const std::array<BuiltinEntry, 8> kBuiltins{{
    {Column::typeTag(),
     "Column",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Column(dispatcher)); }},
    {Row::typeTag(),
     "Row",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Row(dispatcher)); }},
    {Stack::typeTag(),
     "Stack",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Stack(dispatcher)); }},
    {Grid::typeTag(),
     "Grid",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Grid(dispatcher)); }},
    {Dock::typeTag(),
     "Dock",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Dock(dispatcher)); }},
    {Wrap::typeTag(),
     "Wrap",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Wrap(dispatcher)); }},
    {Canvas::typeTag(),
     "Canvas",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Canvas(dispatcher)); }},
    {ScrollViewer::typeTag(),
     "ScrollViewer",
     [](Dispatcher& dispatcher) -> Ref<Widget> {
         return Ref<Widget>(new ScrollViewer(dispatcher));
     }},
}};

const BuiltinEntry* find(TypeId type) noexcept {
    if (!type.isValid()) {
        return nullptr;
    }
    for (const BuiltinEntry& entry : kBuiltins) {
        if (entry.type == type) {
            return &entry;
        }
    }
    return nullptr;
}

} // namespace

WidgetFactoryRegistry::Factory builtinFactory(TypeId type) {
    const BuiltinEntry* entry = find(type);
    if (entry == nullptr) {
        return {};
    }
    return [create = entry->create](Dispatcher& dispatcher) { return create(dispatcher); };
}

std::string_view builtinName(TypeId type) noexcept {
    const BuiltinEntry* entry = find(type);
    return entry != nullptr ? entry->name : std::string_view{};
}

} // namespace jewel::detail
