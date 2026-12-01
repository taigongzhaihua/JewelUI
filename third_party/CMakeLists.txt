# Vendored third-party sources. Fixed versions, never part of the published
# library, and built without the framework warning baseline.

if(JEWEL_BUILD_TESTS)
    # Catch2 v3 amalgamated distribution; test-only dependency.
    add_library(jewel_catch2 STATIC catch2/catch_amalgamated.cpp)
    target_include_directories(jewel_catch2 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/catch2")
    jewel_mark_third_party(jewel_catch2)
endif()
