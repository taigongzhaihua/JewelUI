#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/properties.hpp>

#include "ui/controls/panel_support.hpp"

namespace jewel {

Canvas::Canvas(Dispatcher& dispatcher) : Panel(dispatcher) {}

Element Canvas::place(Element child, float left, float top) {
    return child | Canvas::Left << left | Canvas::Top << top;
}

void Canvas::left(Widget& child, float value) {
    child.setProperty(LeftProperty, value);
}

void Canvas::top(Widget& child, float value) {
    child.setProperty(TopProperty, value);
}

float Canvas::left(const Widget& child) {
    return child.getProperty(LeftProperty);
}

float Canvas::top(const Widget& child) {
    return child.getProperty(TopProperty);
}

Size Canvas::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        detail::measureWidget(*child, inner);
        const Size outer = detail::outerSize(*child);
        desired.width = detail::finiteMax(left(*child) + outer.width, desired.width);
        desired.height = detail::finiteMax(top(*child) + outer.height, desired.height);
    }
    return desired;
}

void Canvas::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        const Size outer = detail::outerSize(*child);
        const Rect slot{
            content.x + left(*child), content.y + top(*child), outer.width, outer.height};
        detail::arrangeWidget(*child, slot);
    }
}

} // namespace jewel
