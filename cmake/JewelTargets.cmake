include_guard(GLOBAL)

# Module targets. Each one owns a directory under src/ and only exposes the
# public header root; internal and third-party include paths stay PRIVATE.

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
add_library(jewel_graphics STATIC
    "${PROJECT_SOURCE_DIR}/src/graphics/bitmap.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/brush.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/color.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/image_brush.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/sdf.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/shape.cpp"
    "${PROJECT_SOURCE_DIR}/src/graphics/stroke.cpp"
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
    "${PROJECT_SOURCE_DIR}/src/ui/behaviors/behavior_collection.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/behaviors/behavior_handle.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/command_line.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/component.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/content_control.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/control.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/border.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/button.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/builtin_factories.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/canvas.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/control_paint.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/dock.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/grid.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/image.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/scroll_viewer.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/stack.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/text_block.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/text_box.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/toggle_switch.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/controls/wrap.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/display_list.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/element.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/focus_manager.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/hit_test.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/input_router.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/layout_engine.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/layout_result.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/layout_snapshot.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/paint_context.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/panel.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/property_key.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/reconciler.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/render_service.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/scene_builder.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/templates/template_instantiation.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/templates/template_registry.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/widget.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/widget_factory.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/window.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/window_registry.cpp")
add_library(jewel_style_api STATIC
    "${PROJECT_SOURCE_DIR}/src/style/design_pack.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/theme.cpp")

# Design language packs. A pack owns its token tables and is a compile-time choice:
# CMake generates one header naming the selected pack, and that is the only place a
# pack is referenced (design 08 §3.2). A pack depends on the public headers and the
# graphics/text primitives, never on jewel_style_api, so the link graph stays acyclic
# while the API library can still resolve `ActiveDesign`.
add_library(jewel_style_md3 STATIC
    "${PROJECT_SOURCE_DIR}/src/style/md3/color_scheme.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/md3_pack.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/motion.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/shape_scale.cpp"
    "${PROJECT_SOURCE_DIR}/src/style/md3/type_scale.cpp")

