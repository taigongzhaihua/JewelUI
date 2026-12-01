include_guard(GLOBAL)

# The design language is a compile-time choice: exactly one pack is linked into
# a binary. Packs arrive with M3.5; until then the selection is validated and
# exported as JEWEL_DESIGN_NAME by JewelTargets.cmake.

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
