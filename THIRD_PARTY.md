# Third-Party Software

The Step 3 build structure pins Gradle, Android Gradle Plugin, Kotlin Gradle Plugin, Android SDK/NDK, and CMake toolchain versions. Gradle wrapper scripts/JAR are build tooling, not runtime libraries. No engine/runtime third-party libraries have been added. Step 10 optionally uses a host-provided GLSL compiler (`glslangValidator` or `glslc`) for build-time SPIR-V; it is not downloaded or bundled by this repository.

## Policy

- Only permissively licensed dependencies are allowed unless the owner explicitly approves otherwise.
- Pin exact versions/commits before use; do not track floating versions.
- Record name, version, license, upstream URL, purpose, modifications, and notice/attribution obligations before merging the dependency.
- Keep license notices with distributed binaries where required.
- Candidate libraries named in the roadmap (such as Dear ImGui, ufbx, Jolt Physics, miniaudio, Oboe, or Recast/Detour) are not approved or included merely by appearing here; verify current license terms and compatibility when evaluating them.
- Do not copy proprietary engine code, assets, icons, or logos.

## Inventory

Dear ImGui is integrated as an optional, pinned source dependency for the Step 18 UI framework. Its sources are fetched only when `LSG_ENABLE_IMGUI=ON` (the Android Gradle build sets ON; host default remains OFF). Android builds compile the upstream `imgui_impl_android.cpp` and `imgui_impl_vulkan.cpp` backends unmodified; host builds compile only the core/docking sources.

| Name | Version | License | Upstream | Purpose | Notes |
| --- | --- | --- | --- | --- | --- |
| Gradle Wrapper | 8.11.1 | Apache-2.0 | https://github.com/gradle/gradle/tree/v8.11.1/gradle/wrapper | Reproducibly download/run Gradle | Wrapper JAR SHA-256 recorded in `gradle/wrapper/gradle-wrapper.jar.sha256`; wrapper distribution is checksum-verified. |
| Gradle | 8.9 | Apache-2.0 | https://gradle.org/releases/ | Android build system | Pinned in `gradle/wrapper/gradle-wrapper.properties`. |
| Android Gradle Plugin | 8.7.3 | Apache-2.0 | https://developer.android.com/build/releases/gradle-plugin | Android packaging/build integration | Pinned in root build script and version catalog. |
| Kotlin Gradle Plugin | 2.0.21 | Apache-2.0 | https://kotlinlang.org/docs/gradle.html | Compile the thin Kotlin Android shell | Pinned in root build script and version catalog. |
| Android SDK Platform | API 35 | Android SDK License | https://developer.android.com/studio/releases/platforms | Compile/target API | CI must accept Android SDK licenses; SDK tools are not redistributed by this repository. |
| Android NDK | 27.2.12479018 | Android SDK License | https://developer.android.com/ndk/downloads | C++20 Android cross-compilation | Pinned in app Gradle configuration. |
| CMake | 3.31.6 | BSD-3-Clause | https://cmake.org/licensing/ | Configure native Android modules | Pinned in app Gradle configuration. |
| Dear ImGui | v1.91.9b-docking (`4806a1924ff6181180bf5e4b8b79ab4394118875`) | MIT | https://github.com/ocornut/imgui | Optional editor UI framework source plus Android/Vulkan backends | FetchContent only with `LSG_ENABLE_IMGUI=ON`; unmodified upstream sources. Android links platform/vulkan backends; host tests link core only. Preserve upstream MIT license. |
