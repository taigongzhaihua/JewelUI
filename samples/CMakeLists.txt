add_executable(hello_world hello_world/main.cpp)
target_link_libraries(hello_world PRIVATE JewelUI::jewel JewelUI::link_options)
jewel_apply_ipo(hello_world)
