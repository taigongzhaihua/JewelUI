cmake_minimum_required(VERSION 3.25)

project(JewelUI
    VERSION 0.1.0
    DESCRIPTION "Declarative, GPU-driven C++20 desktop UI framework"
    LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(JEWEL_TOP_LEVEL ON)
else()
    set(JEWEL_TOP_LEVEL OFF)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# --- Build matrix ------------------------------------------------------------

if(WIN32)
    set(JEWEL_HOST_PLATFORM win32)
elseif(APPLE)
    set(JEWEL_HOST_PLATFORM macos)
else()
    set(JEWEL_HOST_PLATFORM linux)
endif()

set(JEWEL_PLATFORM "${JEWEL_HOST_PLATFORM}" CACHE STRING "Target platform: win32 | linux | macos")
set_property(CACHE JEWEL_PLATFORM PROPERTY STRINGS win32 linux macos)

set(JEWEL_RENDERER "vulkan" CACHE STRING "Render backend: vulkan")
set_property(CACHE JEWEL_RENDERER PROPERTY STRINGS vulkan)

option(JEWEL_BUILD_TESTS "Build JewelUI tests" ${JEWEL_TOP_LEVEL})
option(JEWEL_BUILD_SAMPLES "Build JewelUI samples" ${JEWEL_TOP_LEVEL})
option(JEWEL_ENABLE_VULKAN_VALIDATION "Enable Vulkan validation layers in debug builds" ON)
option(JEWEL_USE_LTO "Enable link-time optimization in release builds" OFF)
option(JEWEL_STATIC_CRT "Link the MSVC runtime statically" OFF)
option(JEWEL_WARNINGS_AS_ERRORS "Treat warnings in JewelUI code as errors" ON)

if(NOT "${JEWEL_PLATFORM}" STREQUAL "${JEWEL_HOST_PLATFORM}")
    message(FATAL_ERROR
        "JEWEL_PLATFORM='${JEWEL_PLATFORM}' does not match the host platform "
        "'${JEWEL_HOST_PLATFORM}'; cross-compilation is not supported yet.")
endif()

if(NOT "${JEWEL_PLATFORM}" STREQUAL "win32")
    message(FATAL_ERROR
        "JEWEL_PLATFORM='${JEWEL_PLATFORM}' is not implemented yet; only 'win32' is available.")
endif()

if(NOT "${JEWEL_RENDERER}" STREQUAL "vulkan")
    message(FATAL_ERROR
        "JEWEL_RENDERER='${JEWEL_RENDERER}' is not implemented yet; only 'vulkan' is available.")
endif()

if(JEWEL_STATIC_CRT)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

# version.hpp is the single source consumers see; keep it in sync with project().
file(READ "${PROJECT_SOURCE_DIR}/include/jewel/core/version.hpp" JEWEL_VERSION_HEADER)
foreach(part MAJOR MINOR PATCH)
    string(REGEX MATCH "JEWEL_VERSION_${part} ([0-9]+)" version_match "${JEWEL_VERSION_HEADER}")
    if(version_match STREQUAL "")
        message(FATAL_ERROR "include/jewel/core/version.hpp does not define JEWEL_VERSION_${part}.")
    endif()
    if(NOT "${CMAKE_MATCH_1}" STREQUAL "${PROJECT_VERSION_${part}}")
        message(FATAL_ERROR
            "Version mismatch: project() is ${PROJECT_VERSION} but JEWEL_VERSION_${part} is "
            "${CMAKE_MATCH_1}.")
    endif()
endforeach()

# --- Modules ----------------------------------------------------------------

include(CompilerOptions)
include(DesignSelection)
include(ThirdParty)
include(ShaderCompile)
include(JewelTargets)

add_subdirectory(third_party)

if(JEWEL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(JEWEL_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()

if(JEWEL_TOP_LEVEL)
    message(STATUS "")
    message(STATUS "JewelUI ${PROJECT_VERSION} (${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})")
    message(STATUS "  platform          : ${JEWEL_PLATFORM}")
    message(STATUS "  renderer          : ${JEWEL_RENDERER}")
    message(STATUS "  design            : ${JEWEL_DESIGN_RESOLVED} (multi-pack: ${JEWEL_DESIGN_MULTI})")
    message(STATUS "  vulkan validation : ${JEWEL_ENABLE_VULKAN_VALIDATION}")
    message(STATUS "  lto               : ${JEWEL_USE_LTO}")
    message(STATUS "  static crt        : ${JEWEL_STATIC_CRT}")
    message(STATUS "  warnings as errors: ${JEWEL_WARNINGS_AS_ERRORS}")
    message(STATUS "  tests / samples   : ${JEWEL_BUILD_TESTS} / ${JEWEL_BUILD_SAMPLES}")
    message(STATUS "")
endif()
