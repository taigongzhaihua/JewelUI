#include <jewel/ui/controls/canvas.hpp>

#include "ui/controls/panel_support.hpp"

namespace jewel {

TypeId Canvas::leftProperty() noexcept {
    // A function local static has a unique address, which is what a property tag is.
    static const char tag = 0;
    return TypeId(&tag);
}

TypeId Canvas::topProperty() noexcept {
    static const char tag = 0;
    return TypeId(&tag);
}

Canvas::Canvas(Dispatcher& dispatcher) : Panel(dispatcher) {}

Element Canvas::place(Element child, float left, float top) {
    return child.withAttached(leftProperty(), AttachedValue(left))
        .withAttached(topProperty(), AttachedValue(top));
}

void Canvas::left(Widget& child, float value) {
    child.attached(leftProperty(), value);
}

void Canvas::top(Widget& child, float value) {
    child.attached(topProperty(), value);
}

float Canvas::left(const Widget& child) {
    return child.attachedOr(leftProperty(), 0.0f);
}

float Canvas::top(const Widget& child) {
    return child.attachedOr(topProperty(), 0.0f);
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
