#include "ui/controls/control_paint.hpp"

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

namespace jewel::detail {

void paintInteraction(PaintContext& context,
                      Control& control,
                      const Shape& shape,
                      style::ColorRole overlay,
                      style::ColorRole ring) {
    const Theme& theme = control.theme();
    // 状态层先对齐到当前交互状态：切换是一段短过渡，绘制取的始终是过渡中的当前值。
    control.updateStateLayerTarget();
    const float opacity = control.stateLayerOpacity();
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
