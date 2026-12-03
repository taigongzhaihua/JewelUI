#include "ui/controls/control_paint.hpp"

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

namespace jewel::detail {

void paintInteraction(PaintContext& context,
                      const Control& control,
                      const Shape& shape,
                      style::ColorRole overlay,
                      style::ColorRole ring) {
    const Theme& theme = control.theme();
    float opacity = 0.0f;
    switch (control.controlState()) {
    case ControlState::Pressed:
        opacity = theme.stateLayerOpacity(style::StateLayer::Pressed);
        break;
    case ControlState::PointerOver:
        opacity = theme.stateLayerOpacity(style::StateLayer::Hover);
        break;
    case ControlState::Focused:
    case ControlState::Disabled:
    case ControlState::Normal:
    case ControlState::Checked:
    case ControlState::Indeterminate:
        break;
    }
    if (opacity > 0.0f) {
        context.drawShape(shape, SolidBrush{theme.color(overlay).withAlpha(opacity)});
    }
    if (control.isFocused()) {
        StrokeStyle stroke;
        stroke.width = 2.0f;
        stroke.brush = theme.brush(ring);
        context.drawShape(shape, Brush{}, stroke);
    }
}

} // namespace jewel::detail
