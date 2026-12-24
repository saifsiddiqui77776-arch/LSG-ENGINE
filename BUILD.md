# Build and CI

## Current state

No Gradle, CMake, NDK project, or GitHub Actions workflow exists yet. There is currently no build command or APK artifact. Build steps must be filled in and verified as roadmap Steps 3 and 4 are implemented.

## Required direction

- Use Gradle for the Android shell and CMake/Android NDK for native modules.
- Pin toolchain and dependency versions.
- Build APKs only in GitHub Actions; do not build the APK on the phone.
- CI should compile the Android APK and run available host tests, with caching where safe.
- Signing must use the existing protected GitHub secrets/keystore when established. Never commit a keystore, passwords, or signing files. Do not replace signing identity without owner approval.
- Gameplay C++ modules are built in GitHub Actions.

## Future local checks

After Step 3 defines the project, document exact commands here for configuration, host tests, formatting/static checks, and CI-equivalent compilation. Until then, do not invent commands or claim a successful build.
