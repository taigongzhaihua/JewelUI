#pragma once

// Declarative snapshots of widget properties.
//
// The public headers only know the opaque `detail::ElementPayload`, so a control can
// fill in and apply its own fields without adding them to the API. `VisualPayload`
// covers what every widget has; the derived structs add the container specific ones.

#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/widget.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/element_internal.hpp"

namespace jewel::detail {

/// Every widget's declarative properties (design 05 §3.1).
struct VisualPayload : ElementPayload {    bool visible = true;
    float opacity = 1.0f;
    Transform2D transform;
    TransformOrigin transformOrigin;
    bool clipToBounds = false;
    Shape clip;
    Shape hitTestShape;
    bool hitTestVisible = true;
    Thickness margin;
    Thickness padding;
    HorizontalAlignment horizontalAlignment = HorizontalAlignment::Stretch;
    VerticalAlignment verticalAlignment = VerticalAlignment::Stretch;
    float minWidth = 0.0f;
    float maxWidth = 0.0f;
    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    int zIndex = 0;

    /// Reads the snapshot out of `widget`.
    void capture(const Widget& widget);
    /// Writes it back. Widget setters ignore unchanged values, so reapplying an
    /// identical declaration schedules nothing.
    void applyTo(Widget& widget) const;
};

/// `Column` and `Row` share this: the axis is part of the type, not a property.
struct LinearPanelPayload : VisualPayload {
    float spacing = 0.0f;
};

/// Control properties on top of the visual ones (design 05 §3.2). Every control
/// payload derives from this, so a control that adds fields still carries what the
/// base class promises.
struct ControlPayload : VisualPayload {
    bool enabled = true;
    bool focusable = true;
    int tabIndex = 0;
    StyleOverrides styleOverrides;

    /// Reads the control part out of `control`; `capture` fills the visual part.
    void captureControl(const Control& control);
    /// Applies the visual part and then the control part.
    void applyTo(Control& control) const;
};

struct TextBlockPayload : ControlPayload {
    std::string text;
    style::TypeScale typeScale = style::TypeScale::BodyMedium;
    std::optional<float> lineHeight;
    std::optional<float> letterSpacing;
    TextAlignment alignment = TextAlignment::Start;
    TextWrapping wrapping = TextWrapping::Wrap;
    TextTrimming trimming = TextTrimming::None;
    std::uint32_t maxLines = 0;
    std::vector<TextDecoration> decorations;
};

struct ImagePayload : ControlPayload {
    ImageBrush source;
    Stretch stretch = Stretch::Uniform;
};

struct ButtonPayload : ControlPayload {
    /// Label painted by the button itself; empty means "the content child shows".
    std::string text;
    /// Click handler survives the element build: the payload is shared with the
    /// element, so a reconciled button gets the same handler.
    std::function<void(const RoutedEventArgs&)> onClick;
};

struct ToggleSwitchPayload : ControlPayload {
    bool checked = false;
    std::function<void(bool)> onToggled;
};

struct TextBoxPayload : ControlPayload {
    std::string text;
    std::string placeholder;
};

struct WrapPanelPayload : VisualPayload {
    float spacing = 0.0f;
    float lineSpacing = 0.0f;
};

struct GridPanelPayload : VisualPayload {
    std::vector<GridLength> columns;
    std::vector<GridLength> rows;
    float columnSpacing = 0.0f;
    float rowSpacing = 0.0f;
};

struct ScrollViewerPayload : VisualPayload {
    ScrollBarVisibility vertical = ScrollBarVisibility::Auto;
    ScrollBarVisibility horizontal = ScrollBarVisibility::Auto;
    float barThickness = 8.0f;
    Brush barBrush;
};

} // namespace jewel::detail
