add_executable(jewel_core_tests
    core/binding_tests.cpp
    core/collection_tests.cpp
    core/computed_tests.cpp
    core/dispatcher_tests.cpp
    core/frame_clock_tests.cpp
    core/log_tests.cpp
    core/object_tests.cpp
    core/property_tests.cpp
    core/ref_tests.cpp
    core/result_tests.cpp
    core/task_tests.cpp)

target_include_directories(jewel_core_tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/tests")

target_link_libraries(jewel_core_tests PRIVATE
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_core_tests)

foreach(group asyncvalue binding collection computed dispatcher frameclock log object
        property ref result scheduler task)
    add_test(NAME "core.${group}" COMMAND jewel_core_tests "[${group}]")
endforeach()

add_subdirectory(animation)
add_subdirectory(graphics)
add_subdirectory(style)
add_subdirectory(ui)
add_subdirectory(text)

if(JEWEL_PLATFORM STREQUAL "win32")
    add_subdirectory(platform)
endif()

if(JEWEL_RENDERER STREQUAL "vulkan")
    add_subdirectory(render)
endif()
