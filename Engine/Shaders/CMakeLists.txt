find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(LSG_GLSLC "")
set(LSG_GLSLANG "")

# Check Android NDK shader-tools first when cross-compiling for Android.
set(_LSG_NDK_CANDIDATES "")
if(DEFINED ANDROID_NDK)
  list(APPEND _LSG_NDK_CANDIDATES "${ANDROID_NDK}")
endif()
if(DEFINED CMAKE_ANDROID_NDK)
  list(APPEND _LSG_NDK_CANDIDATES "${CMAKE_ANDROID_NDK}")
endif()
if(DEFINED ENV{ANDROID_NDK_HOME})
  list(APPEND _LSG_NDK_CANDIDATES "$ENV{ANDROID_NDK_HOME}")
endif()

foreach(_NDK_DIR IN LISTS _LSG_NDK_CANDIDATES)
  file(GLOB _NDK_GLSLC "${_NDK_DIR}/shader-tools/*/glslc" "${_NDK_DIR}/shader-tools/*/glslc.exe")
  if(_NDK_GLSLC)
    list(GET _NDK_GLSLC 0 LSG_GLSLC)
    break()
  endif()
  file(GLOB _NDK_GLSLANG "${_NDK_DIR}/shader-tools/*/glslangValidator" "${_NDK_DIR}/shader-tools/*/glslangValidator.exe")
  if(_NDK_GLSLANG)
    list(GET _NDK_GLSLANG 0 LSG_GLSLANG)
    break()
  endif()
endforeach()

if(NOT LSG_GLSLC)
  find_program(LSG_GLSLC NAMES glslc)
endif()
if(NOT LSG_GLSLANG)
  find_program(LSG_GLSLANG NAMES glslangValidator)
endif()

if(NOT LSG_GLSLC AND NOT LSG_GLSLANG)
  message(FATAL_ERROR "Phase 6 requires glslc (Android NDK shader-tools) or glslangValidator to compile GLSL to SPIR-V at build time.")
endif()

