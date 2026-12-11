# Third-party licenses
| Library | License | Used for |
|---|---|---|
| AndroidX GameActivity (games-activity) | Apache-2.0 | Android entry point, native app glue |
| AndroidX AppCompat | Apache-2.0 | Theme base |
| Vulkan Memory Allocator (VMA), 3.5.0 | MIT | Vulkan GPU allocation and sub-allocation; fetched by CMake from GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator |
| Khronos Vulkan Headers (NDK / host SDK) | Apache-2.0 OR MIT | Vulkan 1.1 declarations; supplied by the Android NDK and host Vulkan development package |
| Khronos Vulkan Validation Layers, vulkan-sdk-1.4.363.1 (Android) | Apache-2.0 | Khronos debug validation library bundled only in the debug APK; host CI uses the distribution package |
| glslang / SPIRV-Tools / shaderc (build tools) | BSD-3-Clause / Apache-2.0 | GLSL to Vulkan 1.1 SPIR-V compilation and validation on GitHub Actions; tool executables are not shipped in the APK |
| glslang 14.3.0 (runtime static library) | BSD-3-Clause and permissive notices in upstream LICENSE.txt | Async GLSL 450 to Vulkan 1.1 SPIR-V compilation, C API; shaderc and SPIRV-Tools are not runtime dependencies |
| SPIRV-Cross vulkan-sdk-1.4.304.1 (runtime static library and build tool) | Apache-2.0 OR MIT (Apache-2.0 selected) | SPIR-V reflection and ES 3.2 generation via C API |

Runtime compiler sources are fetched from pinned release tags by
`Engine/Source/Runtime/ShaderRuntime/CMakeLists.txt`. Their complete upstream
`LICENSE.txt` / `LICENSE` files are fetched before Gradle by Android CI into
`assets/licenses/glslang.txt` and `assets/licenses/SPIRV-Cross.txt` for both APKs.
glslang's notice includes its embedded SPIR-V header and other permissive notices.

VMA copyright (c) 2017-2026 Advanced Micro Devices, Inc. Its complete MIT notice is
in [VMA license](Docs/Licenses/VMA.txt). CI fetches the complete pinned
[validation license and bundled notices](https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/vulkan-sdk-1.4.363.1/LICENSE.txt)
and [header licenses](https://github.com/KhronosGroup/Vulkan-Headers/tree/vulkan-sdk-1.4.363.0/LICENSES).
The debug APK includes these notices under `assets/licenses/`; the release APK
includes VMA and the header licenses. The procedural cube, checkerboard and bitmap
diagnostic glyphs are original engine content, generated without external assets.
