include_guard(GLOBAL)

set(JEWEL_THIRD_PARTY_DIR "${PROJECT_SOURCE_DIR}/third_party"
    CACHE PATH "Root of the vendored third-party sources")

# Vulkan headers only: the loader (vulkan-1.dll) is resolved at run time, so no
# SDK library is linked. The include path never reaches a consumer of JewelUI.
add_library(jewel_vulkan_headers INTERFACE)
target_include_directories(jewel_vulkan_headers INTERFACE
    "${JEWEL_THIRD_PARTY_DIR}/vulkan-headers/include")

# Vendored libraries are built with warnings disabled, without exceptions or
# RTTI where upstream allows it, and never export their include directories to
# consumers. FreeType and HarfBuzz live in FreeType.cmake and HarfBuzz.cmake.
function(jewel_mark_third_party target)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W0)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|GNU)$")
        target_compile_options(${target} PRIVATE -w)
    endif()
    set_target_properties(${target} PROPERTIES
        CXX_CLANG_TIDY ""
        INTERPROCEDURAL_OPTIMIZATION OFF)
endfunction()

include(FreeType)
include(HarfBuzz)
