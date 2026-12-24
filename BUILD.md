# Build and CI

## Current state

Step 3 adds the Gradle/Android shell and CMake native module structure. Step 4 still needs to add and verify GitHub Actions. No APK has been built yet. The Step 3 host CMake compile-check succeeded (see below).

## Step 3 structure and local compile-check

- Gradle wrapper 8.11.1 runs Gradle 8.9; Android Gradle Plugin 8.7.3 and Kotlin Gradle Plugin 2.0.21 are pinned.
- Android compile/target SDK: 35; min SDK: 26; NDK: 27.2.12479018; CMake: 3.31.6.
- Native CMake targets are `lsg_core` and `lsg_runtime` on host, plus `lsg_platform`, `lsg_renderer`, and `lsg_editor` for Android. These are scaffolding only, not engine features.
- From a host with CMake and Ninja: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`.
- The Android APK build is not verified until Step 4 CI runs. APKs must not be built on the phone.

## Required direction

- Use Gradle for the Android shell and CMake/Android NDK for native modules.
- Pin toolchain and dependency versions.
- Build APKs only in GitHub Actions; do not build the APK on the phone.
- CI should compile the Android APK and run available host tests, with caching where safe.
- Signing must use the existing protected GitHub secrets/keystore when established. Never commit a keystore, passwords, or signing files. Do not replace signing identity without owner approval.
- Gameplay C++ modules are built in GitHub Actions.

## Future local checks

After Step 3 defines the project, document exact commands here for configuration, host tests, formatting/static checks, and CI-equivalent compilation. Until then, do not invent commands or claim a successful build.
