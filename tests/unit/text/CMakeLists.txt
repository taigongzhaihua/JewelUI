add_executable(jewel_text_tests
    fallback_tests.cpp
    font_tests.cpp
    layout_tests.cpp
    library_tests.cpp
    rasterizer_tests.cpp
    shaping_tests.cpp)

target_include_directories(jewel_text_tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/tests")

target_link_libraries(jewel_text_tests PRIVATE
    jewel_text
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_text_tests)

foreach(group fallback font layout rasterizer shaping text thirdparty)
    add_test(NAME "text.${group}" COMMAND jewel_text_tests "[${group}]")
endforeach()
