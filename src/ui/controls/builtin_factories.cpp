#include "ui/controls/builtin_factories.hpp"

#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/image.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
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
/// from an `Element`: the layout containers came first (S3.7), the basic controls
/// followed with the control library (S4.3).
const std::array<BuiltinEntry, 14> kBuiltins{{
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
    {TextBlock::typeTag(),
     "TextBlock",
     [](Dispatcher& dispatcher) -> Ref<Widget> {
         return Ref<Widget>(new TextBlock(dispatcher));
     }},
    {Button::typeTag(),
     "Button",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Button(dispatcher)); }},
    {Border::typeTag(),
     "Border",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Border(dispatcher)); }},
    {Image::typeTag(),
     "Image",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new Image(dispatcher)); }},
    {TextBox::typeTag(),
     "TextBox",
     [](Dispatcher& dispatcher) -> Ref<Widget> { return Ref<Widget>(new TextBox(dispatcher)); }},
    {ToggleSwitch::typeTag(),
     "ToggleSwitch",
     [](Dispatcher& dispatcher) -> Ref<Widget> {
         return Ref<Widget>(new ToggleSwitch(dispatcher));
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
