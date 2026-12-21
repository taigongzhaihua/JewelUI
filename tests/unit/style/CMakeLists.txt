add_executable(jewel_style_tests everyday_tests.cpp md3_tests.cpp standard_icons_tests.cpp
    theme_tests.cpp)

target_include_directories(jewel_style_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_style_tests PRIVATE
    jewel_style_api
    jewel_text
    jewel_graphics
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_style_tests)

foreach(group theme md3 everyday icons)
    add_test(NAME "style.${group}" COMMAND jewel_style_tests "[${group}]")
endforeach()

add_executable(jewel_icon_linkage_probe standard_icons_linkage_probe.cpp)
target_link_libraries(jewel_icon_linkage_probe PRIVATE
    jewel_style_api
    jewel_core
    jewel_graphics
    jewel_platform_win32
    jewel_platform_api
    jewel_language
    jewel_warnings
    jewel_link_options)
jewel_apply_ipo(jewel_icon_linkage_probe)
add_test(NAME style.iconlinkage COMMAND jewel_icon_linkage_probe)
