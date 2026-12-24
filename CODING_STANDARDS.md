# Coding Standards

These standards apply as implementation begins. Prefer existing repository conventions once code exists; do not rewrite code merely to impose a style.

## General
- Keep changes scoped to the active roadmap step. Preserve working code and user changes.
- Use clear names, small cohesive functions, explicit ownership/lifetimes, and useful error handling.
- Do not leave user-facing unfinished functionality appearing active. Disable it and document it.
- Avoid speculative frameworks and undocumented dependencies.

## Languages and platform
- Engine, runtime, renderer, and editor-native code: C++20 and Android NDK.
- Android shell only: Kotlin. Gameplay scripting in-app uses LSG Blueprint, not embedded C++ compilation.
- Renderer APIs target Vulkan; shaders use the project's SPIR-V pipeline.
- Target Android phones in landscape; do not add desktop, tablet, or iOS behavior unless the owner changes scope.

## Safety and performance
- Validate external and serialized data; use bounded allocations and handle allocation/device failures.
- Avoid blocking work on the UI/render thread. Document thread ownership and synchronization.
- Respect the 60 FPS and <1.5 GB memory goals; consider GPU bandwidth, thermal throttling, and dynamic resolution.
- Keep secrets and signing material out of source control and logs.

## Dependencies and verification
- Use permissively licensed dependencies only, with pinned versions and entries in `THIRD_PARTY.md`.
- Add or update tests for behavior where feasible. Run only checks that exist and report exact outcomes.
- Treat compiler warnings and static-analysis findings seriously; do not claim unrun checks passed.
