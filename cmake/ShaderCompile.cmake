include_guard(GLOBAL)

# Offline HLSL -> SPIR-V compilation with the SDK's DXC. DXC is a build-time tool
# only: the runtime resolves vulkan-1.dll dynamically and never needs the SDK.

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
# Compiles one entry point to SPIR-V and generates a C++ source embedding the
# bytes as <SYMBOL>/<SYMBOL>Size inside jewel::render::vulkan. The generated
# source is appended to <out_var> in the caller's scope.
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
# Builds the shader library used by the Vulkan backend and adds the generated
# sources to <target>.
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

    target_sources(${target} PRIVATE ${generated})
endfunction()
