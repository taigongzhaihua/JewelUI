include_guard(GLOBAL)

# 模块目标。每个目标拥有 `src/` 下的一个目录，只对外暴露公开头文件的根目录；
# 内部与第三方头文件路径保持 `PRIVATE`。

add_library(jewel_core STATIC
    "${PROJECT_SOURCE_DIR}/src/core/async_value.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/binding.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/dispatcher.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/dispatcher_object.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/frame_clock.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/log.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/object.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/observable_object.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/property.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/result.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/scheduler.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/subscription.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/version.cpp")
add_library(jewel_animation STATIC
    "${PROJECT_SOURCE_DIR}/src/animation/animation_handle.cpp"
    "${PROJECT_SOURCE_DIR}/src/animation/brush_target.cpp"
    "${PROJECT_SOURCE_DIR}/src/animation/easing.cpp"
    "${PROJECT_SOURCE_DIR}/src/animation/group.cpp"
    "${PROJECT_SOURCE_DIR}/src/animation/interpolation.cpp"
    "${PROJECT_SOURCE_DIR}/src/animation/scheduler.cpp"
    "${PROJECT_SOURCE_DIR}/src/animation/timeline.cpp")
add_library(jewel_graphics STATIC
    "${PROJECT_SOURCE_DIR}/src/graphics/bitmap.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/brush.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/color.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/shape_hit.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/dash.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/image_brush.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/path.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/path_boolean.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/path_builder.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/path_cache.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/path_parser.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/path_shape.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/sdf.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/shape.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/stroke.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/svg_document.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/svg_parser.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/transform.cpp")
add_library(jewel_text STATIC
    "${PROJECT_SOURCE_DIR}/src/text/fallback.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/font.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/font_face.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/font_manager.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/glyph_atlas.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/glyph_cache.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/library.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/line_breaker.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/rasterizer.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/shaper.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/text_layout.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/text_metrics.cpp"
    "${PROJECT_SOURCE_DIR}/src/text/text_scene.cpp")
add_library(jewel_ui STATIC
    "${PROJECT_SOURCE_DIR}/src/ui/application.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/behaviors/activation_behavior.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/behaviors/behavior_collection.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/behaviors/behavior_handle.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/clipboard.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/command_line.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/component.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/content_control.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/control.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/page_host.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/badge.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/title_bar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/border.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/card.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/canvas.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/chip.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/combo_box.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/dialog.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/divider.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/dock.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/expander.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/fab.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/grid.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/icon_button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/image.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/list_item.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/navigation_item.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/list.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/menu.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/menu_item.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/frame.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/page.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/tab_item.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/tab_control.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/check_box.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/radio_button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/repeat.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/virtual_rows_panel.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/segmented_button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/split_button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/split_view.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/range_slider.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/number_box.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/search_box.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/navigation_view.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/progress_bar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/slider.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/progress_ring.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/scroll_bar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/scroll_content_presenter.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/scroll_viewer.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/snackbar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/stack.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/text_block.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/text_box.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/tooltip.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/toggle_button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/toggle_switch.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/tree_view.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/vector_image.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/wrap.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/display_list.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/element.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/focus_manager.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/hit_test.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/input_router.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/layout_engine.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/layout_result.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/layout_snapshot.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/panel.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/property_descriptor.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/reconciler.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/render_service.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/scene_builder.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/snackbar_service.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/state_machine.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/tooltip_service.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/visual_states.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/popup.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/templates/template_instantiation.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/templates/template_registry.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/widget.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/widget_factory.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/window.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/window_registry.cpp")

# 绘制记录器与场景构建、控件绘制共用，设计包的视觉实现也要用它（包不能依赖
# `jewel_ui`，否则 `ui → 包` 成环），因此单独成一个库。控件绘制的通用辅助（前景解析、
# 动效换算）也在这里，但这里**不放任何主题的画法**——那是包自己的事。
add_library(jewel_paint STATIC "${PROJECT_SOURCE_DIR}/src/ui/paint_context.cpp")
include("${CMAKE_CURRENT_LIST_DIR}/StandardIconSources.cmake")
add_library(jewel_style_api STATIC
    "${PROJECT_SOURCE_DIR}/src/style/design_pack.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/theme.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/icons/icon_detail.cpp"
    ${JEWEL_STANDARD_ICON_SOURCES})

