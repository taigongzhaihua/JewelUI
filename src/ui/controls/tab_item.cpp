#include <jewel/ui/controls/tab_item.hpp>

#include <utility>

#include "ui/widget_internal.hpp"
#include "ui/property_snapshot.hpp"

namespace jewel {

TabItem::TabItem() noexcept {
    // 标签可以用键盘走到，但鼠标点击不抢键盘焦点（不出现焦点环）。
    focusable(true);
    focusOnPress(false);
}

TabItem::TabItem(Dispatcher& dispatcher) : Control(dispatcher) {
    focusable(true);
    focusOnPress(false);
}

TabItem::TabItem(std::string header) : header_(std::move(header)) {
    focusable(true);
    focusOnPress(false);
}

TabItem::~TabItem() = default;

TabItem& TabItem::header(std::string value) {
    setProperty(HeaderProperty, std::move(value));
    return *this;
}

void TabItem::writeHeader(std::string value) {
    if (header_ == value) {
        return;
    }
    header_ = std::move(value);
    detail::invalidateMeasureAndPaint(*this);
}

TabItem& TabItem::selected(bool value) {
    setProperty(SelectedProperty, value);
    return *this;
}

void TabItem::writeSelected(bool value) {
    if (selected_ == value) {
        return;
    }
    selected_ = value;
    invalidatePaint();
    syncVisual();
}

TabItem& TabItem::page(Element value) {
    setProperty(PageProperty, std::move(value));
    return *this;
}

void TabItem::writePage(Element value) {
    if (page_ == value) {
        return;
    }
    page_ = std::move(value);
    invalidateMeasure();
}

style::TabItemView TabItem::view() const {
    return style::TabItemView{
        .theme = theme(),
        .header = header_,
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .selected = selected_,
        .enabled = isEnabled(),
        .hovered = hovered_,
        .pressed = pressed_,
        .focused = isFocused(),
    };
}

void TabItem::syncVisual() {
    visual_->stateChanged(view());
    invalidatePaint();
}

Size TabItem::measure(Size availableSize) {
    return visual_->measure(view(), contentConstraint(availableSize));
}

void TabItem::paint(PaintContext& context) { visual_->paint(context, view()); }

void TabItem::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        if (!hovered_) {
            hovered_ = true;
            syncVisual();
        }
        return;
    }
    if (args.action == PointerAction::Leave) {
        if (hovered_) {
            hovered_ = false;
            syncVisual();
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        if (pressed_ || hovered_) {
            pressed_ = false;
            hovered_ = false;
            visual_->released();
            syncVisual();
        }
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        pressed_ = true;
        hovered_ = true;
        syncVisual();
        visual_->pressed(view(), args.position);
        return;
    }
    if (args.action == PointerAction::Up) {
        const bool inside = localBounds().contains(args.position);
        pressed_ = false;
        hovered_ = inside;
        visual_->released();
        syncVisual();
    }
}

void TabItem::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    syncVisual();
}

void TabItem::onEnabledChanged(bool enabled) {
    Control::onEnabledChanged(enabled);
    if (!enabled) {
        hovered_ = false;
        pressed_ = false;
    }
    // 可用性变化可能让父 `TabControl` 重新挑选选中项。
    invalidateMeasure();
    syncVisual();
}

void TabItem::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    detail::snapshotProperties(*this, properties, HeaderProperty, SelectedProperty);
    addProperty(properties, PageProperty, page_);
}

} // namespace jewel
