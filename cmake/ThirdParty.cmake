include_guard(GLOBAL)

set(JEWEL_THIRD_PARTY_DIR "${PROJECT_SOURCE_DIR}/third_party"
    CACHE PATH "Root of the vendored third-party sources")

# 只提供 Vulkan 头文件：加载器（`vulkan-1.dll`）在运行期解析，因此不链接
# SDK 库。该头文件路径不会传给 JewelUI 的使用方。
add_library(jewel_vulkan_headers INTERFACE)
target_include_directories(jewel_vulkan_headers INTERFACE
    "${JEWEL_THIRD_PARTY_DIR}/vulkan-headers/include")

# 随仓库提供的库关闭警告、在上游允许时关闭异常与 RTTI 构建，
# 并且从不把它们的头文件目录传给使用方。FreeType 与 HarfBuzz 分别在
# `FreeType.cmake` 与 `HarfBuzz.cmake` 中定义。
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