# Jewel Everyday 默认设计包：只在选中时声明目标，未选中的包不进入构建。
if(JEWEL_DESIGN_RESOLVED STREQUAL "everyday")
add_library(jewel_style_everyday STATIC
    "${PROJECT_SOURCE_DIR}/src/style/everyday/color_scheme.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/elevation.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/everyday_pack.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/motion.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/shape_scale.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/type_scale.cpp")

# Everyday 视觉实现：与 MD3 完全独立，只实现 `control_visual.hpp` 的工厂，不链接
# MD3 视觉目标，也不与其共享重复的工厂符号（设计 10 §9）。
add_library(jewel_style_everyday_visuals STATIC
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/badge_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/card_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/check_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/chip_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/combo_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/dialog_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/divider_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/expander_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/fab_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/feedback.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/icon_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/list_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/navigation_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/menu_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/menu_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/navigation_view_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/number_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/progress_bar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/progress_ring_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/radio_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/range_slider_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/scroll_bar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/search_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/segmented_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/slider_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/snackbar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/split_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/split_view_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/tab_background_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/tab_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/text_block_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/text_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/title_bar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/toggle_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/toggle_switch_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/tooltip_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/everyday/visuals/tree_view_item_visual.cpp")
endif()

# 设计语言包。设计包拥有自己的 token 表，并且是编译期选择：CMake 生成一个
# 指明所选设计包的头文件，这也是唯一引用设计包的地方（设计 08 §3.2）。
# 设计包只依赖公开头文件与图形/文本原语，从不依赖 `jewel_style_api`，
# 因此链接图保持无环，同时 API 库仍能解析 `ActiveDesign`。
if(JEWEL_DESIGN_RESOLVED STREQUAL "md3")
add_library(jewel_style_md3 STATIC
    "${PROJECT_SOURCE_DIR}/src/style/md3/color_scheme.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/md3_pack.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/motion.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/shape_scale.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/type_scale.cpp")

# 视觉实现：控件怎么画、怎么动都归设计包。它要用 `Theme`（`jewel_style_api`）与绘制
# 记录器（`jewel_paint`），因此不能并入 token 目标——那条链必须保持无环。
add_library(jewel_style_md3_visuals STATIC
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/badge_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/title_bar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/split_view_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/card_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/menu_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/menu_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/popup_shadow.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/tooltip_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/check_mark.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/chip_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/divider_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/expander_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/fab_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/focus_ring.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/icon_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/interaction_feedback.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/list_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/navigation_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/scroll_bar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/snackbar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/text_block_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/text_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/combo_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/dialog_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/toggle_switch_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/toggle_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/check_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/radio_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/segmented_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/split_button_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/range_slider_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/number_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/search_box_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/navigation_view_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/tab_item_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/tab_background_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/progress_bar_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/slider_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/progress_ring_visual.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/visuals/tree_view_item_visual.cpp")
endif()

set(JEWEL_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(JEWEL_DESIGN_PACK_TARGET "")
if(JEWEL_DESIGN_RESOLVED STREQUAL "everyday")
    set(JEWEL_DESIGN_PACK_TARGET jewel_style_everyday)
    set(JEWEL_DESIGN_VISUALS_TARGET jewel_style_everyday_visuals)
    set(JEWEL_ACTIVE_DESIGN_INCLUDE "#include <jewel/style/everyday.hpp>")
    set(JEWEL_ACTIVE_DESIGN_TYPE "jewel::style::everyday::Design")
elseif(JEWEL_DESIGN_RESOLVED STREQUAL "md3")
    set(JEWEL_DESIGN_PACK_TARGET jewel_style_md3)
    set(JEWEL_DESIGN_VISUALS_TARGET jewel_style_md3_visuals)
    set(JEWEL_ACTIVE_DESIGN_INCLUDE "#include <jewel/style/md3.hpp>")
    set(JEWEL_ACTIVE_DESIGN_TYPE "jewel::style::md3::Design")
elseif(JEWEL_DESIGN_RESOLVED STREQUAL "fluent2")
    message(FATAL_ERROR
        "JEWEL_DESIGN=fluent2 is not implemented yet; the Fluent 2 pack arrives in S4.6. "
        "Use JEWEL_DESIGN=everyday or JEWEL_DESIGN=md3.")
endif()
if(NOT JEWEL_DESIGN_PACK_TARGET)
    message(FATAL_ERROR
        "JEWEL_DESIGN=${JEWEL_DESIGN_RESOLVED} needs a pack target; custom packs are wired "
        "through JEWEL_DESIGN_TARGET in S4.6.")
endif()
# 视觉实现（绘制 + 动画 + 度量）与 token 表一起由 `JEWEL_DESIGN` 选中：一个选项换掉
# 外观与外观行为。内置包自带实现；自定义设计包必须提供 `<JEWEL_DESIGN_TARGET>_visuals`
# （或显式给出 `JEWEL_DESIGN_VISUALS_TARGET`），否则配置直接失败，而不是悄悄退回内置外观。
# 注意：内置包用普通变量覆盖同名缓存项，自定义包读的是用户给的那一项，因此这里不能先清零。
if(NOT JEWEL_DESIGN_VISUALS_TARGET AND JEWEL_DESIGN_RESOLVED STREQUAL "custom" AND JEWEL_DESIGN_TARGET)
    set(JEWEL_DESIGN_VISUALS_TARGET "${JEWEL_DESIGN_TARGET}_visuals" CACHE STRING
        "CMake target providing the custom design pack's control visuals")
endif()
if(NOT JEWEL_DESIGN_VISUALS_TARGET)
    message(FATAL_ERROR
        "JEWEL_DESIGN=${JEWEL_DESIGN_RESOLVED} must name a control-visuals target.")
endif()
message(STATUS "design pack      : ${JEWEL_DESIGN_RESOLVED} (${JEWEL_ACTIVE_DESIGN_TYPE})")
message(STATUS "design visuals   : ${JEWEL_DESIGN_VISUALS_TARGET}")
configure_file("${PROJECT_SOURCE_DIR}/cmake/active_design.hpp.in"
    "${JEWEL_GENERATED_INCLUDE_DIR}/jewel/style/active_design.hpp" @ONLY)

add_library(jewel_render_api STATIC "${PROJECT_SOURCE_DIR}/src/render/api/image_sampling.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/path_sdf_cache.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/path_sdf_rasterizer.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/scene_builder.cpp")
add_library(jewel_platform_api STATIC "${PROJECT_SOURCE_DIR}/src/platform/api/module.cpp")

# 平台后端。把它并入聚合目标，使每个应用都能解析 `createPlatform()`；
# `JEWEL_PLATFORM` 在配置期已校验，因此只会存在匹配的后端。
add_library(jewel_platform_win32 STATIC
    "${PROJECT_SOURCE_DIR}/src/platform/win32/dwm_chrome.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_clipboard.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_dpi.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_fonts.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_image.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_input.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_platform.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_surface.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_system.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_window.cpp")

add_library(jewel_render_vulkan STATIC
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/batch.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/descriptor_set.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/image_texture.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/layer.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/instance_buffer.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/offscreen.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/text_atlas.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/pipeline.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/vulkan_command.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/vulkan_device.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/vulkan_frame.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/vulkan_loader.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/vulkan_swapchain.cpp")

set(JEWEL_MODULE_TARGETS
    jewel_core
    jewel_animation
    jewel_graphics
    jewel_text
    jewel_paint
    jewel_ui
    jewel_style_api
    jewel_render_api
    jewel_render_vulkan
    jewel_platform_api
    jewel_platform_win32)

foreach(module IN LISTS JEWEL_MODULE_TARGETS)
    target_include_directories(${module}
        PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(${module} PUBLIC jewel_language PRIVATE jewel_warnings)
    jewel_apply_ipo(${module})
endforeach()

target_link_libraries(jewel_platform_win32 PRIVATE jewel_platform_api jewel_core user32 ole32
    shell32 windowscodecs dwrite dwmapi imm32)
target_compile_definitions(jewel_platform_win32 PRIVATE UNICODE _UNICODE)
# 表面创建是平台层唯一与 Vulkan 相关的部分，且只存在于一个翻译单元中。
target_link_libraries(jewel_platform_win32 PRIVATE jewel_vulkan_headers)

target_link_libraries(jewel_render_vulkan
    PRIVATE jewel_render_api jewel_platform_api jewel_graphics jewel_core jewel_vulkan_headers)
jewel_add_render_shaders(jewel_render_vulkan "${CMAKE_CURRENT_BINARY_DIR}/shaders")

# 图形模块通过平台的成像 API（Windows 上是 WIC）解码，因此依赖内部解码接口，
# 而不依赖任何操作系统头文件。
target_link_libraries(jewel_graphics PRIVATE jewel_core jewel_platform_api)
# 动画模块只描述时间与取值，不接触 UI；画刷子通道与整刷插值需要图形原语，因此依赖图形模块
# （方向是单一的：图形模块不认识动画）。
target_link_libraries(jewel_animation PUBLIC jewel_core jewel_graphics)
# 文本模块拥有随仓库的 FreeType/HarfBuzz 栈；它们的头文件只出现在本模块内部，
# 不会进入公开头文件。系统字体枚举走平台的字体数据库，不直接调用 DirectWrite。
# 文本样式携带 `Brush`，因此文本模块链接图形原语。
target_link_libraries(jewel_text PRIVATE jewel_core jewel_graphics jewel_platform_api
    jewel_freetype jewel_harfbuzz)
target_include_directories(jewel_text PRIVATE
    "${JEWEL_FREETYPE_DIR}/include"
    "${JEWEL_HARFBUZZ_DIR}/src")

# 场景构建器把 `Shape` 与 `Brush` 摊平成实例，因此渲染 API 需要图形原语。
target_link_libraries(jewel_render_api PRIVATE jewel_core jewel_graphics)

# 排版 token 携带 `Font`、颜色 token 携带 `Brush`，因此样式模块同时暴露两者。
# 其生成的 active-design 头文件必须出现在每个使用方的包含路径上。
target_include_directories(jewel_style_api PUBLIC
    "$<BUILD_INTERFACE:${JEWEL_GENERATED_INCLUDE_DIR}>")
target_link_libraries(jewel_style_api PUBLIC jewel_core jewel_graphics jewel_text)
# 只有被选中的设计包会进入二进制：它经由 API 库间接链接，
# 应用与测试从不直接指定设计包目标。
target_link_libraries(jewel_style_api PUBLIC ${JEWEL_DESIGN_PACK_TARGET})

# 设计包按模块的方式构建（相同的包含根目录、警告与语言级别），但不并入聚合目标，
# 以免第二个设计包意外混入构建。
foreach(pack ${JEWEL_DESIGN_PACK_TARGET} ${JEWEL_DESIGN_VISUALS_TARGET})
    target_include_directories(${pack}
        PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(${pack} PUBLIC jewel_language PRIVATE jewel_warnings)
    target_link_libraries(${pack} PUBLIC jewel_core jewel_graphics jewel_text)
    jewel_apply_ipo(${pack})
endforeach()

# 视觉实现比 token 表多两样依赖：`Theme`（查询 token）与绘制记录器。
if(TARGET jewel_style_md3_visuals)
    target_link_libraries(jewel_style_md3_visuals PUBLIC jewel_style_api jewel_paint)
endif()
if(TARGET jewel_style_everyday_visuals)
    target_link_libraries(jewel_style_everyday_visuals PUBLIC jewel_style_api jewel_paint)
endif()

# UI 层驱动平台后端与渲染服务；设计语言宏告诉 `Application` 本次构建携带哪个
# 设计包。绘制会把文本布局转换为字形序列，因此场景构建器链接文本模块。
# `Widget::operator[]` 在公开头文件里返回动画目标，因此动画模块是公开依赖。
# 绘制记录器单独成库（`jewel_paint`），因为设计包的视觉实现也要用它。
# 控件绘制辅助要用主题 token（`jewel_style_api`）与动画（`jewel_animation`），
# 因此这两项也是 `jewel_paint` 的公开依赖。
target_link_libraries(jewel_paint PUBLIC jewel_animation jewel_graphics jewel_text jewel_style_api)

target_link_libraries(jewel_ui
    PUBLIC jewel_animation
    PRIVATE jewel_core jewel_graphics jewel_text jewel_platform_api jewel_platform_win32
            jewel_render_api jewel_paint jewel_style_api)

# 设计包的视觉实现（绘制 + 动画 + 度量）在独立目标里，由 `JEWEL_DESIGN` 一并选中。
# 它依赖 `jewel_style_api`（要用 `Theme`）与 `jewel_paint`（要画东西），而 `jewel_ui`
# 依赖它——包永远不依赖 `jewel_ui`，因此不会成环。
if(JEWEL_DESIGN_VISUALS_TARGET)
    target_link_libraries(jewel_ui PRIVATE ${JEWEL_DESIGN_VISUALS_TARGET})
endif()

# 构建矩阵属于二进制身份的一部分，因此对链接相应模块的代码可见。
target_compile_definitions(jewel_platform_api PUBLIC JEWEL_PLATFORM_NAME="${JEWEL_PLATFORM}")
target_compile_definitions(jewel_render_api PUBLIC JEWEL_RENDERER_NAME="${JEWEL_RENDERER}")
target_compile_definitions(jewel_style_api PUBLIC JEWEL_DESIGN_NAME="${JEWEL_DESIGN_RESOLVED}")
if(JEWEL_DESIGN_RESOLVED STREQUAL "everyday")
    target_compile_definitions(jewel_style_api PUBLIC JEWEL_DESIGN_IS_EVERYDAY=1)
elseif(JEWEL_DESIGN_RESOLVED STREQUAL "md3")
    target_compile_definitions(jewel_style_api PUBLIC JEWEL_DESIGN_IS_MD3=1)
endif()
# 测试与示例通过 `jewel_language` 取得当前设计包的宏，用于限定设计包专项测试。
target_compile_definitions(jewel_language INTERFACE JEWEL_DESIGN_NAME="${JEWEL_DESIGN_RESOLVED}")
if(JEWEL_DESIGN_RESOLVED STREQUAL "everyday")
    target_compile_definitions(jewel_language INTERFACE JEWEL_DESIGN_IS_EVERYDAY=1)
elseif(JEWEL_DESIGN_RESOLVED STREQUAL "md3")
    target_compile_definitions(jewel_language INTERFACE JEWEL_DESIGN_IS_MD3=1)
endif()
# 校验按配置选择开启；`DeviceDesc` 仍可强制打开。
target_compile_definitions(jewel_render_api PUBLIC
    "JEWEL_RENDER_VALIDATION_DEFAULT=$<AND:$<BOOL:${JEWEL_ENABLE_VULKAN_VALIDATION}>,$<CONFIG:Debug>>")

# 应用链接的聚合目标：`JewelUI::jewel`。链接期调优通过
# `JewelUI::link_options` 选择开启。
add_library(jewel INTERFACE)
add_library(JewelUI::jewel ALIAS jewel)
target_link_libraries(jewel INTERFACE ${JEWEL_MODULE_TARGETS})

# 仅对应用生效：Debug 保留控制台，其余配置使用图形子系统和标准 main 入口。
if(WIN32)
    set(jewel_gui_app "$<AND:$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>,$<NOT:$<CONFIG:Debug>>>")
    if(MSVC)
        target_link_options(jewel INTERFACE
            "$<${jewel_gui_app}:/SUBSYSTEM:WINDOWS>"
            "$<${jewel_gui_app}:/ENTRY:mainCRTStartup>")
    elseif(MINGW)
        target_link_options(jewel INTERFACE "$<${jewel_gui_app}:-mwindows>")
    endif()
    unset(jewel_gui_app)
endif()
