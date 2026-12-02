#include <jewel/ui/panel.hpp>

namespace jewel {

Panel::Panel(Dispatcher& dispatcher) : Widget(dispatcher) {}

Panel::~Panel() = default;

Panel& Panel::add(Ref<Widget> child) {
    std::vector<Ref<Widget>> next(children().begin(), children().end());
    next.push_back(std::move(child));
    setChildren(std::move(next));
    return *this;
}

Panel& Panel::addAll(std::vector<Ref<Widget>> children) {
    std::vector<Ref<Widget>> next(this->children().begin(), this->children().end());
    for (Ref<Widget>& child : children) {
        next.push_back(std::move(child));
    }
    setChildren(std::move(next));
    return *this;
}

void Panel::removeAll() {
    setChildren({});
}

Ref<Widget> Panel::childAt(std::size_t index) const {
    const std::span<const Ref<Widget>> all = children();
    return index < all.size() ? all[index] : Ref<Widget>{};
}

} // namespace jewel
