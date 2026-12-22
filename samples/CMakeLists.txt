add_executable(hello_world hello_world/main.cpp)
add_executable(animation_showcase animation_showcase/main.cpp)
add_executable(custom_button_template custom_button_template/main.cpp)
add_executable(custom_control custom_control/main.cpp)
add_executable(control_gallery
    control_gallery/main.cpp
    control_gallery/source_link.cpp)
add_executable(state_machine state_machine/main.cpp)
add_executable(effects_showcase effects_showcase/main.cpp)
add_executable(window_modes window_modes/main.cpp)

# 在 S0.7 把平台层接到 `Application` 之前，这里临时直接加入 `src` 目录。
target_include_directories(hello_world PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(hello_world PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(hello_world)

target_link_libraries(custom_button_template
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(custom_button_template)

target_link_libraries(custom_control
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(custom_control)

target_link_libraries(control_gallery
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
if(WIN32)
    target_link_libraries(control_gallery PRIVATE shell32)
endif()
jewel_apply_ipo(control_gallery)
if(MSVC)
    # 画廊包含全部控件页面与模板，Debug 调试信息会超过对象文件的节数限制。
    target_compile_options(control_gallery PRIVATE /bigobj)
endif()

target_link_libraries(animation_showcase
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(animation_showcase)

target_link_libraries(state_machine
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(state_machine)

target_link_libraries(effects_showcase
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(effects_showcase)

target_link_libraries(window_modes
    PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(window_modes)
