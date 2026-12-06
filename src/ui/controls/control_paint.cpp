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
    // 状态层先对齐到当前交互状态：目标变化时开始一段过渡，并把它作为条目的合成
    // 参数记进显示列表——渲染线程逐帧采样，因此这段过渡不需要重录列表。
    control.updateStateLayerTarget();
    Color stateColor = theme.color(overlay);
    stateColor.a = 1.0f;
    context.drawShape(shape, SolidBrush{stateColor}, control.stateLayerOpacity());
    if (control.isFocused()) {
        StrokeStyle stroke;
        stroke.width = 2.0f;
        stroke.brush = theme.brush(ring);
        context.drawShape(shape, Brush{}, stroke);
    }
}

} // namespace jewel::detail
