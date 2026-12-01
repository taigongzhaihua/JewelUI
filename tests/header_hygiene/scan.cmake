# Scans the public headers for forbidden patterns.
#
#   cmake -DJEWEL_INCLUDE_DIR=<dir> -DJEWEL_FORBIDDEN_FILE=<file> -P scan.cmake

if(NOT DEFINED JEWEL_INCLUDE_DIR OR NOT DEFINED JEWEL_FORBIDDEN_FILE)
    message(FATAL_ERROR "scan.cmake requires -DJEWEL_INCLUDE_DIR and -DJEWEL_FORBIDDEN_FILE.")
endif()

file(GLOB_RECURSE headers "${JEWEL_INCLUDE_DIR}/jewel/*.hpp")
list(LENGTH headers header_count)
if(header_count EQUAL 0)
    message(FATAL_ERROR "No public headers found under ${JEWEL_INCLUDE_DIR}/jewel.")
endif()

file(STRINGS "${JEWEL_FORBIDDEN_FILE}" raw_patterns ENCODING UTF-8)
set(patterns "")
foreach(pattern IN LISTS raw_patterns)
    string(STRIP "${pattern}" pattern)
    if(NOT pattern STREQUAL "" AND NOT pattern MATCHES "^#")
        list(APPEND patterns "${pattern}")
    endif()
endforeach()

set(violations "")
foreach(header IN LISTS headers)
    file(STRINGS "${header}" lines ENCODING UTF-8)
    set(line_number 0)
    foreach(line IN LISTS lines)
        math(EXPR line_number "${line_number} + 1")
        string(TOLOWER "${line}" lowered)
        foreach(pattern IN LISTS patterns)
            if(lowered MATCHES "${pattern}")
                file(RELATIVE_PATH relative "${JEWEL_INCLUDE_DIR}" "${header}")
                list(APPEND violations "${relative}:${line_number}: '${pattern}' -> ${line}")
            endif()
        endforeach()
    endforeach()
endforeach()

if(violations)
    string(REPLACE ";" "\n  " report "${violations}")
    message(FATAL_ERROR "Forbidden patterns found in public headers:\n  ${report}")
endif()

message(STATUS "public header scan passed (${header_count} headers)")
