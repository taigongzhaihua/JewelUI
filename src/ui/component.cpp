#include <jewel/ui/component.hpp>

#include <algorithm>
#include <utility>

#include "ui/widget_internal.hpp"

namespace jewel {

Component::Component() noexcept { detail::WidgetAccess::ownChildTree(*this); }

Component::Component(Dispatcher& dispatcher) : Widget(dispatcher) {
    detail::WidgetAccess::ownChildTree(*this);
}

Component::~Component() = default;

void Component::invalidate() {
    rebuildRequested_ = true;
    ++buildVersion_;
    // A rebuild can change the subtree size, so the layout has to run again.
    invalidateMeasure();
}

Size Component::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        const Size childSize = detail::measureWidget(*child, inner);
        desired.width = (std::max)(desired.width, childSize.width);
        desired.height = (std::max)(desired.height, childSize.height);
    }
    return desired;
}

void Component::arrange(Rect finalRect) {
    (void)finalRect;
    // Children are placed in this widget's own coordinates, i.e. inside the padding box.
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        detail::arrangeWidget(*child, content);
    }
}

void Component::setState(std::function<void()> mutate) {
    if (mutate) {
        mutate();
    }
    invalidate();
}

} // namespace jewel
