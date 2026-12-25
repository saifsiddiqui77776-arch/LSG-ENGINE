# Build and CI

## Current state

Step 3 added the Gradle/Android shell and CMake native module structure. Step 4 adds CI for a debug APK artifact and host C++ compile/tests. A signed release APK is blocked until the owner configures the existing signing setup as protected GitHub secrets; no secrets were found during this step. CI results are recorded only after the workflow actually runs.

## Step 3 structure and local compile-check

- Gradle wrapper 8.11.1 runs Gradle 8.9; Android Gradle Plugin 8.7.3 and Kotlin Gradle Plugin 2.0.21 are pinned.
- Android compile/target SDK: 35; min SDK: 26; NDK: 27.2.12479018; CMake: 3.31.6.
- Native CMake targets are `lsg_core`, `lsg_runtime`, and a host platform stub on host. Android cross-builds include `lsg_platform`, the JNI shared library `lsg_android`, `lsg_renderer`, `lsg_editor`, and (with `LSG_ENABLE_IMGUI=ON`) `lsg_imgui` with Dear ImGui's Android and Vulkan backends. The platform bridge delivers lifecycle/surface/input/storage/density callbacks; Step 18 runs a Vulkan/ImGui UI window shell while engine scene rendering remains unimplemented.
- From a host with CMake and Ninja: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`.
- The Android APK build is not verified until Step 4 CI runs. APKs must not be built on the phone.

## Step 4 CI workflow

`.github/workflows/android-ci.yml` runs the host CMake/CTest job and builds/uploads a debug APK. This is an unsigned development artifact; it is not a signed release and cannot establish update compatibility with any previous app. No signing identity or protected signing secrets were visible, so release signing is intentionally not guessed or configured. The host suite currently has a small scaffold smoke test; substantive engine tests arrive with their roadmap features.

## Required direction

- Use Gradle for the Android shell and CMake/Android NDK for native modules.
- Pin toolchain and dependency versions.
- Build APKs only in GitHub Actions; do not build the APK on the phone.
- CI should compile the Android APK and run available host tests, with caching where safe.
- Signing must use the existing protected GitHub secrets/keystore when established. Never commit a keystore, passwords, or signing files. Do not replace signing identity without owner approval.
- Gameplay C++ modules are built in GitHub Actions.

## Local host checks

On a host with CMake and Ninja:

```sh
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/host --parallel 2
ctest --test-dir build/host --output-on-failure
```

Add `-DLSG_ENABLE_IMGUI=ON` to compile-check the optional Dear ImGui core/theme path (CI enables it). Android enables it by default in `app/build.gradle.kts` to build the ImGui Android/Vulkan UI host.

APK builds remain GitHub Actions-only. Android APK CI results must be checked from the Actions run and must not be inferred from host checks.
