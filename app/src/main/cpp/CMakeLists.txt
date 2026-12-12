cmake_minimum_required(VERSION 3.22.1)
project(lsgengine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(game-activity REQUIRED CONFIG)
set(CMAKE_SHARED_LINKER_FLAGS
    "${CMAKE_SHARED_LINKER_FLAGS} -u Java_com_google_androidgamesdk_GameActivity_initializeNativeCode")

# Reuse the current Core target without enabling the host tests/benchmarks.
set(LSG_BUILD_TESTS OFF)
set(LSG_BUILD_BENCHMARKS OFF)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/Core"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGCore"
)
set_target_properties(LSGCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/Platform"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGPlatform"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Shaders"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGShaders"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/ShaderRuntime"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGShaderRuntime"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/RHI"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGRHI"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/RHIVulkan"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGRHIVulkan"
)

add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/RHIGLES"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGRHIGLES"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/Slate"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGSlate"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Runtime/GameUI"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGGameUI"
)
add_subdirectory(
    "${CMAKE_CURRENT_LIST_DIR}/../../../../Engine/Source/Editor/UIDesigner"
    "${CMAKE_CURRENT_BINARY_DIR}/LSGUIDesigner"
)
add_library(lsgengine SHARED main.cpp AndroidInput.cpp AndroidDeviceBridge.cpp
            AndroidStorage.cpp InputDebugOverlay.cpp NativeCrashHandler.cpp VulkanCubeRenderer.cpp SlateGalleryRenderer.cpp)
target_sources(lsgengine PRIVATE "$<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/DebugInputProbe.cpp>")
target_compile_definitions(lsgengine PRIVATE "$<$<CONFIG:Debug>:LSG_INPUT_DEVICE_TESTS>")
target_compile_options(lsgengine PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
target_link_libraries(lsgengine LSGUIDesigner LSGSlate LSGCore LSGPlatform LSGRHI LSGRHIVulkan LSGRHIGLES game-activity::game-activity_static EGL GLESv3 android log)
