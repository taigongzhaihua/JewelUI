#include <jewel/ui/controls/page.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/controls/frame.hpp>
#include <jewel/ui/paint_context.hpp>

#include <utility>

namespace jewel {

Page::Page() noexcept { focusable(false); }

Page::Page(Dispatcher& dispatcher) : ContentControl(dispatcher) { focusable(false); }

Page::~Page() = default;

Frame* Page::frame() const noexcept {
    for (Widget* node = parent(); node; node = node->parent()) {
        if (auto* host = dynamic_cast<Frame*>(node)) {
            return host;
        }
    }
    return nullptr;
}

Page& Page::title(std::string value) {
    setProperty(TitleProperty, std::move(value));
    return *this;
}

void Page::writeTitle(std::string value) {
    if (title_ == value) {
        return;
    }
    title_ = std::move(value);
    invalidatePaint();
}

void Page::paint(PaintContext& context) {
    const Brush& fill = background();
    if (fill.isNone()) {
        return;
    }
    const CornerRadii corners = cornerRadii().value_or(CornerRadii{});
    context.drawShape(rectShape(localBounds(), corners, CornerSmoothing{}), fill);
}

void Page::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, TitleProperty, title_);
}

} // namespace jewel
