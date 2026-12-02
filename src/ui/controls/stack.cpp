#include <jewel/ui/controls/stack.hpp>

#include <algorithm>
#include <limits>
#include <memory>

#include "ui/controls/panel_support.hpp"
#include "ui/element_payloads.hpp"

namespace jewel {

namespace {

constexpr float kUnbounded = std::numeric_limits<float>::infinity();

} // namespace

LinearPanel::LinearPanel(Dispatcher& dispatcher, StackAxis axis) : Panel(dispatcher), axis_(axis) {}

LinearPanel& LinearPanel::spacing(float value) {
    const float clamped = (std::max)(value, 0.0f);
    if (spacing_ == clamped) {
        return *this;
    }
    spacing_ = clamped;
    invalidateMeasure();
    return *this;
}

Size LinearPanel::measure(Size availableSize) {
    const bool horizontal = axis_ == StackAxis::Horizontal;
    const Size inner = contentConstraint(availableSize);
    // The main axis is unbounded: a linear panel never squeezes its children, it
    // grows past the constraint and lets the parent clip or scroll.
    const Size childConstraint =
        horizontal ? Size{kUnbounded, inner.height} : Size{inner.width, kUnbounded};

    float main = 0.0f;
    float cross = 0.0f;
    std::size_t visible = 0;
    for (const Ref<Widget>& child : children()) {
        if (!child->isVisible()) {
            continue;
        }
        detail::measureWidget(*child, childConstraint);
        const Size outer = detail::outerSize(*child);
        const float childMain = horizontal ? outer.width : outer.height;
        const float childCross = horizontal ? outer.height : outer.width;
        main += detail::finiteExtent(childMain);
        cross = detail::finiteMax(childCross, cross);
        ++visible;
    }
    if (visible > 1) {
        main += spacing_ * static_cast<float>(visible - 1);
    }
    return horizontal ? Size{main, cross} : Size{cross, main};
}

void LinearPanel::arrange(Rect finalRect) {
    (void)finalRect;
    const bool horizontal = axis_ == StackAxis::Horizontal;
    const Rect content = contentSlot();
    // Children are placed in this widget's own coordinates, so the content box origin
    // (padding) is part of every slot offset.
    float offset = 0.0f;
    for (const Ref<Widget>& child : children()) {
        if (!child->isVisible()) {
            continue;
        }
        const Size outer = detail::outerSize(*child);
        const float childMain = horizontal ? outer.width : outer.height;
        // The cross axis is the whole content box, so the child's own alignment
        // and stretch behaviour decide how it fills it.
        const Rect slot =
            horizontal ? Rect{content.x + offset, content.y, childMain, content.height}
                       : Rect{content.x, content.y + offset, content.width, childMain};
        detail::arrangeWidget(*child, slot);
        offset += childMain + spacing_;
    }
}

Column::Column(Dispatcher& dispatcher) : LinearPanel(dispatcher, StackAxis::Vertical) {}

Row::Row(Dispatcher& dispatcher) : LinearPanel(dispatcher, StackAxis::Horizontal) {}

std::shared_ptr<const detail::ElementPayload> LinearPanel::snapshotPayload() const {
    auto payload = std::make_shared<detail::LinearPanelPayload>();
    payload->capture(*this);
    payload->spacing = spacing_;
    return payload;
}

void LinearPanel::applyElement(const detail::ElementPayload& payload) {
    Widget::applyElement(payload);
    if (const auto* linear = dynamic_cast<const detail::LinearPanelPayload*>(&payload)) {
        spacing(linear->spacing);
    }
}

Stack::Stack(Dispatcher& dispatcher) : Panel(dispatcher) {}

Size Stack::measure(Size availableSize) {
    const Size inner = contentConstraint(availableSize);
    Size desired;
    for (const Ref<Widget>& child : children()) {
        if (!child->isVisible()) {
            continue;
        }
        detail::measureWidget(*child, inner);
        const Size outer = detail::outerSize(*child);
        desired.width = detail::finiteMax(outer.width, desired.width);
        desired.height = detail::finiteMax(outer.height, desired.height);
    }
    return desired;
}

void Stack::arrange(Rect finalRect) {
    (void)finalRect;
    const Rect content = contentSlot();
    for (const Ref<Widget>& child : children()) {
        if (!child->isVisible()) {
            continue;
        }
        detail::arrangeWidget(*child, content);
    }
}

} // namespace jewel
