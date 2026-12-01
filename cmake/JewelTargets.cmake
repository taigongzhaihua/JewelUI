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
add_library(jewel_graphics STATIC "${PROJECT_SOURCE_DIR}/src/graphics/module.cpp")
add_library(jewel_text STATIC "${PROJECT_SOURCE_DIR}/src/text/module.cpp")
add_library(jewel_ui STATIC "${PROJECT_SOURCE_DIR}/src/ui/module.cpp")
add_library(jewel_style_api STATIC "${PROJECT_SOURCE_DIR}/src/style/api/module.cpp")
add_library(jewel_render_api STATIC "${PROJECT_SOURCE_DIR}/src/render/api/module.cpp")
add_library(jewel_platform_api STATIC "${PROJECT_SOURCE_DIR}/src/platform/api/module.cpp")

# Platform back end. Join it to the aggregate so createPlatform() resolves for
# every application; JEWEL_PLATFORM is validated at configure time, so only the
# matching back end ever exists.
add_library(jewel_platform_win32 STATIC
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_dpi.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_input.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_platform.cpp"
    "${PROJECT_SOURCE_DIR}/src/platform/win32/win32_window.cpp")

set(JEWEL_MODULE_TARGETS
    jewel_core
    jewel_graphics
    jewel_text
    jewel_ui
    jewel_style_api
    jewel_render_api
    jewel_platform_api
    jewel_platform_win32)

foreach(module IN LISTS JEWEL_MODULE_TARGETS)
    target_include_directories(${module}
        PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(${module} PUBLIC jewel_language PRIVATE jewel_warnings)
    jewel_apply_ipo(${module})
endforeach()

target_link_libraries(jewel_platform_win32 PRIVATE jewel_platform_api jewel_core user32 ole32)
target_compile_definitions(jewel_platform_win32 PRIVATE UNICODE _UNICODE)

# The build matrix is part of the binary identity, so it is visible to code
# that links the corresponding module.
target_compile_definitions(jewel_platform_api PUBLIC JEWEL_PLATFORM_NAME="${JEWEL_PLATFORM}")
target_compile_definitions(jewel_render_api PUBLIC JEWEL_RENDERER_NAME="${JEWEL_RENDERER}")
target_compile_definitions(jewel_style_api PUBLIC JEWEL_DESIGN_NAME="${JEWEL_DESIGN_RESOLVED}")

# Aggregate target applications link: JewelUI::jewel. Link-time tuning is
# opt-in through JewelUI::link_options.
add_library(jewel INTERFACE)
add_library(JewelUI::jewel ALIAS jewel)
target_link_libraries(jewel INTERFACE ${JEWEL_MODULE_TARGETS})
