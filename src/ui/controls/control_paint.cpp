#include "ui/controls/control_paint.hpp"

#include <jewel/graphics/stroke_style.hpp>

namespace jewel::detail {

void paintFocusRing(PaintContext& context,
                    Control& control,
                    const Shape& shape,
                    style::ColorRole ring) {
    if (!control.isFocused()) {
        return;
    }
    StrokeStyle stroke;
    stroke.width = 2.0f;
    stroke.brush = control.theme().brush(ring);
    context.drawShape(shape, Brush{}, stroke);
}

} // namespace jewel::detail
