#include <jewel/ui/controls/navigation_item.hpp>

#include <utility>

#include "ui/property_snapshot.hpp"

namespace jewel {

NavigationItem::NavigationItem() noexcept = default;

NavigationItem::NavigationItem(std::string text) : ListItem(std::move(text)) {}

NavigationItem::NavigationItem(Dispatcher& dispatcher) : ListItem(dispatcher) {}

NavigationItem& NavigationItem::compact(bool value) {
    setProperty(CompactKey, value);
    return *this;
}

void NavigationItem::writeCompact(bool value) {
    if (compact_ == value) {
        return;
    }
    compact_ = value;
    invalidateMeasure();
    invalidatePaint();
    if (isAttached()) {
        stateChangedVisual();
    }
}

style::NavigationItemView NavigationItem::view() const {
    const CommonState state = commonState();
    const bool hasLeading = !hasCustomBody() && !children().empty();
    return style::NavigationItemView{
        .theme = theme(),
        .text = text(),
        .supportingText = supportingText(),
        .trailingText = trailingText(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .compact = compact_,
        .hasLeading = hasLeading,
        .leadingSize = hasLeading ? children().front()->desiredSize() : Size{},
        .enabled = isEnabled(),
        .hovered = state != CommonState::Normal,
        .pressed = state == CommonState::Pressed,
        .focused = isFocused(),
        .selected = isSelected(),
        .showDivider = showsDivider(),
        .customBody = hasCustomBody(),
    };
}

Size NavigationItem::measureVisual(Size availableSize, std::optional<Size> content) {
    return navigationVisual_->measure(view(), availableSize, content);
}

void NavigationItem::stateChangedVisual() { navigationVisual_->stateChanged(view()); }

void NavigationItem::paintVisual(PaintContext& context) {
    navigationVisual_->paint(context, view());
}

void NavigationItem::pressedVisual(Point position) {
    navigationVisual_->pressed(view(), position);
}

void NavigationItem::releasedVisual() { navigationVisual_->released(view()); }

Rect NavigationItem::leadingBoundsVisual() const {
    return navigationVisual_->leadingBounds(view());
}

Color NavigationItem::contentColorVisual() const {
    return navigationVisual_->contentColor(view());
}

Shape NavigationItem::surfaceGeometry() const { return navigationVisual_->surface(view()); }

void NavigationItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    ListItem::collectProperties(properties);
    addProperty(properties, CompactKey, compact_);
}

} // namespace jewel
