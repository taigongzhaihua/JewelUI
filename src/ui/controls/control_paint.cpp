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
    // 状态层就是叠在控件表面的一块半透明图形：形状与容器相同、颜色取主题，过渡中的
    // 不透明度每帧重算一次，不需要任何额外的底层数据。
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
