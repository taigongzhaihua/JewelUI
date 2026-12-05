include_guard(GLOBAL)

# 用 SDK 自带的 DXC 在构建期把 HLSL 编译为 SPIR-V。DXC 只用于构建：
# 运行期动态解析 `vulkan-1.dll`，不需要 SDK。

find_program(JEWEL_DXC
    NAMES dxc
    HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
    DOC "DXC compiler used to build the HLSL shaders into SPIR-V")
mark_as_advanced(JEWEL_DXC)

set(JEWEL_SHADER_TARGET_ENV "vulkan1.2" CACHE STRING
    "SPIR-V target environment for dxc (-fspv-target-env)")

set(JEWEL_SHADER_SOURCE_DIR "${PROJECT_SOURCE_DIR}/shaders")

# jewel_compile_shader(<out_var>
#     SOURCE <file.hlsl> ENTRY <entryPoint> STAGE <vs|ps|cs>
#     SYMBOL <identifier> OUTPUT_DIR <dir>)
#
# 把一个入口编译为 SPIR-V，并生成内嵌字节的 C++ 源文件，符号
# `<SYMBOL>`/`<SYMBOL>Size` 位于 `jewel::render::vulkan`。生成的源文件
# 追加到调用方作用域内的 `<out_var>`。
function(jewel_compile_shader out_var)
    cmake_parse_arguments(SHADER "" "SOURCE;ENTRY;STAGE;SYMBOL;OUTPUT_DIR" "" ${ARGN})
    foreach(required SOURCE ENTRY STAGE SYMBOL OUTPUT_DIR)
        if(NOT SHADER_${required})
            message(FATAL_ERROR "jewel_compile_shader: missing ${required}")
        endif()
    endforeach()

    set(profile "${SHADER_STAGE}_6_0")
    set(spirv "${SHADER_OUTPUT_DIR}/${SHADER_SYMBOL}.spv")
    set(embedded "${SHADER_OUTPUT_DIR}/${SHADER_SYMBOL}.cpp")

    add_custom_command(
        OUTPUT "${spirv}"
        COMMAND "${JEWEL_DXC}" -spirv -T ${profile} -E ${SHADER_ENTRY}
                -fspv-target-env=${JEWEL_SHADER_TARGET_ENV} -O3
                "${SHADER_SOURCE}" -Fo "${spirv}"
        DEPENDS "${SHADER_SOURCE}" "${JEWEL_DXC}"
        COMMENT "Compiling ${SHADER_ENTRY} (${profile}) to SPIR-V"
        VERBATIM)

    add_custom_command(
        OUTPUT "${embedded}"
        COMMAND "${CMAKE_COMMAND}"
                "-DBINARY=${spirv}"
                "-DOUTPUT=${embedded}"
                "-DSYMBOL=${SHADER_SYMBOL}"
                "-DNAMESPACE=jewel::render::vulkan"
                -P "${PROJECT_SOURCE_DIR}/cmake/EmbedBinary.cmake"
        DEPENDS "${spirv}" "${PROJECT_SOURCE_DIR}/cmake/EmbedBinary.cmake"
        COMMENT "Embedding ${SHADER_SYMBOL} SPIR-V"
        VERBATIM)

    set(${out_var} ${${out_var}} "${embedded}" PARENT_SCOPE)
endfunction()

# jewel_add_render_shaders(<target> <output_dir>)
#
# 构建 Vulkan 后端使用的着色器库，并把生成的源文件加入 `<target>`。
function(jewel_add_render_shaders target output_dir)
    if(NOT JEWEL_DXC)
        message(FATAL_ERROR
            "DXC was not found. Install the Vulkan SDK (or set VULKAN_SDK) and re-configure; "
            "shaders are compiled to SPIR-V at build time.")
    endif()

    file(MAKE_DIRECTORY "${output_dir}")

    set(generated "")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/clear.hlsl" ENTRY ClearVS STAGE vs
        SYMBOL ClearVS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/clear.hlsl" ENTRY ClearPS STAGE ps
        SYMBOL ClearPS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/ui.hlsl" ENTRY VSMain STAGE vs
        SYMBOL UiVS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/ui.hlsl" ENTRY PSMain STAGE ps
        SYMBOL UiPS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/text.hlsl" ENTRY VSMain STAGE vs
        SYMBOL TextVS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/text.hlsl" ENTRY PSMain STAGE ps
        SYMBOL TextPS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/effects.hlsl" ENTRY VSMain STAGE vs
        SYMBOL EffectsVS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/effects.hlsl" ENTRY PSCompose STAGE ps
        SYMBOL EffectsComposePS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/effects.hlsl" ENTRY PSComposePremultiplied STAGE ps
        SYMBOL EffectsComposePremultipliedPS OUTPUT_DIR "${output_dir}")
    jewel_compile_shader(generated
        SOURCE "${JEWEL_SHADER_SOURCE_DIR}/effects.hlsl" ENTRY PSBlur STAGE ps
        SYMBOL EffectsBlurPS OUTPUT_DIR "${output_dir}")

    target_sources(${target} PRIVATE ${generated})
endfunction()
