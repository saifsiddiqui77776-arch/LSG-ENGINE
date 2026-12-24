# Architecture

## Status

This is the intended architecture for a fresh project, not a description of code that already exists. The initial repository audit found no implementation. Details should be refined as each subsystem is built without prematurely inventing APIs.

## Layers

1. **Android shell (Kotlin):** application lifecycle, Android permissions and intents, surface/window integration, and thin platform glue. Keep engine and gameplay logic out of Kotlin.
2. **Platform layer (C++/NDK):** lifecycle and surface events, touch/mouse/keyboard input, safe-area and orientation information, and app-private file access.
3. **Core:** logging/assertions, memory and containers, math, jobs, reflection, serialization, and shared utilities.
4. **Runtime:** worlds, levels, actors, components, ticking, game mode, player controller, pawn, input, physics, audio, and gameplay services.
5. **Renderer:** Vulkan RHI, shader system, render graph, scene rendering, assets, and scalability controls.
6. **Editor:** touch-first shell and dockable/tabbed tools; editor state is distinct from saved game/project data.
7. **Blueprint:** graph assets compiled to project-owned bytecode and executed by the LSG VM; no embedded C++ compiler.

## Dependency direction

The Android shell adapts platform APIs to the native platform layer. Core has no dependency on editor UI. Runtime uses core and renderer-facing interfaces; renderer should not depend on editor widgets. Editor operates on runtime/editor models through explicit interfaces. Blueprint bytecode execution is owned by the runtime and graph authoring belongs to editor tools.

## Data and build boundaries

- Projects and assets use versioned, validated serialization with stable identifiers as those systems are implemented.
- C++ gameplay modules are built in CI. Never compile arbitrary gameplay C++ on-device.
- GitHub Actions is the only APK build path. Signing material remains in protected GitHub configuration and is never committed.
- Third-party code is pinned and recorded in `THIRD_PARTY.md` before use.

## Constraints

Design for Android phones, landscape, touch-first interaction, 60 FPS, and less than 1.5 GB app memory on the target phone. Vulkan device/driver limitations and thermal throttling must be handled explicitly. See `RENDERER.md`, `UI_SPEC.md`, and `BUILD.md`.
