add_executable(jewel_perf_tests
    boolean_bench.cpp
    hit_bench.cpp
    layout_bench.cpp
    sdf_batch.cpp)

target_include_directories(jewel_perf_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_perf_tests PRIVATE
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

foreach(group batch boolean hit layout timing)
    add_test(NAME "perf.${group}" COMMAND jewel_perf_tests "[perf][${group}]")
endforeach()
