add_executable(jewel_animation_tests
    group_tests.cpp
    timeline_tests.cpp)

target_include_directories(jewel_animation_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(jewel_animation_tests PRIVATE
    jewel_animation
    jewel_catch2
    jewel_language
    jewel_warnings)

jewel_apply_ipo(jewel_animation_tests)

foreach(group easing group keyframes timeline tween)
    add_test(NAME "anim.${group}" COMMAND jewel_animation_tests "[${group}]")
endforeach()
