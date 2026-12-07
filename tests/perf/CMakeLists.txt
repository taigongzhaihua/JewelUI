add_executable(jewel_perf_tests
    batching.cpp
    boolean_bench.cpp
    effects.cpp
    hit_bench.cpp
    layout_bench.cpp
    sdf_batch.cpp
    scene_bench.cpp
    text_layout_bench.cpp)

target_include_directories(jewel_perf_tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/tests")

target_link_libraries(jewel_perf_tests PRIVATE
    jewel_render_vulkan
    jewel_ui
    jewel_render_api
    jewel_graphics
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_perf_tests)

foreach(group batch boolean hit layout scene timing)
    add_test(NAME "perf.${group}" COMMAND jewel_perf_tests "[perf][${group}]")
endforeach()
