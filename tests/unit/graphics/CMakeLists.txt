add_executable(jewel_graphics_tests
    bitmap_tests.cpp
    boolean_tests.cpp
    brush_tests.cpp
    color_tests.cpp
    dash_tests.cpp
    geometry_tests.cpp
    image_brush_tests.cpp
    path_shape_tests.cpp
    path_tests.cpp
    sdf_tests.cpp
    shape_hit_tests.cpp
    shape_tests.cpp
    stroke_tests.cpp
    svg_tests.cpp
    transform_tests.cpp)

target_include_directories(jewel_graphics_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_graphics_tests PRIVATE
    jewel_graphics
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_graphics_tests)

foreach(group bitmap boolean brush color dash geometry hit imagebrush path pathshape sdf shape stroke svg transform)
    add_test(NAME "graphics.${group}" COMMAND jewel_graphics_tests "[${group}]")
endforeach()
