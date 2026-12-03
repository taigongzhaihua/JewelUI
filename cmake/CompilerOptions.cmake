include_guard(GLOBAL)

# JewelUI 以严格的警告基线编译。第三方代码不链接下列目标，
# 见 `ThirdParty.cmake`。

# 这些要求会传递给使用方，因为它们影响公开头文件的解析方式：
# 头文件对 `__cplusplus` 做了 `static_assert`。
add_library(jewel_language INTERFACE)
add_library(JewelUI::language ALIAS jewel_language)

target_compile_features(jewel_language INTERFACE cxx_std_20)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(jewel_language INTERFACE /Zc:__cplusplus)
endif()

# 框架代码、测试与示例共用的警告与代码生成基线。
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

# 可执行文件与共享库最终链接步骤的选项。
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

# IPO 只在优化配置下有意义；Debug 保持增量构建。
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
