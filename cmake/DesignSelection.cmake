include_guard(GLOBAL)

# 设计语言是编译期选择：一个二进制只链接一个设计包。设计包到 M3.5 才引入；
# 在此之前只校验选择结果，并由 `JewelTargets.cmake` 导出为 `JEWEL_DESIGN_NAME`。

# 默认外观是面向 PC 的 `everyday`；`md3` 作为备选保留，`fluent2/fd2` 后续加入。
# 已有构建目录的 CMake cache 会保留旧值（例如 `md3`），切换默认后需要重新配置或传
# `-DJEWEL_DESIGN=everyday`。
set(JEWEL_DESIGN "everyday" CACHE STRING "Design language pack: everyday | md3 | fluent2 | fd2 | custom")
set_property(CACHE JEWEL_DESIGN PROPERTY STRINGS everyday md3 fluent2 fd2 custom)

option(JEWEL_DESIGN_MULTI "Compile multiple design packs for runtime selection" OFF)

set(JEWEL_DESIGN_TARGET "" CACHE STRING "CMake target providing the custom design pack")

string(TOLOWER "${JEWEL_DESIGN}" _jewel_design_name)
if(_jewel_design_name STREQUAL "fd2")
    set(_jewel_design_name "fluent2")
endif()

if(NOT _jewel_design_name MATCHES "^(everyday|md3|fluent2|custom)$")
    message(FATAL_ERROR
        "JEWEL_DESIGN='${JEWEL_DESIGN}' is invalid; expected everyday, md3, fluent2, fd2 or custom.")
endif()

if(_jewel_design_name STREQUAL "custom" AND NOT JEWEL_DESIGN_TARGET)
    message(FATAL_ERROR "JEWEL_DESIGN=custom requires JEWEL_DESIGN_TARGET to name the pack target.")
endif()

set(JEWEL_DESIGN_RESOLVED "${_jewel_design_name}")
