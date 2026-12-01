add_executable(jewel_graphics_tests
    brush_tests.cpp
    color_tests.cpp
    geometry_tests.cpp
    image_brush_tests.cpp
    transform_tests.cpp)

target_link_libraries(jewel_graphics_tests PRIVATE
    jewel_graphics
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_graphics_tests)

foreach(group bitmap brush color geometry imagebrush transform)
    add_test(NAME "graphics.${group}" COMMAND jewel_graphics_tests "[${group}]")
endforeach()
