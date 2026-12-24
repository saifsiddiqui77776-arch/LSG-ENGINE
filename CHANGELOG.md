# Changelog

Not yet released.

## Unreleased

- Step 6 (partial, not complete): added platform lifecycle/surface/pointer/key event types and a fixed-capacity thread-safe FIFO event queue, with host coverage for ordering, capacity, and overflow. Android callback wiring and lifecycle/surface/input/storage integration remain not implemented, so roadmap acceptance is not met. Local host CMake/CTest passed; GitHub Actions verification pending.
- Step 5: added core logging/assertions, a heap allocator adapter, bounded stack/common container aliases, basic vector/matrix math, and a bounded thread-safe job queue. Added host tests for core behavior; local CMake build and 1 CTest pass. Step 5 GitHub Actions run pending.
- Step 4: added GitHub Actions host CMake/CTest and Android debug APK artifact jobs, plus a host scaffold smoke test. Local host CMake build and 1 CTest passed; CI status pending actual workflow run. Signed release APK setup was not available and was not guessed or configured.
- Step 3: added pinned Gradle/Android/Kotlin/CMake/NDK project scaffolding, thin landscape Android shell, and CMake module targets for core, platform, renderer, runtime, and editor. Host CMake compile-check passed; no APK or GitHub Actions build is available yet. Engine/editor functionality remains not implemented.
- Step 2: added initial project documentation for the fresh-start LSG ENGINE repository, architecture, roadmap, UI, build, renderer, Blueprint, assets, testing, contribution, and security policies, and pushed `feature/step02-md-files` to GitHub (no build or CI workflow exists yet; planned for Steps 3–4).
- Step 1: completed read-only repository audit; confirmed the project starts fresh. No files changed in that step.
