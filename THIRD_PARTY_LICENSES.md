# Third-party licenses
| Library | License | Used for |
|---|---|---|
| AndroidX GameActivity (games-activity) | Apache-2.0 | Android entry point, native app glue |
| AndroidX AppCompat | Apache-2.0 | Theme base |
| Vulkan Memory Allocator (VMA), 3.5.0 | MIT | Vulkan GPU allocation and sub-allocation; fetched by CMake from GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator |
| Khronos Vulkan Headers (NDK / host SDK) | Apache-2.0 OR MIT | Vulkan 1.1 declarations; supplied by the Android NDK and host Vulkan development package |
| Khronos Vulkan Validation Layers, vulkan-sdk-1.4.363.1 (Android) | Apache-2.0 | Khronos debug validation library bundled only in the debug APK; host CI uses the distribution package |
| glslang / SPIRV-Tools / shaderc (build tools) | BSD-3-Clause / Apache-2.0 | GLSL to Vulkan 1.1 SPIR-V compilation and validation on GitHub Actions; tool executables are not shipped in the APK |
| glslang 14.3.0 (runtime static library) | BSD-3-Clause, BSD-2-Clause, MIT, Apache-2.0 and included permissive notices | Async GLSL 450 to Vulkan 1.1 SPIR-V compilation, C API; shaderc and SPIRV-Tools are not runtime dependencies |
| SPIRV-Cross vulkan-sdk-1.4.304.1 (runtime static library and build tool) | Apache-2.0 OR MIT (Apache-2.0 selected) | SPIR-V reflection and ES 3.2 generation via C API |

Runtime compiler sources are fetched from pinned release tags by
`Engine/Source/Runtime/ShaderRuntime/CMakeLists.txt`. Their complete upstream
`LICENSE.txt` / `LICENSE` files are fetched before Gradle by Android CI into
`assets/licenses/glslang.txt` and `assets/licenses/SPIRV-Cross.txt` for both APKs.
glslang's notice includes its embedded SPIR-V header and other notices. Its full
repository license bundle also reproduces GPL for ancillary development scripts;
those scripts are not run, linked or shipped. The runtime parser, preprocessor,
SPIR-V generator and C API use permissive terms. The C API's separate Viktor
Latypov BSD-2-Clause notice is retained in `Docs/Licenses/GlslangCInterface.txt`
and bundled as `assets/licenses/GlslangCInterface.txt`.

VMA copyright (c) 2017-2026 Advanced Micro Devices, Inc. Its complete MIT notice is
in [VMA license](Docs/Licenses/VMA.txt). CI fetches the complete pinned
[validation license and bundled notices](https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/vulkan-sdk-1.4.363.1/LICENSE.txt)
and [header licenses](https://github.com/KhronosGroup/Vulkan-Headers/tree/vulkan-sdk-1.4.363.0/LICENSES).
The debug APK includes these notices under `assets/licenses/`; the release APK
includes VMA and the header licenses. The procedural cube, checkerboard and bitmap
diagnostic glyphs are original engine content, generated without external assets.
# Phase 9 text and style dependencies

- FreeType 2.13.3 (`534ad3456055ee1f65ecde3bcf22a656a31514d1`): FreeType License (FTL), selected instead of its alternative GPL license. Statically linked; upstream FTL.TXT and copyright notices bundled in APK assets.
- HarfBuzz 10.2.0 (`818890f8f6c364ed111689a40ad510c415e559a1`): MIT-style license, statically linked; upstream COPYING bundled.
- SheenBidi 3.1.0 (`ad1e91b4fc0f70480bd817931c05699837b1b7fb`): Apache-2.0, statically linked; upstream LICENSE and NOTICE bundled.
- nlohmann/json 3.11.3: MIT, header-only theme parser; upstream LICENSE.MIT bundled.
- Inter, Noto Sans SC, Noto Sans Arabic and Noto Sans Devanagari: SIL Open Font License 1.1. Unmodified font binaries and each upstream OFL notice are fetched from Google Fonts revision `97b86ff6f36da243cc5de16185f9e82eebec2970`. CI bundles notices and records SHA-256 in `Fonts/Manifest.json`.
- Slate icon vectors are original LSG work; no third-party editor icon assets are used.
