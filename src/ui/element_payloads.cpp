#include "ui/element_payloads.hpp"

namespace jewel::detail {

void VisualPayload::capture(const Widget& widget) {
    visible = widget.isVisible();
    opacity = widget.opacity();
    transform = widget.transform();
    transformOrigin = widget.transformOrigin();
    clipToBounds = widget.clipToBounds();
    clip = widget.clip();
    hitTestShape = widget.hitTestShape();
    hitTestVisible = widget.hitTestVisible();
    margin = widget.margin();
    padding = widget.padding();
    horizontalAlignment = widget.horizontalAlignment();
    verticalAlignment = widget.verticalAlignment();
    minWidth = widget.minWidth();
    maxWidth = widget.maxWidth();
    minHeight = widget.minHeight();
    maxHeight = widget.maxHeight();
    zIndex = widget.zIndex();
}

void VisualPayload::applyTo(Widget& widget) const {
    widget.visible(visible);
    widget.opacity(opacity);
    widget.transform(transform);
    widget.transformOrigin(transformOrigin);
    widget.clipToBounds(clipToBounds);
    widget.clip(clip);
    widget.hitTestShape(hitTestShape);
    widget.hitTestVisible(hitTestVisible);
    widget.margin(margin);
    widget.padding(padding);
    widget.horizontalAlignment(horizontalAlignment);
    widget.verticalAlignment(verticalAlignment);
    widget.minWidth(minWidth);
    widget.maxWidth(maxWidth);
    widget.minHeight(minHeight);
    widget.maxHeight(maxHeight);
    widget.zIndex(zIndex);
}

void ControlPayload::captureControl(const Control& control) {
    enabled = control.isEnabled();
    focusable = control.isFocusable();
    tabIndex = control.tabIndex();
    styleOverrides = control.styleOverrides();
}

void ControlPayload::applyTo(Control& control) const {
    VisualPayload::applyTo(control);
    control.enabled(enabled);
    control.focusable(focusable);
    control.tabIndex(tabIndex);
    control.styleOverrides(styleOverrides);
}

} // namespace jewel::detail
