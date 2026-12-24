# LSG ENGINE

LSG ENGINE is a touch-first, landscape Android game engine and editor. Its goal is an Unreal-style workflow at a deliberately smaller scope, using only LSG-owned code, branding, and icons.

## Project status

This repository is a fresh start. The repository audit found no existing implementation, so there are no verified build steps or runnable features yet. See [PROGRESS.md](PROGRESS.md) before relying on any feature.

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

Build instructions will be added after the Android/NDK project and CI workflow exist. For now, no build is available. See [BUILD.md](BUILD.md).

## Security and contributions

Read [CONTRIBUTING.md](CONTRIBUTING.md) and [SECURITY.md](SECURITY.md) before contributing. Never commit signing keys, credentials, or generated secrets.
