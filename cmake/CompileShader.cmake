if(NOT DEFINED SHADER_COMPILER OR NOT DEFINED SHADER_SOURCE OR NOT DEFINED SHADER_OUTPUT)
    message(FATAL_ERROR "SHADER_COMPILER, SHADER_SOURCE, and SHADER_OUTPUT are required")
endif()

if(SHADER_COMPILER_KIND STREQUAL "glslc")
    set(compile_command "${SHADER_COMPILER}" --target-env=vulkan1.0 -fshader-stage=${SHADER_STAGE} -o "${SHADER_OUTPUT}" "${SHADER_SOURCE}")
else()
    set(compile_command "${SHADER_COMPILER}" -V --target-env vulkan1.0 -S "${SHADER_STAGE}" -o "${SHADER_OUTPUT}" "${SHADER_SOURCE}")
endif()
execute_process(
    COMMAND ${compile_command}
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "SPIR-V compilation failed for ${SHADER_SOURCE}:\n${output}\n${error}")
endif()
