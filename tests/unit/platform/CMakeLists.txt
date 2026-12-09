add_executable(jewel_platform_tests
    clipboard_tests.cpp
    display_tests.cpp
    input_tests.cpp
    window_tests.cpp)

target_include_directories(jewel_platform_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_platform_tests PRIVATE
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_platform_tests)

foreach(group clipboard display input window)
    add_test(NAME "platform.${group}" COMMAND jewel_platform_tests "[${group}]")
endforeach()
