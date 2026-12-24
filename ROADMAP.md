# Roadmap

This is the fresh-start roadmap. No legacy 39-phase plan was present in the repository audit; this document maps the 64 ordered tasks from `MASTER_PROMPT.md` into the project's eight phases. A task is not complete until its stated acceptance condition is met and the step report records evidence.

## Phase A — Foundation
1. Repo audit (complete: repository was empty; see initial audit report).
2. Project documentation (this step).
3. Gradle/CMake/NDK structure and pinned versions.
4. GitHub Actions APK build, host tests, and caching.
5. Core library: logging, asserts, allocators, containers, math, jobs.
6. Platform layer: lifecycle, surface, input, storage.
7. Reflection and versioned serialization.
8. World framework: world, level, actor, component, ticking, game mode, controller, pawn.

## Phase B — Renderer
9. Vulkan RHI: swapchain, rotation, resources, pipeline cache.
10. Shader system: build-time SPIR-V and an on-device compiler for editor-authored shaders.
11. Render graph and clustered forward renderer.
12. Cameras, static meshes, instancing, frustum culling.
13. PBR materials, ASTC textures, IBL, sky.
14. Directional, point, spot, and sky lights.
15. Cascaded sun shadows and limited local shadows.
16. Toggleable post-processing: tonemap, exposure, bloom, AA, SSAO, fog.
17. LOD, occlusion culling, dynamic resolution, stats, and three scalability presets.

## Phase C — Editor core
18. UI framework/theme (keep an existing library; if none, Dear ImGui docking on Vulkan).
19. Docking layout, tabs, drawers, resizing, persistence; eight editor zones.
20. Menu bar and toolbars; incomplete items disabled.
21. Touch viewport navigation, joystick, view modes, show flags.
22. Selection and touch gizmos with snapping and multi-select.
23. Outliner tree, folders, rename, search, visibility, parenting.
24. Reflection-driven Details panel, multi-edit, reset.
25. Undo/redo transactions, copy/paste, duplicate, delete.
26. Content Browser and import: glTF, OBJ, FBX (ufbx), PNG, JPG, WAV, OGG.
27. Project browser, templates, save/load, autosave.
28. Output Log, console, project settings, editor preferences.

## Phase D — Gameplay systems
29. Rebindable input actions and mapping contexts.
30. Jolt physics: bodies, shapes, triggers, raycasts.
31. Character movement, jump, camera boom, first/third-person templates.
32. Play In Editor on a world copy, pause/step/stop/eject; stop restores level.
33. Place actors: shapes, lights, volumes, triggers, player start, camera.
34. 2D/3D audio and attenuation using miniaudio or Oboe.
35. HUD/widget designer and runtime display.
36. Timers, game instance, save game, level loading.

## Phase E — Blueprint
37. Shared graph editor: nodes, pins, wires, navigation, comments, search.
38. Blueprint assets: components, variables, functions, macros, events, persistence.
39. Graph-to-bytecode compiler and VM.
40. Node library: events, flow, math, actors, input, spawn, destroy, cast, timers.
41. Construction Script and Level Blueprint.
42. Debugger: breakpoints, flow, watches, compile errors.
43. C++ gameplay API and CI-built sample actor exposed to editor.

## Phase F — Content tools
44. Material Editor: graph-to-shader, preview, apply.
45. Material instances and live-editable parameters.
46. Modeling creation and vertex/edge/face/polygroup selection.
47. Modeling operations with Accept/Cancel.
48. Landscape create/sculpt and brush tools.
49. Landscape paint, layers, holes; saved colliding terrain.
50. Foliage painting, density, culling, wind.
51. Skeletal import, GPU skinning, clips.
52. Animation Blueprint state machine, blends, montages.
53. Particle editor and lite GPU particles.
54. Behavior Tree, Blackboard, Recast/Detour NavMesh, AI controller, sight.
55. Sequencer tracks, keyframes, camera cuts, playback.

## Phase G — Packaging
56. Project export and CI-built standalone game APK.
57. Starter content using original or CC0 assets with recorded licenses.

## Phase H — Testing and bug fixing
58. Static checks, warnings, clang-tidy, host tests.
59. On-device UI/panel/gesture testing.
60. Pending checks: IME Unicode, clipboard, multi-finger, lifecycle, rotation, INPUT/CUBE black screen, Vulkan validation.
61. Feature testing, one editor at a time, from step 21 onward.
62. Fix crashes, data loss, broken features, then UI; add regression tests where practical.
63. Profile memory, FPS, thermals, load time; report budget gaps.
64. Refresh docs/user guide/version, signed APK, tag and release only with owner permission.

## Completion policy

Work one step at a time on `feature/stepNN-name`, based on the preceding step branch until owner merge. Each step updates `PROGRESS.md` and `CHANGELOG.md`, runs the available compile/host-test checks, and requires green GitHub Actions. Never claim a step or feature done without evidence. Do not merge or push to `main` without explicit permission.
