#include <jewel/ui/controls/navigation_item.hpp>

#include <algorithm>
#include <utility>

#include "ui/property_snapshot.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

NavigationItem::NavigationItem() noexcept = default;

NavigationItem::NavigationItem(std::string text) : ListItem(std::move(text)) {}

NavigationItem::NavigationItem(Dispatcher& dispatcher) : ListItem(dispatcher) {}

NavigationItem& NavigationItem::compact(bool value) {
    setProperty(CompactProperty, value);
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

NavigationItem& NavigationItem::kind(NavigationItemKind value) {
    return static_cast<NavigationItem&>(setProperty(KindProperty, value));
}

void NavigationItem::writeKind(NavigationItemKind value) {
    if (kind_ == value) {
        return;
    }
    kind_ = value;
    const bool interactive = kind_ == NavigationItemKind::Item;
    focusable(interactive);
    hitTestVisible(interactive);
    detail::invalidateMeasureAndPaint(*this);
    if (isAttached()) {
        stateChangedVisual();
    }
    if (layoutHook_) {
        layoutHook_();
    }
}

NavigationItem& NavigationItem::items(std::vector<Ref<NavigationItem>> value) {
    return static_cast<NavigationItem&>(setProperty(ItemsProperty, std::move(value)));
}

void NavigationItem::writeItems(std::vector<Ref<NavigationItem>> value) {
    if (items_ == value) {
        return;
    }
    items_ = std::move(value);
    if (items_.empty() && expanded_) {
        expanded_ = false;
        if (expandedChanged_) {
            expandedChanged_(false);
        }
    }
    detail::invalidateMeasureAndPaint(*this);
    if (layoutHook_) {
        layoutHook_();
    }
}

NavigationItem& NavigationItem::isExpanded(bool value) {
    return static_cast<NavigationItem&>(setProperty(ExpandedProperty, value));
}

void NavigationItem::writeExpanded(bool value) {
    const bool allowed = value && kind_ == NavigationItemKind::Item && !items_.empty();
    if (expanded_ == allowed) {
        return;
    }
    expanded_ = allowed;
    detail::invalidateMeasureAndPaint(*this);
    if (isAttached()) {
        stateChangedVisual();
    }
    if (layoutHook_) {
        layoutHook_();
    }
    if (expandedChanged_) {
        const ExpandedHandler handler = expandedChanged_;
        handler(expanded_);
    }
}

std::shared_ptr<const detail::ElementPayload> NavigationItem::snapshotPayload() const {
    return std::make_shared<detail::EventPayload>(ListItem::snapshotPayload(), TypeId{},
        [handler = expandedChanged_](Widget& widget) {
            dynamic_cast<NavigationItem&>(widget).onExpandedChanged(handler);
        });
}

NavigationItem& NavigationItem::onExpandedChanged(ExpandedHandler handler) {
    expandedChanged_ = std::move(handler);
    return *this;
}

void NavigationItem::setNavigationLevel(int level) {
    const int clamped = (std::max)(level, 0);
    if (level_ == clamped) {
        return;
    }
    level_ = clamped;
    invalidateMeasure();
    invalidatePaint();
}

void NavigationItem::setLayoutHook(std::function<void()> hook) {
    layoutHook_ = std::move(hook);
}

void NavigationItem::setFlyoutHook(std::function<void(bool)> hook) {
    flyoutHook_ = std::move(hook);
}

void NavigationItem::onFlyoutChanged(bool open) {
    if (flyoutHook_) {
        const auto hook = flyoutHook_;
        hook(open);
    }
}

void NavigationItem::performClick() {
    if (kind_ != NavigationItemKind::Item) {
        return;
    }
    ListItem::performClick();
}

void NavigationItem::onPointerEvent(PointerEventArgs& args) {
    if (kind_ != NavigationItemKind::Item) {
        return;
    }
    ListItem::onPointerEvent(args);
}

void NavigationItem::onKeyEvent(KeyEventArgs& args) {
    if (kind_ != NavigationItemKind::Item) {
        return;
    }
    ListItem::onKeyEvent(args);
}

style::NavigationItemView NavigationItem::view() const {
    const CommonState state = commonState();
    const bool item = kind_ == NavigationItemKind::Item;
    const bool hasLeading = item && !hasCustomBody() && !children().empty();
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
        .selected = isSelected() && item,
        .showDivider = showsDivider(),
        .customBody = hasCustomBody(),
        .header = kind_ == NavigationItemKind::Header,
        .separator = kind_ == NavigationItemKind::Separator,
        .level = level_,
        .expandable = item && !items_.empty(),
        .expanded = expanded_,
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
    addProperty(properties, CompactProperty, compact_);
    addProperty(properties, KindProperty, kind_);
    addProperty(properties, ItemsProperty, items_);
    addProperty(properties, ExpandedProperty, expanded_);
}

} // namespace jewel
