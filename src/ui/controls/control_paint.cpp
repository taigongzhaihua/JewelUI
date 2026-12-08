#include "ui/controls/control_paint.hpp"

#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include <algorithm>

namespace jewel::detail {

void paintFocusRing(PaintContext& context,
                    Control& control,
                    const Shape& shape,
                    style::ColorRole ring,
                    float opacity) {
    const float alpha = std::clamp(opacity, 0.0f, 1.0f);
    if (!(alpha > 0.0f)) {
        return;
    }
    StrokeStyle stroke;
    stroke.width = 2.0f;
    stroke.brush = SolidBrush{control.theme().color(ring).withAlpha(alpha)};
    context.drawShape(shape, Brush{}, stroke);
}

} // namespace jewel::detail
