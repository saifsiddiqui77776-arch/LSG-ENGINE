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

function(lsg_compile_shader SOURCE_FILE STAGE OUT_SPV)
  if(LSG_GLSLC)
    add_custom_command(
      OUTPUT "${OUT_SPV}"
      COMMAND "${LSG_GLSLC}" --target-env=vulkan1.1 "-fshader-stage=${STAGE}" "${SOURCE_FILE}" -o "${OUT_SPV}"
      DEPENDS "${SOURCE_FILE}"
      COMMENT "Compiling shader ${STAGE} -> SPIR-V (${OUT_SPV})"
      VERBATIM
    )
  else()
    add_custom_command(
      OUTPUT "${OUT_SPV}"
      COMMAND "${LSG_GLSLANG}" -V --target-env vulkan1.1 -S "${STAGE}" "${SOURCE_FILE}" -o "${OUT_SPV}"
      DEPENDS "${SOURCE_FILE}"
      COMMENT "Compiling shader ${STAGE} -> SPIR-V (${OUT_SPV})"
      VERBATIM
    )
  endif()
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

add_custom_target(LSGCompiledShaders DEPENDS "${LSG_SHADER_HEADER}")
add_library(LSGShaders INTERFACE)
add_dependencies(LSGShaders LSGCompiledShaders)
target_include_directories(LSGShaders INTERFACE "${LSG_SHADER_HEADER_DIR}")
