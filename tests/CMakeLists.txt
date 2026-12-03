add_subdirectory(header_hygiene)
add_subdirectory(unit)
add_subdirectory(perf)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME comment_style
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/check_comments.py" --all
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

if(JEWEL_RENDERER STREQUAL "vulkan")
    add_subdirectory(golden)
endif()
