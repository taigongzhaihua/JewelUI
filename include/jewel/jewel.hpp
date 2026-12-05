#pragma once

/// @file
/// @brief 汇总全部公开头文件的单入口。
///
/// 包含本文件等价于按模块依次包含 `jewel/core`、`jewel/animation`、`jewel/graphics`、
/// `jewel/text` 与 `jewel/ui` 的全部公开头文件，适合示例与快速原型；
/// 对编译时间敏感的目标应改为按需包含具体头文件。
///
/// @note 本文件不定义任何实体，只负责聚合包含。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/animation/animation_handle.hpp>
#include <jewel/animation/brush_target.hpp>
#include <jewel/animation/channel.hpp>
#include <jewel/animation/easing.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/options.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/animation/timeline.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/async_value.hpp>
#include <jewel/core/binding.hpp>
#include <jewel/core/computed.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/frame_clock.hpp>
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
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/group_shape.hpp>
#include <jewel/graphics/shape_hit.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/polygon_shape.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_decoration.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/command_line.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/state_machine.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>
#include <jewel/ui/window_options.hpp>
