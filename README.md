# LSG ENGINE

LSG ENGINE is a touch-first, landscape Android game engine and editor. Its goal is an Unreal-style workflow at a deliberately smaller scope, using only LSG-owned code, branding, and icons.

## Project status

Implementation is in progress step by step; LSG ENGINE is not a complete engine or editor. See [PROGRESS.md](PROGRESS.md) for the verified step history and honest status of each feature before relying on anything. Step 18 added a themed Dear ImGui/Vulkan UI shell window with a touch-scroll test list; editor panels, docking layout, scene rendering, gameplay, and Blueprint remain unimplemented.

## Target

- Android phones only; no tablet, desktop, or iOS targets
- Package: `com.lsg.engine`
- C++20 engine and Vulkan renderer; Kotlin is limited to the Android shell
- SPIR-V shaders and a custom LSG Blueprint VM for in-app scripting
- APKs are built by GitHub Actions, not on-device
- Primary test device: realme 11x 5G (Dimensity 6100+, Mali-G57, 6 GB RAM)
- Performance goal: 60 FPS and under 1.5 GB app memory, with Low/Medium/High scalability

## Planned work

See [ROADMAP.md](ROADMAP.md) for the ordered implementation plan and [UI_SPEC.md](UI_SPEC.md) for the editor experience. Work is delivered one feature branch and one step at a time. Do not treat planned or disabled features as implemented.

## Build

Host CMake compile/tests and the GitHub Actions-only Android debug APK process are documented in [BUILD.md](BUILD.md). Only workflows actually recorded in [PROGRESS.md](PROGRESS.md) have passed; device testing belongs to Phase H.

## Security and contributions

Read [CONTRIBUTING.md](CONTRIBUTING.md) and [SECURITY.md](SECURITY.md) before contributing. Never commit signing keys, credentials, or generated secrets.
