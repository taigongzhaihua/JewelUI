set(JEWEL_PUBLIC_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/include")
set(JEWEL_FORBIDDEN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/forbidden_includes.txt")

file(GLOB_RECURSE JEWEL_PUBLIC_HEADERS CONFIGURE_DEPENDS
    "${JEWEL_PUBLIC_INCLUDE_DIR}/jewel/*.hpp")
list(SORT JEWEL_PUBLIC_HEADERS)

# 1) 禁止的 include 与类型模式，在配置阶段和 `ctest` 运行中都会报告。

set(JEWEL_SCAN_COMMAND
    "${CMAKE_COMMAND}"
    "-DJEWEL_INCLUDE_DIR=${JEWEL_PUBLIC_INCLUDE_DIR}"
    "-DJEWEL_FORBIDDEN_FILE=${JEWEL_FORBIDDEN_FILE}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/scan.cmake")

execute_process(
    COMMAND ${JEWEL_SCAN_COMMAND}
    RESULT_VARIABLE scan_result
    OUTPUT_VARIABLE scan_output
    ERROR_VARIABLE scan_output)
if(NOT scan_result EQUAL 0)
    message(FATAL_ERROR "Public header hygiene failed:\n${scan_output}")
endif()

add_test(NAME header_hygiene.scan COMMAND ${JEWEL_SCAN_COMMAND})

# 2) 所有公开头文件在同一个翻译单元里一起包含。

# 编译该翻译单元本身就是测试：属性键声明的内联入口引用了控件内部实现，链接它只会
# 把整个 UI 栈拖进来，却不带来额外覆盖。用对象库可以把检查限定为“这些头文件是否
# 彼此兼容”。
add_library(jewel_header_hygiene_include_all OBJECT include_all.cpp)
target_include_directories(jewel_header_hygiene_include_all
    PRIVATE "${JEWEL_PUBLIC_INCLUDE_DIR}")
target_link_libraries(jewel_header_hygiene_include_all
    PRIVATE jewel_language jewel_warnings jewel_link_options)
jewel_apply_ipo(jewel_header_hygiene_include_all)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/include_all.cpp" INCLUDE_ALL_SOURCE)

# 3) 每个公开头文件仅凭 `-I include` 就能独立编译。

foreach(header IN LISTS JEWEL_PUBLIC_HEADERS)
    file(RELATIVE_PATH relative "${JEWEL_PUBLIC_INCLUDE_DIR}" "${header}")
    file(TO_CMAKE_PATH "${relative}" relative)
    string(MAKE_C_IDENTIFIER "${relative}" header_id)

    if(NOT INCLUDE_ALL_SOURCE MATCHES "#include <${relative}>")
        message(FATAL_ERROR
            "tests/header_hygiene/include_all.cpp must include <${relative}>.")
    endif()

    set(source "${CMAKE_CURRENT_BINARY_DIR}/standalone/${header_id}.cpp")
    file(WRITE "${source}" "#include <${relative}>\n")

    add_library("jewel_header_standalone_${header_id}" OBJECT "${source}")
    target_include_directories("jewel_header_standalone_${header_id}"
        PRIVATE "${JEWEL_PUBLIC_INCLUDE_DIR}")
    target_link_libraries("jewel_header_standalone_${header_id}"
        PRIVATE jewel_language jewel_warnings)
endforeach()
