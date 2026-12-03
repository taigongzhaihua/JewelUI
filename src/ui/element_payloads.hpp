#pragma once

// Declarative snapshots of the parts of a widget that are not properties.
//
// Everything a `PropertyKey` can carry lives in the element property table, so the
// payloads below only exist for state the table cannot express: behaviour
// (`std::function` has no equality) and the container inputs the layout engine reads
// before the widget is built. The public headers only know the opaque
// `detail::ElementPayload`, so a control can fill in and apply its own fields without
// adding them to the API.

#include <jewel/graphics/brush.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>

#include <functional>
#include <vector>

#include "ui/element_internal.hpp"

namespace jewel::detail {

/// `Column` and `Row` share this: the axis is part of the type, not a property.
struct LinearPanelPayload : ElementPayload {
    float spacing = 0.0f;
};

struct ToggleSwitchPayload : ElementPayload {
    std::function<void(bool)> onToggled;
};

struct ButtonPayload : ElementPayload {
    /// Click handler, the one thing a property key cannot carry: `std::function` has
    /// no equality, so behaviour travels next to the property table instead of in it.
    std::function<void(const RoutedEventArgs&)> onClick;
};

struct WrapPanelPayload : ElementPayload {
    float spacing = 0.0f;
    float lineSpacing = 0.0f;
};

struct GridPanelPayload : ElementPayload {
    std::vector<GridLength> columns;
    std::vector<GridLength> rows;
    float columnSpacing = 0.0f;
    float rowSpacing = 0.0f;
};

struct ScrollViewerPayload : ElementPayload {
    ScrollBarVisibility vertical = ScrollBarVisibility::Auto;
    ScrollBarVisibility horizontal = ScrollBarVisibility::Auto;
    float barThickness = 8.0f;
    Brush barBrush;
};

} // namespace jewel::detail
