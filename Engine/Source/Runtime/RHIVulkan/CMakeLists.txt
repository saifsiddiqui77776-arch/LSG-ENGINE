include(FetchContent)
if(POLICY CMP0169)
  cmake_policy(SET CMP0169 OLD)
endif()
FetchContent_Declare(
  vma
  URL https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/archive/refs/tags/v3.5.0.zip
)
FetchContent_GetProperties(vma)
if(NOT vma_POPULATED)
  FetchContent_Populate(vma)
endif()

add_library(LSGRHIVulkan STATIC
  Private/VulkanLoader.cpp
  Private/VulkanMemory.cpp
  Private/VulkanResources.cpp
  Private/VulkanCommandList.cpp
  Private/VulkanSwapchain.cpp
  Private/VulkanDevice.cpp
)
target_include_directories(LSGRHIVulkan PUBLIC Public)
target_include_directories(LSGRHIVulkan SYSTEM PRIVATE "${vma_SOURCE_DIR}/include")
target_compile_definitions(LSGRHIVulkan PRIVATE VK_NO_PROTOTYPES=1)
target_compile_features(LSGRHIVulkan PUBLIC cxx_std_20)
target_compile_options(LSGRHIVulkan PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
set_source_files_properties(Private/VulkanMemory.cpp PROPERTIES
  COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-unused-variable;-Wno-missing-field-initializers")
target_link_libraries(LSGRHIVulkan PUBLIC LSGCore LSGRHI PRIVATE ${CMAKE_DL_LIBS})
if(ANDROID)
  target_link_libraries(LSGRHIVulkan PRIVATE android)
elseif(UNIX)
  # Host WSI exercises the same swapchain/recovery code on Lavapipe + Xvfb.
  target_compile_definitions(LSGRHIVulkan PUBLIC LSG_VULKAN_XCB=1)
endif()
set_target_properties(LSGRHIVulkan PROPERTIES POSITION_INDEPENDENT_CODE ON)