set(JEWEL_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(JEWEL_DESIGN_PACK_TARGET "")
if(JEWEL_DESIGN_RESOLVED STREQUAL "md3")
    set(JEWEL_DESIGN_PACK_TARGET jewel_style_md3)
    set(JEWEL_ACTIVE_DESIGN_INCLUDE "#include <jewel/style/md3.hpp>")
    set(JEWEL_ACTIVE_DESIGN_TYPE "jewel::style::md3::Design")
elseif(JEWEL_DESIGN_RESOLVED STREQUAL "fluent2")
    message(FATAL_ERROR
        "JEWEL_DESIGN=fluent2 is not implemented yet; the Fluent 2 pack arrives in S4.6. "
        "Use JEWEL_DESIGN=md3.")
endif()
if(NOT JEWEL_DESIGN_PACK_TARGET)
    message(FATAL_ERROR
        "JEWEL_DESIGN=${JEWEL_DESIGN_RESOLVED} needs a pack target; custom packs are wired "
        "through JEWEL_DESIGN_TARGET in S4.6.")
endif()
message(STATUS "design pack      : ${JEWEL_DESIGN_RESOLVED} (${JEWEL_ACTIVE_DESIGN_TYPE})")
configure_file("${PROJECT_SOURCE_DIR}/cmake/active_design.hpp.in"
    "${JEWEL_GENERATED_INCLUDE_DIR}/jewel/style/active_design.hpp" @ONLY)

add_library(jewel_render_api STATIC "${PROJECT_SOURCE_DIR}/src/render/scene_builder.cpp")
add_library(jewel_platform_api STATIC "${PROJECT_SOURCE_DIR}/src/platform/api/module.cpp")

# Platform back end. Join it to the aggregate so createPlatform() resolves for
# every application; JEWEL_PLATFORM is validated at configure time, so only the
# matching back end ever exists.
add_library(jewel_platform_win32 STATIC
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_dpi.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_fonts.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_image.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_input.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_platform.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_surface.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_window.cpp")

add_library(jewel_render_vulkan STATIC
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/batch.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/vulkan/descriptor_set.cpp"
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
    jewel_graphics
    jewel_text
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
    shell32 windowscodecs dwrite)
target_compile_definitions(jewel_platform_win32 PRIVATE UNICODE _UNICODE)
# Surface creation is the only Vulkan-aware part of the platform layer and it
# lives in a single translation unit.
target_link_libraries(jewel_platform_win32 PRIVATE jewel_vulkan_headers)

target_link_libraries(jewel_render_vulkan
    PRIVATE jewel_render_api jewel_platform_api jewel_graphics jewel_core jewel_vulkan_headers)
jewel_add_render_shaders(jewel_render_vulkan "${CMAKE_CURRENT_BINARY_DIR}/shaders")

# Graphics decodes through the platform's imaging API (WIC on Windows), so it
# depends on the internal codec interface, not on any OS headers.
target_link_libraries(jewel_graphics PRIVATE jewel_core jewel_platform_api)
# Text owns the vendored FreeType/HarfBuzz stack; their headers stay inside this
# translation unit and never reach a public header. System font enumeration goes
# through the platform's font database, not through DirectWrite directly. Text
# styles carry Brushes, so the text module links the graphics primitives.
target_link_libraries(jewel_text PRIVATE jewel_core jewel_graphics jewel_platform_api
    jewel_freetype jewel_harfbuzz)
target_include_directories(jewel_text PRIVATE
    "${JEWEL_FREETYPE_DIR}/include"
    "${JEWEL_HARFBUZZ_DIR}/src")

# The scene builder flattens Shapes and Brushes into instances, so the render API
# needs the graphics primitives.
target_link_libraries(jewel_render_api PRIVATE jewel_core jewel_graphics)

# Typography tokens carry Fonts and colour tokens carry Brushes, so the style module
# exposes both. Its generated active-design header has to be on the include path of
# every consumer.
target_include_directories(jewel_style_api PUBLIC
    "$<BUILD_INTERFACE:${JEWEL_GENERATED_INCLUDE_DIR}>")
target_link_libraries(jewel_style_api PUBLIC jewel_core jewel_graphics jewel_text)
# Only the selected pack reaches a binary: it is linked through the API library, so
# applications and tests never name a pack target themselves.
target_link_libraries(jewel_style_api PUBLIC ${JEWEL_DESIGN_PACK_TARGET})

# Packs are built like modules (same include roots, warnings and language level) but
# stay out of the aggregate so a second pack can never slip into a build by accident.
foreach(pack ${JEWEL_DESIGN_PACK_TARGET})
    target_include_directories(${pack}
        PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(${pack} PUBLIC jewel_language PRIVATE jewel_warnings)
    target_link_libraries(${pack} PUBLIC jewel_core jewel_graphics jewel_text)
    jewel_apply_ipo(${pack})
endforeach()

# The UI layer drives the platform back end and the render service; the design
# language define tells Application which pack this build ships. Painting turns
# text layouts into glyph runs, so the scene builder links the text module.
target_link_libraries(jewel_ui
    PRIVATE jewel_core jewel_graphics jewel_text jewel_platform_api jewel_platform_win32
            jewel_render_api jewel_style_api)

# The build matrix is part of the binary identity, so it is visible to code
# that links the corresponding module.
target_compile_definitions(jewel_platform_api PUBLIC JEWEL_PLATFORM_NAME="${JEWEL_PLATFORM}")
target_compile_definitions(jewel_render_api PUBLIC JEWEL_RENDERER_NAME="${JEWEL_RENDERER}")
target_compile_definitions(jewel_style_api PUBLIC JEWEL_DESIGN_NAME="${JEWEL_DESIGN_RESOLVED}")
# Validation is opt-in per configuration; DeviceDesc can still force it on.
target_compile_definitions(jewel_render_api PUBLIC
    "JEWEL_RENDER_VALIDATION_DEFAULT=$<AND:$<BOOL:${JEWEL_ENABLE_VULKAN_VALIDATION}>,$<CONFIG:Debug>>")

# Aggregate target applications link: JewelUI::jewel. Link-time tuning is
# opt-in through JewelUI::link_options.
add_library(jewel INTERFACE)
add_library(JewelUI::jewel ALIAS jewel)
target_link_libraries(jewel INTERFACE ${JEWEL_MODULE_TARGETS})
