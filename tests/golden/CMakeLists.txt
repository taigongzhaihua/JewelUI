add_executable(jewel_golden_tests
    "${PROJECT_SOURCE_DIR}/samples/control_gallery/source_link.cpp"
    device/incremental_repaint.cpp
    effects/blur_brush.cpp
    effects/shadow.cpp
    effects/layer_blur.cpp
    effects/layer_opacity.cpp
    sdf/basic_shapes.cpp
    sdf/dash_border.cpp
    sdf/path_fill.cpp
    sdf/stroke_basic.cpp
    svg/basic_icons.cpp
    style/md3_theme.cpp
    text/basic_text.cpp
    text/decorations.cpp
    ui/basic_paint.cpp
    ui/control_states.cpp
    ui/controls_md3.cpp
    ui/in_window_dialog.cpp
    ui/custom_template.cpp
    ui/image_brush.cpp
    ui/layout_controls.cpp
    ui/text_repaint.cpp)

target_include_directories(jewel_golden_tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/tests"
    "${PROJECT_SOURCE_DIR}/samples/control_gallery")

target_link_libraries(jewel_golden_tests PRIVATE
    jewel_render_vulkan
    jewel_render_api
    jewel_graphics
    jewel_text
    jewel_ui
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_golden_tests)
if(WIN32)
    target_link_libraries(jewel_golden_tests PRIVATE shell32)
endif()

if(MSVC)
    # 黄金测试包含全部控件与 Catch2，Debug 调试信息会超过对象文件的节数限制。
    target_compile_options(jewel_golden_tests PRIVATE /bigobj)
endif()

foreach(group effects sdf stroke style svg text ui device)
    add_test(NAME "golden.${group}" COMMAND jewel_golden_tests "[golden][${group}]")
endforeach()
