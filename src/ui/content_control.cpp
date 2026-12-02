#include <jewel/ui/content_control.hpp>

#include <utility>

namespace jewel {

ContentControl::ContentControl(Dispatcher& dispatcher) : Control(dispatcher) {}

ContentControl::~ContentControl() = default;

ContentControl& ContentControl::content(Element value) {
    content_ = std::move(value);
    // The content is mounted by the reconciler, which turns this into a child;
    // until then only the declarative state changed.
    invalidateMeasure();
    return *this;
}

ContentControl& ContentControl::contentTemplate(ControlTemplate value) {
    contentTemplate_ = std::move(value);
    invalidateMeasure();
    return *this;
}

} // namespace jewel
