cmake_minimum_required(VERSION 3.31.6)
project(lsg_engine LANGUAGES CXX)

include(CTest)

find_program(LSG_GLSLANG_VALIDATOR NAMES glslangValidator)
find_program(LSG_GLSLC NAMES glslc)
set(LSG_SHADER_COMPILER "")
set(LSG_SHADER_COMPILER_KIND "")
if(LSG_GLSLANG_VALIDATOR)
    set(LSG_SHADER_COMPILER "${LSG_GLSLANG_VALIDATOR}")
    set(LSG_SHADER_COMPILER_KIND glslangValidator)
elseif(LSG_GLSLC)
    set(LSG_SHADER_COMPILER "${LSG_GLSLC}")
    set(LSG_SHADER_COMPILER_KIND glslc)
endif()
set(LSG_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
set(LSG_SHADER_BINARIES)
if(LSG_SHADER_COMPILER)
    foreach(shader IN ITEMS basic.vert basic.frag)
        if(shader MATCHES "\\.vert$")
            set(shader_stage vert)
        else()
            set(shader_stage frag)
        endif()
        set(shader_source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}")
        set(shader_output "${LSG_SHADER_OUTPUT_DIR}/${shader}.spv")
        add_custom_command(
            OUTPUT "${shader_output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${LSG_SHADER_OUTPUT_DIR}"
            COMMAND ${CMAKE_COMMAND}
                -DSHADER_COMPILER=${LSG_SHADER_COMPILER}
                -DSHADER_COMPILER_KIND=${LSG_SHADER_COMPILER_KIND}
                -DSHADER_SOURCE=${shader_source}
                -DSHADER_OUTPUT=${shader_output}
                -DSHADER_STAGE=${shader_stage}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompileShader.cmake"
            DEPENDS "${shader_source}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompileShader.cmake"
            VERBATIM
        )
        list(APPEND LSG_SHADER_BINARIES "${shader_output}")
    endforeach()
    add_custom_target(lsg_shaders ALL DEPENDS ${LSG_SHADER_BINARIES})
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(ANDROID)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

option(LSG_ENABLE_IMGUI "Build the Dear ImGui docking UI framework" OFF)
if(LSG_ENABLE_IMGUI)
    include(FetchContent)
    FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG 4806a1924ff6181180bf5e4b8b79ab4394118875
        GIT_SHALLOW FALSE
    )
    FetchContent_MakeAvailable(imgui)
    set(LSG_IMGUI_SOURCES
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
    )
    if(ANDROID)
        list(APPEND LSG_IMGUI_SOURCES
            ${imgui_SOURCE_DIR}/backends/imgui_impl_android.cpp
            ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
        )
    endif()
    add_library(lsg_imgui STATIC ${LSG_IMGUI_SOURCES})
    target_include_directories(lsg_imgui PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    target_compile_features(lsg_imgui PUBLIC cxx_std_20)
endif()

add_library(lsg_core STATIC
    engine/core/src/core.cpp
    engine/core/src/log.cpp
    engine/core/src/assert.cpp
    engine/core/src/jobs.cpp
    engine/core/src/serialization.cpp
)
target_include_directories(lsg_core PUBLIC engine/core/include)
target_compile_features(lsg_core PUBLIC cxx_std_20)

add_library(lsg_runtime STATIC
    engine/runtime/src/runtime.cpp
    engine/runtime/src/world.cpp
)
target_include_directories(lsg_runtime PUBLIC engine/runtime/include)
target_link_libraries(lsg_runtime PUBLIC lsg_core)
target_compile_features(lsg_runtime PUBLIC cxx_std_20)

if(ANDROID AND CMAKE_CROSSCOMPILING)
    add_library(lsg_platform STATIC
        engine/platform/src/platform_android.cpp
    )
    target_include_directories(lsg_platform PUBLIC engine/platform/include)
    target_link_libraries(lsg_platform PUBLIC lsg_core android log)
    set_target_properties(lsg_platform PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(lsg_core PUBLIC log)
    target_compile_definitions(lsg_core PRIVATE LSG_LOG_ANDROID=1)

    find_package(Vulkan REQUIRED)
    if(LSG_ENABLE_IMGUI)
        target_link_libraries(lsg_imgui PUBLIC Vulkan::Vulkan)
    endif()
    add_library(lsg_renderer STATIC
        engine/renderer/src/renderer.cpp
        engine/renderer/src/vulkan_rhi.cpp
        engine/renderer/src/shader.cpp
        engine/renderer/src/render_graph.cpp
        engine/renderer/src/frustum.cpp
        engine/renderer/src/camera.cpp
        engine/renderer/src/mesh.cpp
        engine/renderer/src/light.cpp
        engine/renderer/src/shadow.cpp
        engine/renderer/src/post_process.cpp
        engine/renderer/src/scalability.cpp
    )
    target_include_directories(lsg_renderer PUBLIC engine/renderer/include engine/core/include)
    target_link_libraries(lsg_renderer PUBLIC lsg_core Vulkan::Vulkan android)
    target_compile_definitions(lsg_renderer PRIVATE LSG_ANDROID_VULKAN=1)
    if(LSG_ENABLE_IMGUI)
        target_link_libraries(lsg_renderer PUBLIC lsg_imgui)
        target_compile_definitions(lsg_renderer PUBLIC LSG_HAS_IMGUI=1)
    endif()

    add_library(lsg_editor STATIC
        engine/editor/src/editor.cpp
        engine/editor/src/touch_input.cpp
        engine/editor/src/editor_app.cpp
    )
    target_include_directories(lsg_editor PUBLIC engine/editor/include)
    target_link_libraries(lsg_editor PUBLIC lsg_core lsg_runtime lsg_renderer lsg_platform)
    if(LSG_ENABLE_IMGUI)
        target_link_libraries(lsg_editor PUBLIC lsg_imgui)
        target_compile_definitions(lsg_editor PUBLIC LSG_HAS_IMGUI=1)
    endif()

    add_library(lsg_android SHARED
        engine/platform/src/platform_jni.cpp
    )
    target_include_directories(lsg_android PRIVATE engine/platform/include engine/editor/include)
    target_link_libraries(lsg_android PRIVATE lsg_editor lsg_platform lsg_renderer lsg_core lsg_runtime android log)
elseif(BUILD_TESTING)
    add_library(lsg_platform STATIC engine/platform/src/platform_host.cpp)
    target_include_directories(lsg_platform PUBLIC engine/platform/include)
    add_library(lsg_renderer STATIC
        engine/renderer/src/vulkan_rhi.cpp
        engine/renderer/src/shader.cpp
        engine/renderer/src/render_graph.cpp
        engine/renderer/src/frustum.cpp
        engine/renderer/src/camera.cpp
        engine/renderer/src/mesh.cpp
        engine/renderer/src/light.cpp
        engine/renderer/src/shadow.cpp
        engine/renderer/src/post_process.cpp
        engine/renderer/src/scalability.cpp
    )
    if(LSG_ENABLE_IMGUI)
        target_link_libraries(lsg_renderer PUBLIC lsg_imgui)
    endif()
    target_include_directories(lsg_renderer PUBLIC engine/renderer/include engine/core/include)
    target_compile_features(lsg_renderer PUBLIC cxx_std_20)
    add_library(lsg_editor STATIC
        engine/editor/src/editor.cpp
        engine/editor/src/touch_input.cpp
    )
    target_include_directories(lsg_editor PUBLIC engine/editor/include)
    target_link_libraries(lsg_editor PUBLIC lsg_renderer)
    target_compile_features(lsg_editor PUBLIC cxx_std_20)
    if(LSG_ENABLE_IMGUI)
        target_link_libraries(lsg_editor PUBLIC lsg_imgui)
        target_compile_definitions(lsg_editor PUBLIC LSG_HAS_IMGUI=1)
    endif()
    add_executable(lsg_core_tests tests/core_tests.cpp)
    target_link_libraries(lsg_core_tests PRIVATE lsg_core lsg_runtime lsg_platform lsg_renderer lsg_editor)
    add_test(NAME lsg_core_tests COMMAND lsg_core_tests)
endif()
