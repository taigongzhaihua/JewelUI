include_guard(GLOBAL)

# JewelUI builds with a strict warning baseline. Vendor code never links the
# targets below: see ThirdParty.cmake.

# Requirements that leak into consumers because they affect how the public
# headers are parsed (the headers static_assert on __cplusplus).
add_library(jewel_language INTERFACE)
add_library(JewelUI::language ALIAS jewel_language)

target_compile_features(jewel_language INTERFACE cxx_std_20)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(jewel_language INTERFACE /Zc:__cplusplus)
endif()

# Warning and code-generation baseline for framework code, tests and samples.
add_library(jewel_warnings INTERFACE)
add_library(JewelUI::warnings ALIAS jewel_warnings)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(jewel_warnings INTERFACE
        /utf-8
        /permissive-
        /Zc:preprocessor
        /EHsc
        /GR
        /W4
        /sdl
        /guard:cf
        $<$<NOT:$<CONFIG:Debug>>:/Gy>
        $<$<NOT:$<CONFIG:Debug>>:/Gw>)
    if(JEWEL_WARNINGS_AS_ERRORS)
        target_compile_options(jewel_warnings INTERFACE /WX)
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|GNU)$")
    target_compile_options(jewel_warnings INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        $<$<CONFIG:Debug>:-fno-omit-frame-pointer>
        $<$<NOT:$<CONFIG:Debug>>:-ffunction-sections>
        $<$<NOT:$<CONFIG:Debug>>:-fdata-sections>)
    if(JEWEL_WARNINGS_AS_ERRORS)
        target_compile_options(jewel_warnings INTERFACE -Werror)
    endif()
else()
    message(WARNING "JewelUI has no warning baseline for '${CMAKE_CXX_COMPILER_ID}'.")
endif()

# Options for the final link step of executables and shared libraries.
add_library(jewel_link_options INTERFACE)
add_library(JewelUI::link_options ALIAS jewel_link_options)

if(MSVC)
    target_link_options(jewel_link_options INTERFACE
        /guard:cf
        $<$<NOT:$<CONFIG:Debug>>:/OPT:REF>
        $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>)
else()
    target_link_options(jewel_link_options INTERFACE
        $<$<NOT:$<CONFIG:Debug>>:-Wl,--gc-sections>)
endif()

if(JEWEL_USE_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT jewel_ipo_supported OUTPUT jewel_ipo_error LANGUAGES CXX)
    if(NOT jewel_ipo_supported)
        message(FATAL_ERROR "JEWEL_USE_LTO=ON but the toolchain cannot do IPO: ${jewel_ipo_error}")
    endif()
endif()

# IPO is only meaningful in optimized configurations; Debug stays incremental.
function(jewel_apply_ipo target)
    if(NOT JEWEL_USE_LTO)
        return()
    endif()
    set_target_properties(${target} PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION_DEBUG OFF
        INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
        INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON
        INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON)
endfunction()
