add_executable(hello_world hello_world/main.cpp)

# Temporary until S0.7 wires the platform layer behind Application.
target_include_directories(hello_world PRIVATE "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(hello_world PRIVATE JewelUI::jewel JewelUI::link_options JewelUI::warnings)
jewel_apply_ipo(hello_world)
