#include <jewel/ui/component.hpp>

#include <utility>

namespace jewel {

Component::Component(Dispatcher& dispatcher) : Widget(dispatcher) {}

Component::~Component() = default;

void Component::invalidate() {
    rebuildRequested_ = true;
    ++buildVersion_;
    // A rebuild can change the subtree size, so the layout has to run again.
    invalidateMeasure();
}

void Component::setState(std::function<void()> mutate) {
    if (mutate) {
        mutate();
    }
    invalidate();
}

} // namespace jewel
