add_executable(jewel_style_tests everyday_tests.cpp md3_tests.cpp theme_tests.cpp)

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

foreach(group theme md3 everyday)
    add_test(NAME "style.${group}" COMMAND jewel_style_tests "[${group}]")
endforeach()
