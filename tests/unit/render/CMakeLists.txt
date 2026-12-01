add_executable(jewel_render_tests render_tests.cpp scene_builder_tests.cpp)

target_include_directories(jewel_render_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_render_tests PRIVATE
    jewel_render_vulkan
    jewel_render_api
    jewel_graphics
    jewel_platform_win32
    jewel_platform_api
    jewel_core
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_render_tests)

foreach(group device frames threading swapchain scenebuilder)
    add_test(NAME "render.${group}" COMMAND jewel_render_tests "[${group}]")
endforeach()
