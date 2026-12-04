add_subdirectory(header_hygiene)
add_subdirectory(unit)
add_subdirectory(perf)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME comment_style
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/check_comments.py" --all
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

# 硬编码样式扫描（S4.7）：控件里的颜色/字体/动效时长必须来自 token。
find_program(JEWEL_POWERSHELL NAMES pwsh powershell)
if(JEWEL_POWERSHELL)
    add_test(NAME hardcoded_style
        COMMAND "${JEWEL_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                -File "${PROJECT_SOURCE_DIR}/scripts/check_hardcoded_style.ps1"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

if(JEWEL_RENDERER STREQUAL "vulkan")
    add_subdirectory(golden)
endif()
