add_subdirectory(header_hygiene)
add_subdirectory(unit)
add_subdirectory(perf)

if(JEWEL_RENDERER STREQUAL "vulkan")
    add_subdirectory(golden)
endif()
