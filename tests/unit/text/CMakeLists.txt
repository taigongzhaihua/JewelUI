add_executable(jewel_text_tests library_tests.cpp)

target_include_directories(jewel_text_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_text_tests PRIVATE
    jewel_text
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_text_tests)

foreach(group text thirdparty)
    add_test(NAME "text.${group}" COMMAND jewel_text_tests "[${group}]")
endforeach()
