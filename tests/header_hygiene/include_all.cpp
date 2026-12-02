// Compiled against `include/` only, so any third-party or platform dependency
// that leaks into a public header fails this translation unit.

#include <jewel/core/async_value.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/computed.hpp>
#include <jewel/core/detail/async_call.hpp>
#include <jewel/core/detail/dependency.hpp>
#include <jewel/core/detail/property_core.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/frame_clock.hpp>
#include <jewel/core/geometry.hpp>
#include <jewel/core/input.hpp>
#include <jewel/core/log.hpp>
#include <jewel/core/object.hpp>
#include <jewel/core/observable_collection.hpp>
#include <jewel/core/observable_object.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/result.hpp>
#include <jewel/core/scheduler.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/core/task.hpp>
#include <jewel/core/version.hpp>
#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/glyph_format.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/jewel.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/command_line.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/canvas.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/elevation.hpp>
#include <jewel/style/material.hpp>
#include <jewel/style/md3.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/shape_scale.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/style/type_style.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>
#include <jewel/ui/window_options.hpp>

#include <cstdio>

int main() {
    std::printf("public headers ok: JewelUI %s\n", JEWEL_VERSION_STRING);
    return 0;
}