set(LSG_SHADER_SPV_DIR "${CMAKE_CURRENT_BINARY_DIR}/spv")
set(LSG_SHADER_HEADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/Generated")
set(LSG_SHADER_HEADER "${LSG_SHADER_HEADER_DIR}/LitCubeShadersSpirv.h")
file(MAKE_DIRECTORY "${LSG_SHADER_SPV_DIR}" "${LSG_SHADER_HEADER_DIR}")

find_program(LSG_SPIRV_CROSS NAMES spirv-cross REQUIRED)
set(LSG_SHADER_COMPILER "${LSG_GLSLANG}")
if(LSG_GLSLC)
  set(LSG_SHADER_COMPILER "${LSG_GLSLC}")
endif()
set(LSG_SHADER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/../Source/Programs/ShaderCompiler/CompileShader.py")
# Include edits and newly added include files must invalidate generated shaders.
file(GLOB_RECURSE LSG_SHADER_INCLUDES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.glsl")

function(lsg_compile_shader SOURCE_FILE STAGE OUT_SPV)
  add_custom_command(
    OUTPUT "${OUT_SPV}" "${OUT_SPV}.gles" "${OUT_SPV}.json"
    BYPRODUCTS "${OUT_SPV}.glsl"
    COMMAND "${Python3_EXECUTABLE}" "${LSG_SHADER_SCRIPT}"
            --source "${SOURCE_FILE}" --root "${CMAKE_CURRENT_SOURCE_DIR}"
            --stage "${STAGE}" --compiler "${LSG_SHADER_COMPILER}"
            --cross "${LSG_SPIRV_CROSS}" --out "${OUT_SPV}" ${ARGN}
    DEPENDS "${SOURCE_FILE}" "${LSG_SHADER_SCRIPT}" ${LSG_SHADER_INCLUDES}
    COMMENT "Compiling ${STAGE} -> SPIR-V, GLSL ES 3.2 and reflection"
    VERBATIM
  )
endfunction()

set(_LIT_CUBE_VERT_SPV "${LSG_SHADER_SPV_DIR}/LitCube.vert.spv")
set(_LIT_CUBE_FRAG_SPV "${LSG_SHADER_SPV_DIR}/LitCube.frag.spv")

lsg_compile_shader("${CMAKE_CURRENT_SOURCE_DIR}/LitCube.vert" vert "${_LIT_CUBE_VERT_SPV}")
lsg_compile_shader("${CMAKE_CURRENT_SOURCE_DIR}/LitCube.frag" frag "${_LIT_CUBE_FRAG_SPV}")

set(_EMBED_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/../Source/Programs/ShaderCompiler/EmbedSpirv.py")
add_custom_command(
  OUTPUT "${LSG_SHADER_HEADER}"
  COMMAND "${Python3_EXECUTABLE}" "${_EMBED_SCRIPT}"
          --out "${LSG_SHADER_HEADER}"
          "kLitCubeVertSpirv=${_LIT_CUBE_VERT_SPV}"
          "kLitCubeFragSpirv=${_LIT_CUBE_FRAG_SPV}"
  DEPENDS "${_LIT_CUBE_VERT_SPV}" "${_LIT_CUBE_FRAG_SPV}" "${_EMBED_SCRIPT}"
  COMMENT "Generating ${LSG_SHADER_HEADER}"
  VERBATIM
)

set(LSG_GLES_HEADER "${LSG_SHADER_HEADER_DIR}/LitCubeShadersGles.h")
set(_EMBED_GLES_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/../Source/Programs/ShaderCompiler/EmbedGles.py")
add_custom_command(
  OUTPUT "${LSG_GLES_HEADER}"
  COMMAND "${Python3_EXECUTABLE}" "${_EMBED_GLES_SCRIPT}" --out "${LSG_GLES_HEADER}"
          "kLitCubeVertGles=${_LIT_CUBE_VERT_SPV}"
          "kLitCubeFragGles=${_LIT_CUBE_FRAG_SPV}"
  DEPENDS "${_LIT_CUBE_VERT_SPV}.gles" "${_LIT_CUBE_VERT_SPV}.json"
          "${_LIT_CUBE_FRAG_SPV}.gles" "${_LIT_CUBE_FRAG_SPV}.json" "${_EMBED_GLES_SCRIPT}"
  VERBATIM
)
set(LSG_SOURCE_HEADER "${LSG_SHADER_HEADER_DIR}/LitCubeShaderSources.h")
set(_EMBED_SOURCE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/../Source/Programs/ShaderCompiler/EmbedSource.py")
add_custom_command(OUTPUT "${LSG_SOURCE_HEADER}"
  COMMAND "${Python3_EXECUTABLE}" "${_EMBED_SOURCE_SCRIPT}" "${LSG_SOURCE_HEADER}"
          "kLitCubeVertexSource=${_LIT_CUBE_VERT_SPV}.glsl"
          "kLitCubeFragmentSource=${_LIT_CUBE_FRAG_SPV}.glsl"
  DEPENDS "${_LIT_CUBE_VERT_SPV}" "${_LIT_CUBE_FRAG_SPV}" "${_EMBED_SOURCE_SCRIPT}"
  VERBATIM)
set(_GLOBAL_SOURCE_ARGS "")
set(_GLOBAL_SPV "")
foreach(_SPEC "Fullscreen.vert|vert|kFullscreenVertexSource" "Fullscreen.frag|frag|kFullscreenFragmentSource"
              "UI.vert|vert|kUIVertexSource" "UI.frag|frag|kUIFragmentSource" "Post.frag|frag|kPostFragmentSource")
  string(REPLACE "|" ";" _PARTS "${_SPEC}")
  list(GET _PARTS 0 _FILE)
  list(GET _PARTS 1 _STAGE)
  list(GET _PARTS 2 _NAME)
  set(_SPV "${LSG_SHADER_SPV_DIR}/${_FILE}.spv")
  lsg_compile_shader("${CMAKE_CURRENT_SOURCE_DIR}/${_FILE}" "${_STAGE}" "${_SPV}")
  list(APPEND _GLOBAL_SPV "${_SPV}")
  list(APPEND _GLOBAL_SOURCE_ARGS "${_NAME}=${_SPV}.glsl")
endforeach()
set(LSG_GLOBAL_HEADER "${LSG_SHADER_HEADER_DIR}/GlobalShaderSources.h")
add_custom_command(OUTPUT "${LSG_GLOBAL_HEADER}"
  COMMAND "${Python3_EXECUTABLE}" "${_EMBED_SOURCE_SCRIPT}" "${LSG_GLOBAL_HEADER}" ${_GLOBAL_SOURCE_ARGS}
  DEPENDS ${_GLOBAL_SPV} "${_EMBED_SOURCE_SCRIPT}" VERBATIM)
add_custom_target(LSGCompiledShaders DEPENDS "${LSG_SHADER_HEADER}" "${LSG_GLES_HEADER}" "${LSG_SOURCE_HEADER}" "${LSG_GLOBAL_HEADER}")
add_library(LSGShaders INTERFACE)
add_dependencies(LSGShaders LSGCompiledShaders)
target_include_directories(LSGShaders INTERFACE "${LSG_SHADER_HEADER_DIR}")
