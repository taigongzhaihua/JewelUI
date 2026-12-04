#include <jewel/ui/controls/dock.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>

#include "ui/controls/panel_support.hpp"

namespace jewel {

TypeId Dock::sideProperty() noexcept {
    static const char tag = 0;
    return TypeId(&tag);
}

Dock::Dock(Dispatcher& dispatcher) : Panel(dispatcher) {}

Element Dock::dock(Element child, DockSide side) {
    return child.withAttached(
        sideProperty(),
        AttachedValue(static_cast<std::int64_t>(static_cast<std::uint8_t>(side))));
}

void Dock::side(Widget& child, DockSide value) {
    child.attached(sideProperty(), value);
}

DockSide Dock::side(const Widget& child) {
    return child.attachedOr(sideProperty(), DockSide::Left);
}

Size Dock::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    float remainingWidth = inner.width;
    float remainingHeight = inner.height;
    float consumedWidth = 0.0f;
    float consumedHeight = 0.0f;
    // Widest child that lives *across* the horizontal strips, and tallest one that
    // lives across the vertical strips: that is what the other axis has to reserve.
    float acrossWidth = 0.0f;
    float acrossHeight = 0.0f;

    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        detail::measureWidget(*child, Size{remainingWidth, remainingHeight});
        const Size outer = detail::outerSize(*child);
        const float width = detail::finiteExtent(outer.width);
        const float height = detail::finiteExtent(outer.height);
        switch (side(*child)) {
        case DockSide::Left:
        case DockSide::Right:
            consumedWidth += width;
            remainingWidth = (std::max)(remainingWidth - width, 0.0f);
            acrossHeight = (std::max)(acrossHeight, height);
            break;
        case DockSide::Top:
        case DockSide::Bottom:
            consumedHeight += height;
            remainingHeight = (std::max)(remainingHeight - height, 0.0f);
            acrossWidth = (std::max)(acrossWidth, width);
            break;
        case DockSide::Fill:
            acrossWidth = (std::max)(acrossWidth, width);
            acrossHeight = (std::max)(acrossHeight, height);
            break;
        }
    }
    return Size{consumedWidth + acrossWidth, consumedHeight + acrossHeight};
}

void Dock::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    float left = content.x;
    float top = content.y;
    float right = content.x + content.width;
    float bottom = content.y + content.height;

    for (const Ref<Widget>& child : children()) {
        if (!child->participatesInLayout()) {
            continue;
        }
        const Size outer = detail::outerSize(*child);
        Rect slot{left, top, (std::max)(right - left, 0.0f), (std::max)(bottom - top, 0.0f)};
        switch (side(*child)) {
        case DockSide::Left:
            slot.width = detail::finiteExtent(outer.width);
            left += slot.width;
            break;
        case DockSide::Right:
            slot.width = (std::min)(detail::finiteExtent(outer.width), slot.width);
            slot.x = right - slot.width;
            right = slot.x;
            break;
        case DockSide::Top:
            slot.height = detail::finiteExtent(outer.height);
            top += slot.height;
            break;
        case DockSide::Bottom:
            slot.height = (std::min)(detail::finiteExtent(outer.height), slot.height);
            slot.y = bottom - slot.height;
            bottom = slot.y;
            break;
        case DockSide::Fill:
            break;
        }
        detail::arrangeWidget(*child, slot);
    }
}

} // namespace jewel
