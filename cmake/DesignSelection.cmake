include_guard(GLOBAL)

# 设计语言是编译期选择：一个二进制只链接一个设计包。设计包到 M3.5 才引入；
# 在此之前只校验选择结果，并由 `JewelTargets.cmake` 导出为 `JEWEL_DESIGN_NAME`。

set(JEWEL_DESIGN "md3" CACHE STRING "Design language pack: md3 | fluent2 | fd2 | custom")
set_property(CACHE JEWEL_DESIGN PROPERTY STRINGS md3 fluent2 fd2 custom)

option(JEWEL_DESIGN_MULTI "Compile multiple design packs for runtime selection" OFF)

set(JEWEL_DESIGN_TARGET "" CACHE STRING "CMake target providing the custom design pack")

string(TOLOWER "${JEWEL_DESIGN}" _jewel_design_name)
if(_jewel_design_name STREQUAL "fd2")
    set(_jewel_design_name "fluent2")
endif()

if(NOT _jewel_design_name MATCHES "^(md3|fluent2|custom)$")
    message(FATAL_ERROR
        "JEWEL_DESIGN='${JEWEL_DESIGN}' is invalid; expected md3, fluent2, fd2 or custom.")
endif()

if(_jewel_design_name STREQUAL "custom" AND NOT JEWEL_DESIGN_TARGET)
    message(FATAL_ERROR "JEWEL_DESIGN=custom requires JEWEL_DESIGN_TARGET to name the pack target.")
endif()

set(JEWEL_DESIGN_RESOLVED "${_jewel_design_name}")
