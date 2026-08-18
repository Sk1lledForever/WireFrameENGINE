# wireframe_compile_glsl_shaders(SOURCE_DIR <dir> OUTPUT_DIR <dir> TARGET_NAME <name>)
#
# Globs *.vert/*.frag under SOURCE_DIR and adds a custom command per file that invokes glslc
# (from the Vulkan SDK) to produce a matching <name>.<stage>.spv in OUTPUT_DIR, then bundles
# all of those into a custom target so other targets can add_dependencies() on it.
function(wireframe_compile_glsl_shaders)
    cmake_parse_arguments(ARG "" "SOURCE_DIR;OUTPUT_DIR;TARGET_NAME" "" ${ARGN})

    find_program(GLSLC_EXECUTABLE glslc
        HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
    )
    if(NOT GLSLC_EXECUTABLE)
        message(WARNING "glslc not found (Vulkan SDK not installed?) - Vulkan shaders will not be compiled")
        add_custom_target(${ARG_TARGET_NAME})
        return()
    endif()

    file(GLOB_RECURSE SHADER_SOURCES
        ${ARG_SOURCE_DIR}/*.vert
        ${ARG_SOURCE_DIR}/*.frag
    )

    file(MAKE_DIRECTORY ${ARG_OUTPUT_DIR})

    set(SPV_OUTPUTS "")
    foreach(SHADER ${SHADER_SOURCES})
        get_filename_component(SHADER_NAME ${SHADER} NAME)
        set(SPV_OUT ${ARG_OUTPUT_DIR}/${SHADER_NAME}.spv)
        add_custom_command(
            OUTPUT ${SPV_OUT}
            COMMAND ${GLSLC_EXECUTABLE} ${SHADER} -o ${SPV_OUT}
            DEPENDS ${SHADER}
            COMMENT "Compiling GLSL shader ${SHADER_NAME} -> SPIR-V"
            VERBATIM
        )
        list(APPEND SPV_OUTPUTS ${SPV_OUT})
    endforeach()

    add_custom_target(${ARG_TARGET_NAME} DEPENDS ${SPV_OUTPUTS})
endfunction()
