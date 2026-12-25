add_executable(jewel_ui_tests
    application_tests.cpp
    badge_tests.cpp
    behavior_tests.cpp
    card_tests.cpp
    combo_box_tests.cpp
    controls_tests.cpp
    dialog_tests.cpp
    command_line_tests.cpp
    control_state_tests.cpp
    element_build_tests.cpp
    everyday_visual_tests.cpp
    expander_tests.cpp
    fab_tests.cpp
    frame_tests.cpp
    input_tests.cpp
    layout_controls_tests.cpp
    layout_tests.cpp
    list_template_tests.cpp
    navigation_view_tests.cpp
    number_box_tests.cpp
    page_tests.cpp
    paint_tests.cpp
    property_tests.cpp
    range_slider_tests.cpp
    reconciler_tests.cpp
    scene_cache_tests.cpp
    search_box_tests.cpp
    snackbar_service_tests.cpp
    snackbar_tests.cpp
    split_button_tests.cpp
    split_view_tests.cpp
    title_bar_tests.cpp
    tooltip_service_tests.cpp
    tree_view_tests.cpp
    state_machine_tests.cpp
    tab_control_tests.cpp
    template_tests.cpp
    text_box_tests.cpp
    visual_states_tests.cpp
    widget_tests.cpp
    window_tests.cpp)

target_include_directories(jewel_ui_tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/tests")

target_link_libraries(jewel_ui_tests PRIVATE
    jewel_ui
    jewel_render_vulkan
    jewel_platform_win32
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_ui_tests)

if(MSVC)
    # 控件测试实例化大量模板，Debug 调试信息会超过对象文件的节数限制。
    target_compile_options(jewel_ui_tests PRIVATE /bigobj)
endif()

foreach(group application badge behavior card commandline combobox controls controlstate dialog elementbuild everyday expander fab frame input layout
        layoutcontrols listtemplate navigationview numberbox page paint property rangeslider reconciler scenecache searchbox snackbar snackbarservice
        splitbutton splitview statemachine tabcontrol tabitem template textbox titlebar tooltipservice treeview
        visualstates
        widget window)
    add_test(NAME "ui.${group}" COMMAND jewel_ui_tests "[${group}]")
endforeach()
