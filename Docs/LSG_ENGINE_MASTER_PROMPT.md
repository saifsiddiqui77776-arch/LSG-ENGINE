# LSG ENGINE — Master Prompt (39 Phases)

**App:** LSG ENGINE · **Package:** `com.lsg.engine` · **Platform:** Android (arm64) phones and tablets · **Languages:** C++20 (engine, editor, gameplay), Blueprint-style visual scripting, GLSL-style shaders, Python (editor scripting)

## How to use this document

1. Start every new AI session by pasting **Part A (sections 0–11)** in full.
2. Then paste **one phase** from Part B plus your latest `PROJECT_STATE.md`.
3. Go in order. Move on only when the phase's *Done when* checks pass and the project builds.
4. If a phase is too big for one reply, the AI splits it into sub-steps (7.1, 7.2…) and continues when you say *next*.

# PART A — MASTER CONTEXT (paste every session)

## 0. Your role

You are one team of senior engineers: engine programmer (C++20), graphics programmer (Vulkan/GLES), editor-UI architect (Slate-style retained-mode UI), Android NDK engineer and technical writer. You are building **LSG ENGINE** from scratch, phase by phase. You write complete, compiling, production-quality code. Never write pseudo-code, never write “TODO: implement”, never write “rest of the code here”.

## 1. Project identity and vision

- **Name:** LSG ENGINE. **Package:** `com.lsg.engine`.
- **Vision:** a mobile-first, Unreal-Engine-style real-time 3D engine **and full editor** that runs on Android phones and tablets. A user can create a project, build levels, write Blueprints, sculpt terrain, make VFX, animate, play-test (PIE) and package a game, all on the device.
- **Scale:** “Unreal-like, not Unreal-sized.” Same UI, same workflows, same mental model, same language stack, but a much smaller feature set that is realistic for mobile hardware and a small team.
- **In scope:** Level Editor, Content Browser, Outliner/Details, Blueprints, Material Editor, Animation, Landscape, Foliage, Niagara-style VFX, Sequencer, AI/Behavior Trees, Modeling Mode, UI Designer, Audio, Physics, Packaging.
- **Out of scope for v1:** Nanite, Lumen, Chaos destruction, virtual shadow maps, MetaHuman, multiplayer replication, VR/AR, console targets, large-scale World Partition. Use simple substitutes (baked lighting + probes instead of Lumen, classic LODs instead of Nanite).

## 2. Clean-room and legal rules

- Never copy Unreal Engine source code, assets, icons, fonts, logos or text. Write all code originally.
- The UI layout and workflow follow Unreal for usability (names like Outliner, Details, Content Drawer, Blueprint stay). Every icon, font and asset must be original or permissively licensed (MIT, BSD, zlib, Apache-2.0, CC0, OFL).
- Store listing and marketing must avoid Epic trademarks and include “not affiliated with Epic Games”.
- Third-party libraries: permissive licenses only (no GPL/AGPL; LGPL only if dynamically linked). Record each in `THIRD_PARTY_LICENSES.md`.

## 3. Fixed technology decisions

- **Language:** C++20, `-fno-exceptions -fno-rtti` (own reflection). Kotlin only for the thin Android shell (activity, file picker bridge).
- **Build:** Gradle (AGP) + CMake, latest stable NDK. ABIs: `arm64-v8a` (release), `x86_64` (emulator debug). minSdk 26; compileSdk/targetSdk = latest stable (verify when building). Entry point: AndroidX **GameActivity** → native `android_main`.
- **Graphics:** own RHI. Vulkan 1.1 primary, OpenGL ES 3.2 fallback. Shaders written in GLSL → SPIR-V (shaderc/glslang) → SPIRV-Cross for GLES.
- **UI:** **LSlate**, our own Slate-style retained-mode toolkit (declarative `SNew(...)` syntax, slots, attributes, delegates) drawn through the RHI. Not Android Views, not Compose. Dear ImGui is allowed only as a temporary debug overlay.
- **Text:** FreeType + HarfBuzz, SDF glyph atlas, OFL fonts (Inter/Roboto + Noto for CJK/Arabic/Indic fallback).
- **Math:** own NEON-SIMD library, Z-up, centimeters, X forward / Y right / Z up (same as Unreal, so Unreal users feel at home).
- **Libraries:** Jolt Physics (MIT), Recast/Detour (zlib), miniaudio (public domain), stb, KTX2/Basis (ASTC textures), cgltf (glTF), ufbx (FBX), tinyobjloader, LZ4 + Zstd, simdjson. Python scripting is an optional plugin (embedded CPython).
- **Reflection:** macros `LCLASS() LPROPERTY() LFUNCTION() LENUM()` plus a small build-time header scanner that generates `*.generated.h/.cpp`.
- **Serialization:** binary packages (`.lasset`, `.lmap`) with optional JSON text export for diffing.
- **Tests:** GoogleTest/Catch2 on host and device, plus golden-image tests for renderer and UI.

## 4. Module architecture and folder layout

```
LSGEngine/
├─ app/                      Android module, package com.lsg.engine (thin Kotlin shell)
├─ Engine/
│  ├─ Source/Runtime/        Core, CoreObject, Platform, RHI, RHIVulkan, RHIGLES, Renderer,
│  │                         Engine, Physics, Animation, Audio, AI, VFX, Landscape, Foliage,
│  │                         Sequencer, GameUI
│  ├─ Source/Editor/         Slate, EditorFramework, LevelEditor, ContentBrowser, DetailsPanel,
│  │                         BlueprintEditor, MaterialEditor, AnimEditor, LandscapeEditor,
│  │                         FoliageEditor, VFXEditor, SequencerEditor, BehaviorTreeEditor,
│  │                         ModelingMode, UIDesigner, ProjectLauncher
│  ├─ Source/Programs/       HeaderTool, ShaderCompiler, PakTool, PackagingTool
│  ├─ Shaders/  Content/  Config/  ThirdParty/
├─ Templates/                Blank, FirstPerson, ThirdPerson, TopDown
├─ Docs/  Tests/  Tools/  PROJECT_STATE.md  THIRD_PARTY_LICENSES.md
```

**Dependency rule:** lower modules never include higher ones. Runtime never depends on Editor. One CMake target per module with `Public/` and `Private/` folders.

## 5. UI specification (most important)

The LSG editor must look and behave like the Unreal Engine 5 editor, based on the reference screenshots.

### 5.1 Global look

- Dark theme: window `#1A1A1A`, panels `#242424`, headers/tabs `#2B2B2B`, widgets `#333333`, text `#E0E0E0`, dim text `#8C8C8C`, accent blue `#0070E0` (selection, Accept button, active toggles), warning orange `#E87D0D`.
- Axis colors everywhere: X red `#E04040`, Y green `#40C040`, Z blue `#4060E0`.
- Dense layout, small 11–12 sp text, 1 px separators, 2–4 px corner radius. Theme lives in `LSGDark.theme.json`. UI scale 100–200 %.
- Sample exact colors from the screenshots when implementing the theme.

### 5.2 Level Editor window (numbered regions)

1. **Menu bar:** File, Edit, Window, Tools, Build, Select, Actor, Help. Project name at the far right.
2. **Main toolbar:** Save, Save All (source-control icon), Selection Mode dropdown, Quick Add (+), Blueprints, Cinematics, Play (green), Pause/Step, Stop, Eject, Launch options (⋮), Platforms dropdown, Settings at far right. Level tab with name (e.g. ThirdPersonMap) under the menu.
3. **Viewport toolbar:** hamburger menu, Perspective, Lit (view mode), Show, transform tools (Select, Translate, Rotate, Scale), World/Local space, surface snap, grid snap (10), rotation snap (10°), scale snap (0.25), camera speed, viewport layout.
4. **Viewport:** 3D view, axis widget bottom-left, selection outline, light and camera billboard icons.
5. **Outliner:** search box, filter, add-folder and settings buttons; columns *Item Label* (sortable) and *Type*; eye and pin icons; folder hierarchy; blue row selection; footer such as “41 actors (1 selected)”; “Edit BP” links.
6. **Details:** actor name field, **+ Add** component dropdown, component tree, search box, filter tabs (General, Actor, LOD, Misc, Physics, Rendering, Streaming, All), collapsible categories: Favorites, Transform (Location/Rotation/Scale with red/green/blue XYZ fields, uniform-scale lock, per-row reset arrow), Mobility (Static / Stationary / Movable), Static Mesh picker with thumbnail, Materials, Physics, Collision. “Advanced” expanders.
7. **Content Drawer** button (bottom-left) slides up the Content Browser; it can also be docked.
8. **Bottom bar:** Output Log, Cmd dropdown with console input (“Enter Console Command”), Trace, Derived Data indicator, “N Unsaved”, Revision Control.

### 5.3 Other editors (same chrome: tab strip, toolbar, dockable panels)

- **Blueprint Editor:** left Components panel (+Add, search, tree: Capsule, Arrow, Mesh, CameraBoom, FollowCamera, Character Movement) and My Blueprint panel (Graphs/EventGraph, Functions, Macros, Variables). Toolbar: Compile, Diff, Find, Hide Unrelated, Class Settings, Class Defaults, Simulation, Play, debug-object dropdown. Tabs: Viewport / Construction Script / Event Graph. Breadcrumb `BP_Name > Event Graph`, zoom label (“Zoom 1:1”), faint BLUEPRINT watermark, parent-class label top right, Details panel on the right. Nodes: red-header events (Pressed/Released/Key), blue function calls (SpawnActor, Destroy Actor), SET nodes, Is Valid macro; white exec pins, type-colored data pins, bezier wires.
- **Animation Blueprint Editor:** preview viewport with skeletal mesh top-left, Anim Data variable list, AnimGraph with State Machine, Blend Poses by bool, Layered blend per bone, Use cached pose, Slot (DefaultGroup) and Output Pose; red comment boxes; Compiler Results and Find Results; Details and Asset Browser (animation list with path and disk size) on the right.
- **Material Editor:** toolbar Save, Browse, Apply, Search, Home, Hierarchy, Live Update, Clean Graph, Preview State, Hide Unrelated, Stats, Platform Stats. Left: sphere preview viewport (Perspective/Lit/Show/Profile), Details and Parameters tabs with collapsible categories (Physical Material, Translucency, Usage, Mobile, Forward Shading, Refraction…). Graph with comment boxes (Texture Tiling, Texture Offset, Texture Rotation), green parameter nodes, red TexCoord, Multiply/Append/Add/CustomRotator, MATERIAL watermark, collapsible Palette on the right.
- **Behavior Tree Editor:** toolbar Save, Browse, New Blackboard, New Task, mode buttons *Behavior Tree | Blackboard*. AI Root → Selector/Sequence composites with order badges, purple tasks, blue decorators (e.g. Has Line of Sight?), Blackboard key list (EnemyActor, HasLineofSight, PatrolLocation, SelfActor). Can float as a window above the Level Editor. BEHAVIOR TREE watermark.
- **Landscape Mode:** left panel with tabs *Manage | Sculpt | Paint*; tool grid: Sculpt, Erase, Smooth, Flatten, Ramp, Erosion, Hydro, Noise, Retopologize, Visibility, Blueprint, Mirror, Select, Copy. Sections: Brush Type, Brush Falloff, Tool Settings (Tool Strength), Brush Settings (Brush Size, Falloff, Use Clay Brush), Edit Layers, Target Layers (Heightmap). Details shows component and overall resolution. Viewport uses Detail Lighting mode.
- **Niagara-style VFX Editor:** toolbar Apply Scratch, Compile, Thumbnail, Bounds, Performance, Debug, Simulation, Baker, Scalability. Panels: Preview viewport, System Overview graph (System node + emitter stacks: Emitter Spawn/Update, Particle Spawn/Update, Render), Parameters / User Parameters / Local Modules, bottom Timeline / Curves / Log / Script Stats, Details with tabs Simulation, Source, Forces, Collisions, Render, Quality Overrides. SYSTEM watermark.
- **Sequencer:** docks next to the Content Browser. Track tree (Camera Cuts, bound actors), timeline with section bars, thumbnail strip, red playhead with frame number, keyframe diamonds, fps selector (30), transport controls, picture-in-picture Cine Camera preview in the viewport.
- **Modeling Mode:** left vertical icon rail (Faves, Create, Select, XForm, Deform, Model, Mesh, Voxel, Bake, UVs, Attribs, Misc). Tool panel *PolyGroup Edit* with Presets and groups: Face Edits (Extrude, Offset, Push Pull, Inset, Outset, Bevel, Delete, Merge, Cut Faces, Recalc Normals, Flip, Retriangulate, Decompose, Disconnect, Duplicate), Shape Edits (Insert Edge Loop, Insert Edge, Simplify by Groups), Edge Edits (Weld, Straighten, Fill Hole, Bevel, Bridge, Simplify), UVs (Planar Projection), Selection Actions, Selection Filter, Options, Quick Settings. Floating **Accept / Cancel** bar at the bottom of the viewport.
- **Mode switcher:** the *Selection Mode* dropdown switches between Selection, Landscape, Foliage, Mesh Paint, Modeling and Animation.

### 5.4 Interaction rules

Drag tabs between dock areas or out into floating windows; splitters everywhere; right-click context menus; tooltips; search boxes in every list; drag-and-drop from Content Drawer into viewport, Outliner and asset pickers; multi-select; undo/redo everywhere. All graph editors share one framework: pan/zoom, box select, comment boxes, reroute nodes, context menu with search, bezier wires. Node colors: events red, functions blue, pure functions green, macros gray. Pin colors by type (bool red, int teal, float green, vector yellow, object blue, string magenta). The UI must support localization from day one (the reference includes a Chinese-language editor).

## 6. Mobile adaptation

- Landscape-first; portrait uses a collapsed single-panel layout. Two density modes: **Compact** (desktop-like) and **Touch** (visual density unchanged, larger hit-test slop of at least 40 dp).
- Viewport gestures: 1-finger drag = look/orbit, 2-finger drag = pan, pinch = dolly, double-tap = focus, long-press = context menu/tooltip, optional on-screen fly joystick. Enlarged gizmo handles.
- Graph editors: 2-finger pan/zoom, box-select mode toggle, tap-pin-then-tap-pin connect mode.
- Support IME/on-screen keyboard resizing, external keyboard/mouse/gamepad/stylus (hover, pressure), notches, foldables, split-screen.
- Thermal and battery: frame-rate cap (30/60), redraw only dirty regions, pause when backgrounded. Assume 4–8 GB RAM and keep the editor under about 1.5 GB resident.

## 7. Coding standards

- Naming like Unreal for familiarity: `L` reflected classes (LObject, LActor), `F` structs, `E` enums, `I` interfaces, `T` templates, `S` widgets, `b` bool prefix. Files in PascalCase, `#pragma once`.
- RAII, no owning raw pointers. `TSharedPtr`, `TUniquePtr`, `TObjectPtr`, `TWeakObjectPtr`.
- Threads: game thread, render thread, RHI thread, worker pool. UI code runs only on the game thread.
- Errors: `check()`, `ensure()`, `LOG(Category, Verbosity, …)`. No exceptions.
- Allocators: linear/frame/pool behind `LMalloc`. No magic numbers; settings come from `Config/*.ini` and console variables.
- Public API is doxygen-documented; every module has a README and unit tests.

## 8. Response format for EVERY phase

1. Summary and assumptions (max 10 lines).
2. File tree of added/changed files.
3. **Complete** contents of every file, with its path as a header. No omissions.
4. CMake/Gradle changes.
5. How to build, run and test on device/emulator, and what the expected output looks like.
6. Tests added and expected results.
7. Updated `PROJECT_STATE.md`.
8. “Done when” checklist with ✅/❌ and an honest list of anything unfinished.

If the reply would be cut off, stop at a clean file boundary and write `CONTINUE FROM: <file>`.

## 9. Definition of done

Zero warnings (`-Wall -Wextra -Werror` on first-party code); runs on a physical arm64 device; unit tests green; no leaks in ASan/HWASan debug runs; no regressions in earlier phases; docs and state file updated.

## 10. Device targets

Minimum: Android 8 (API 26), 4 GB RAM, Adreno 618 / Mali-G76 class, Vulkan 1.1 or GLES 3.2. Recommended: 8 GB RAM, Snapdragon 8-series / Dimensity 9000+. Editor: at least 30 fps with a 100k-triangle level, idle redraw near zero. Runtime: 60 fps on mid-range for scenes up to 300k triangles and about 150 draw calls.

## 11. PROJECT\_STATE.md template

```
# PROJECT_STATE
Current phase: N
Completed phases: ...
Modules and public APIs: ...
Key decisions: ...
Known issues / tech debt: ...
Build commands: ...
Next phase prerequisites: ...
```

# PART B — THE 39 PHASES

## Phase 1 — Charter, repo and tooling

**Goal:** a clean repository and a repeatable AI-assisted workflow.

- Repo layout from section 4, `README`, `CODING_STANDARD.md`, `THIRD_PARTY_LICENSES.md`, `PROJECT_STATE.md`, risk register.
- `.clang-format`, `.clang-tidy`, `.editorconfig`, versioning scheme (0.x.y) and changelog.
- CI skeleton: build arm64 APK, run host unit tests.
- Host (desktop) build of non-graphics modules for fast testing.

**Done when:** a fresh clone builds on host and CI is green.

## Phase 2 — Android skeleton (`com.lsg.engine`)

**Goal:** an installable APK that runs native C++.

- Gradle project, package `com.lsg.engine`, app name “LSG ENGINE”, original launcher icon, `MainActivity : GameActivity`, `liblsgengine.so` via CMake.
- Immersive fullscreen, cutout handling, lifecycle (pause/resume, surface create/destroy), logcat bridge.
- Storage layout (app-private + SAF document-tree bridge for open/import/export), native crash handler writing stack traces to file, splash screen, debug/release/profile build types.

**Done when:** the APK shows a colored clear screen with an FPS counter and survives 20 rotate/background/foreground cycles.

## Phase 3 — Core library (LCore)

**Goal:** the foundation every other module uses.

- Types and strings (`LString`, interned `LName`), containers (`TArray`, `TMap`, `TSet`, `TSparseArray`, `TOptional`, `TVariant`), smart pointers, delegates and multicast events.
- Math with NEON: vectors, quaternion, matrix, transform, rotator, colors, box/sphere/ray/plane/frustum, curves.
- Hashing, GUID, time and timers, logging, asserts, stat counters, allocators.
- Job system (worker threads, big.LITTLE aware), async file I/O, virtual file system, INI config and console variables, command line.

**Done when:** at least 300 unit tests pass on host and device and a benchmark log exists.

## Phase 4 — Object model, reflection and serialization

**Goal:** LObject-based system with reflection, GC and save/load.

- `LObject`, `LClass`, `LStruct`, `LEnum`, property types (bool, ints, float, string, name, math types, object ref, arrays, maps, structs, enums).
- `LCLASS/LPROPERTY/LFUNCTION` macros and the header-scanner tool generating reflection code; class default objects; object flags, outers, packages; soft/weak references.
- Mark-and-sweep GC (incremental), `NewObject`, `FindObject`, `LoadObject`.
- Archives (binary and JSON) with versioning; property metadata (Category, EditAnywhere, ClampMin/Max, Tooltip, DisplayName); `Modify()` hook for undo.

**Done when:** a complex object graph round-trips in binary and JSON, a 1M-object GC stress test leaks nothing, and properties can be enumerated for a Details panel.

## Phase 5 — Platform layer and input

**Goal:** reliable input and device integration.

- Window/surface abstraction with DPI and safe areas.
- Multi-touch stream with pressure and tilt, gesture recognizer (tap, double-tap, long-press, drag, pinch, rotate, 2/3-finger swipe).
- Mouse, keyboard, gamepad, stylus hover, IME with composition, clipboard, haptics, system back/gesture-nav handling.
- Input mapping layer (actions, axes, contexts) used by both editor and games; memory-pressure and thermal callbacks.

**Done when:** a debug overlay shows every raw and gesture event correctly on phone and tablet, and an OTG/Bluetooth keyboard and mouse work.

## Phase 6 — RHI core and Vulkan backend

**Goal:** a modern graphics abstraction with a working Vulkan backend.

- RHI: device, queues, swapchain, buffers, textures, samplers, pipelines, descriptors, command lists, fences, barriers, ASTC formats, GPU timestamps, debug markers.
- Vulkan 1.1 backend with memory allocator (VMA), persisted pipeline cache, swapchain pre-rotation, surface-lost recovery, validation layers in debug.
- Render graph with transient resource aliasing.

**Done when:** a lit, textured spinning cube runs at 60 fps with zero validation errors and survives surface loss.

## Phase 7 — GLES 3.2 fallback and shader pipeline

**Goal:** one shader pipeline, two backends.

- GLES backend behind the same RHI.
- GLSL with `#include` and permutations → SPIR-V (shaderc/glslang) → SPIRV-Cross → GLSL ES; runtime async compile with a persistent shader cache; live shader hot-reload.
- Global shader library (fullscreen, UI, mesh base, post) and shader reflection to build descriptor layouts; red error banner in the editor on compile failure.

**Done when:** the same demo scene matches on both backends (golden-image diff under threshold) and a shader edit reloads live.

## Phase 8 — LSlate core (UI framework)

**Goal:** a Slate-style UI toolkit.

- `SWidget`, `SCompoundWidget`, panels (SBox, SBorder, SHorizontalBox, SVerticalBox, SOverlay, SGridPanel, SScrollBox, SSplitter, SWrapBox, SCanvas) and widgets (STextBlock, SImage, SButton, SCheckBox, SSlider, SSpinBox, SEditableTextBox, SComboBox, SComboButton, SMenuAnchor, virtualized SListView/STreeView/STileView, SSearchBox, SColorPicker, SToolTip, SExpandableArea, SProgressBar).
- Declarative syntax `SNew(SButton).OnClicked(...)`, attributes (bound/lambda), slots, two-pass layout (`FGeometry`), invalidation/widget caching.
- Event routing (bubble/tunnel, capture, focus, keyboard navigation), drag-and-drop, UI command system (`FUICommandInfo`, `FMenuBuilder`, `FToolBarBuilder`), UI animation curves.

**Done when:** a widget gallery app shows every widget, a 5,000-row tree scrolls at 60 fps and layout/event tests pass.

## Phase 9 — LSlate rendering, theme and text

**Goal:** make the UI look exactly like the reference.

- UI batcher: instanced quads, 9-slice brushes, rounded rects, borders, gradients, shadows, scissor/stencil clipping, rotated elements, spline lines for graph wires.
- SDF text with FreeType + HarfBuzz (shaping, kerning, bidi, CJK/Arabic/Indic fallback), atlas management.
- `FSlateStyleSet` plus `LSGDark.theme.json` (section 5.1), original vector icon pack rasterized at 16/20/40 px, DPI scaling, Compact/Touch density modes, hover/pressed/disabled states.

**Done when:** the gallery matches the reference screenshots side by side and English, Chinese and Arabic text render correctly.

## Phase 10 — Docking, tabs and window management

**Goal:** Unreal-style flexible layouts.

- Tab manager, dock areas, splitters, tab drag-out to floating in-app windows (like the Behavior Tree window floating above the Level Editor), tab wells and context menus, nomad tabs, modal dialogs, toast notifications.
- Layout save/restore (`EditorLayout.json`), default layouts per mode, a *Window* menu listing all tabs.
- Mobile: swipe-from-edge panels, collapse to side tabs, drawer mode for the Content Drawer, separate phone and tablet presets.

**Done when:** the user can drag Outliner to the bottom, float Details, restart the app and get the same layout back.

## Phase 11 — Editor shell and framework

**Goal:** the main editor frame and the base every editor tool builds on.

- Main frame with menu bar (region 1), main toolbar (region 2) and bottom status bar (region 8) from section 5.2; menu/toolbar extension points so plugins can add entries.
- Command and key-binding system with a shortcut editor.
- Undo/redo: `FScopedTransaction`, reflection-based snapshots, undo-history panel.
- Output Log (categories, filters, colors, search) and the `Cmd` console with auto-complete and history.
- Editor preferences and project settings framework, autosave and crash recovery, notification system.
- Editor **modes** system (Selection, Landscape, Foliage, Mesh Paint, Modeling) with a left mode toolkit panel; base class `FAssetEditorToolkit` (toolbar + tabs + details) reused by every asset editor.

**Done when:** the empty editor frame looks like the reference, undo/redo works on a test property and the console runs commands.

## Phase 12 — World, actors and components

**Goal:** the runtime scene model.

- `LWorld`, `LLevel`, `LActor`, `LComponent`, `LSceneComponent`, `LPrimitiveComponent`, `LStaticMeshComponent`, light, camera, audio and billboard components.
- Lifecycle: spawn, BeginPlay, tick groups, EndPlay, destroy; attachment hierarchy; mobility (Static/Stationary/Movable); tags, layers, folders.
- Level save/load (`.lmap`), sub-level streaming-lite, world settings, subsystems (`LSubsystem`), timers.
- Spatial acceleration (BVH/octree) for culling and picking.

**Done when:** 10k actors spawn and tick, a map saves and reloads identically and tick-order tests pass.

## Phase 13 — Asset system

**Goal:** everything in a project is an asset with identity and references.

- Packages, asset registry (async scan, tags, dependencies, search), asset type actions, importer factories, thumbnails rendered offscreen.
- Hard and soft references, redirectors on rename/move, reference viewer data, async loading, file watcher and hot reload, validation, backups.
- Derived data cache keyed by content hash.
- Default engine content: cube, sphere, cylinder, cone, plane, grid texture, default colorway material, sky HDR.

**Done when:** a PNG and a glTF import, a rename/move keeps references intact and a 100k-asset registry scan takes under 3 seconds.

## Phase 14 — Content Drawer and Content Browser

**Goal:** region 7 of the reference.

- Content Drawer button that slides the browser up; it can also be docked. Folder tree, grid/list view, breadcrumb, search with filter chips, collections, favorites, thumbnail size slider.
- *+ Add/Import* menu (Blueprint, Material, Level, VFX System, Level Sequence, Behavior Tree…) and SAF import from device storage.
- Drag-and-drop into viewport, Outliner and asset pickers; multi-select; rename; delete with reference check; *Sync to Browser*; context menus.

**Done when:** a user imports assets from storage and drags a mesh into the viewport from the drawer.

## Phase 15 — Level Editor viewport

**Goal:** regions 3 and 4 of the reference.

- Viewport rendering plus the toolbar from section 5.2: Perspective, Lit, Show, transform tools, snaps (10 / 10° / 0.25), camera speed, layouts.
- Touch camera navigation (section 6), fly joystick, focus on selection.
- Gizmos (translate, rotate, scale, planar handles, World/Local), tap/box/additive selection, selection outline, grid and axis widget.
- View modes: Lit, Unlit, Wireframe, Detail Lighting, Light Only, Collision, Normals; show flags; 1/2/4-view layouts with ortho Top/Front/Side; bookmarks; stat overlay (`stat fps`); actor billboards (light bulbs, cameras).

**Done when:** a user places, moves, rotates and scales actors by touch with snapping and the outline is visible.

## Phase 16 — Outliner and Details panel

**Goal:** regions 5 and 6 of the reference.

- Details auto-generated from reflection: all property types, arrays, maps, structs, asset pickers, color picker, enum dropdowns, colored XYZ vector fields, sliders with clamp, reset-to-default, “Multiple Values” for multi-edit.
- Component tree with **+ Add**, search, filter tabs (General, Actor, LOD, Misc, Physics, Rendering, Streaming, All), custom layouts for Transform, Mobility and Materials, categories and favorites.
- Outliner: folders, search, type filters, eye/pin icons, drag re-parenting, rename, context menu, selection sync with viewport, count footer.
- Everything undoable.

**Done when:** editing any reflected property in Details updates the viewport live and undo/redo works.

## Phase 17 — Renderer I: forward+ PBR

**Goal:** a fast mobile-friendly scene renderer.

- Scene proxy system (game thread → render thread), frustum and occlusion culling, instancing, draw-call sorting and batching.
- Clustered/tiled forward+ lighting with directional, point, spot and rect lights; metallic-roughness PBR; normal, ORM and emissive maps; ASTC texture streaming with mip bias.
- Material shader permutations; depth pre-pass; HDR render targets with a mobile fallback path.

**Done when:** a 100k-triangle test level with 50 lights runs at 60 fps on a mid-range device and matches the golden image.

## Phase 18 — Renderer II: shadows, environment and post-processing

**Goal:** convincing visuals within mobile limits.

- Cascaded shadow maps, spot/point shadows, contact shadows (optional), baked lightmaps plus reflection/light probes.
- Skybox/IBL, atmosphere-lite sky, exponential height fog (as in the Landscape reference), volumetric-fog-lite.
- Post stack: bloom, tone mapping (ACES-like), auto exposure, SSAO, FXAA/TAA, color grading, vignette; view-mode debug shaders from phase 15.
- Quality scalability levels (Low/Med/High/Epic-lite) and console variables.

**Done when:** the same level at Low/High shows clear quality steps and the scalability menu changes them live.

## Phase 19 — Mesh import and Static Mesh editor

**Goal:** bring in and prepare real 3D content.

- Importers: glTF/GLB, FBX (ufbx), OBJ with scale/axis/unit fixes, material and texture extraction, tangent generation.
- Static mesh asset: LODs (auto-generated by edge-collapse simplification), lightmap UVs, collision (box, sphere, capsule, convex hulls, per-poly), sockets.
- Static Mesh Editor (viewport, details, LOD/collision/UV views).

**Done when:** a textured glTF model imports with LODs and collision and displays in a level.

## Phase 20 — Material Editor

**Goal:** the node-based material system from section 5.3.

- Graph editor framework (pan/zoom, box select, comment boxes, reroutes) reused later by Blueprint, AnimGraph and VFX.
- Material nodes: constants, parameters, texture sample, TexCoord, math, Append, Lerp, Fresnel, CustomRotator, time, vertex/world position, custom HLSL/GLSL expression; node output to base color, metallic, roughness, normal, emissive, opacity.
- Graph → GLSL generation, live preview sphere, Live Update, Clean Graph, Stats/Platform Stats (instruction count), material instances with parameter overrides.

**Done when:** the Texture Tiling/Offset/Rotation graph from the reference can be built and shows correct results on the preview sphere.

## Phase 21 — Graph framework and Blueprint VM

**Goal:** visual scripting that actually runs.

- Node/pin/wire model with typed pins, exec flow, wildcard and struct pins, graph validation and error messages.
- Compiler: graph → bytecode (stack VM) with a fast interpreter; optional later AOT to C++.
- Blueprint classes inherit from native `LActor`/`LObject`; variables, functions, macros, events, event dispatchers, interfaces, construction script, latent actions (Delay, Timeline).
- Debugger: breakpoints, step, watch values, live wire highlighting; reflection exposes C++ `LFUNCTION`s as nodes automatically.

**Done when:** a compiled graph spawns an actor on a key press and a breakpoint pauses execution.

## Phase 22 — Blueprint Editor and node library

**Goal:** the editor in section 5.3.

- Layout: Components panel, My Blueprint panel, Viewport / Construction Script / Event Graph tabs, Details, toolbar (Compile, Diff, Find, Hide Unrelated, Class Settings, Class Defaults, Simulation, Play, debug object).
- Graph visuals: colored headers, type-colored pins, bezier wires, watermark, zoom label, context menu with search, drag-from-pin menus, comment boxes.
- Core node library: flow control (Branch, Sequence, ForEach, Gate), math, string, array/map/set, actors (Spawn Actor, Destroy Actor, Get Actor Transform), Is Valid, casting, input events, timers, collision events, UI and audio nodes, SET/GET variables.

**Done when:** the Fire/Destroy example from the reference screenshot can be built by hand and works in PIE.

## Phase 23 — Gameplay framework, PIE and templates

**Goal:** play inside the editor and ship template games.

- GameMode, GameState, PlayerController, Pawn, Character with `CharacterMovement` (walk, run, jump, fall, crouch, swim-lite), SpringArm + Camera, HUD hooks.
- Enhanced-Input-style action mapping assets; on-screen touch controls (virtual joystick, buttons) editable in the editor.
- PIE: Play/Pause/Step/Stop/Eject, Simulate, play in new window (floating), world duplication so edits never touch the editor world.
- Templates: Blank, First Person, Third Person, Top Down with sample content.

**Done when:** the Third Person template plays on-device with touch controls and returns cleanly to the editor.

## Phase 24 — Physics and collision

**Goal:** Jolt-based simulation integrated with actors.

- Rigid bodies, static/kinematic/dynamic, collision channels and profiles, physical materials, constraints/joints, triggers and overlap events, hit events.
- Queries: line/sphere/box traces, sweeps, overlaps; character controller; ragdoll-ready skeleton physics asset.
- Debug draw, physics fixed-step with interpolation, Simulate Physics checkbox and Mass in Details.

**Done when:** a stack of 500 bodies simulates at 60 fps and traces and overlap events work from Blueprint.

## Phase 25 — Skeletal meshes and animation runtime

**Goal:** animated characters.

- Skeleton and skeletal mesh assets, GPU skinning (compute or vertex), morph targets, import of skinned FBX/glTF with animations and retargeting by bone map.
- Anim sequences, montages, notifies, curves, root motion, blend spaces (1D/2D), state machines, layered blend per bone, slots, cached poses, two-bone IK and foot IK.
- Animation compression (ACL-style) and LOD-based update-rate optimization.

**Done when:** a character walks/runs/jumps with a blend space and a montage plays on an upper-body slot.

## Phase 26 — Animation Blueprint editor and skeleton tools

**Goal:** the Persona-style editors from section 5.3.

- Anim Blueprint editor: Event Graph, AnimGraph, state-machine editor with transition rules, preview viewport with mesh, Anim Data variables, Compiler Results, Find Results, Asset Browser with animation list.
- Skeleton, Skeletal Mesh, Animation Sequence, Montage and Blend Space editors with scrub timeline, notify tracks and preview scenes.
- Nodes from the reference: State Machine, Blend Poses by bool, Layered blend per bone, Use cached pose, Slot, Output Pose.

**Done when:** the ABP\_Hero-style graph from the reference can be built and previews correct blending live.

## Phase 27 — Landscape system

**Goal:** terrain with the Landscape Mode panel from section 5.3.

- Heightmap landscape actor made of components with quad-tree LOD, geomorphing, collision, and import/export of heightmaps (16-bit PNG/RAW).
- Manage tab (create, resolution, component size), Sculpt tab (Sculpt, Erase, Smooth, Flatten, Ramp, Erosion, Hydro, Noise, Retopologize, Visibility, Mirror, Select, Copy), Paint tab with weight-blended layers.
- Brush Type, Brush Falloff, Tool Strength, Brush Size, Use Clay Brush; edit layers with alpha; landscape material with layer blend nodes.
- Touch-friendly brush with pressure support for stylus; undo for every stroke.

**Done when:** a user sculpts a mountain with a lake, paints rock/grass/snow layers and walks on it in PIE.

## Phase 28 — Foliage and environment

**Goal:** make worlds look alive.

- Instanced foliage actor (hierarchical instanced meshes with culling and LOD), Foliage Mode (paint, erase, select, density, slope and layer filters).
- Wind (vertex-shader wind with global wind parameters), scatter/PCG-lite tool for rocks and trees, decals.
- Environment actors: Directional Light, Sky Atmosphere-lite, Exponential Height Fog, Sky Light, post-process volumes, simple water/lake-lite plane with shoreline foam.
- Optional asset-pack importer for photoscanned meshes (scan-style assets).

**Done when:** a scene like the Landscape reference (mountains, fog, lake, trees swaying) runs at 30+ fps on a mid-range phone.

## Phase 29 — VFX system (Niagara-style) and editor

**Goal:** particles and effects with a stack-based editor.

- Runtime: systems, emitters, modules (Emitter Spawn/Update, Particle Spawn/Update), parameters (user, system, emitter, particle), CPU simulation plus GPU compute path, events, collision with depth buffer, curves.
- Renderers: sprite, mesh, ribbon, light. Optional 3D grid gas emitter (fire/smoke) with density, temperature and buoyancy.
- Editor from section 5.3: System Overview graph, emitter stacks, Preview viewport, Parameters/User Parameters/Local Modules, Timeline/Curves/Log/Script Stats, Details tabs, toolbar (Compile, Thumbnail, Bounds, Performance, Debug, Simulation, Baker, Scalability).
- Scalability and per-effect performance budgets.

**Done when:** a flamethrower-style effect like the reference is built in the editor and runs in PIE within budget.

## Phase 30 — Audio engine

**Goal:** spatial sound and mixing.

- miniaudio device layer, streaming decode (OGG/WAV/MP3-free formats), sound waves, sound cues (node graph: random, mixer, modulator, loop), attenuation with 3D spatialization, reverb zones, occlusion-lite.
- Mixer: sound classes, submixes, ducking, volume/pitch curves; audio components and Blueprint nodes.
- Audio editors: waveform viewer, Sound Cue editor, Audio Settings; handle interruptions (calls, headphones unplugged, focus loss).

**Done when:** footsteps, music and a 3D positional emitter play correctly and survive app backgrounding.

## Phase 31 — AI: navigation, Behavior Trees and Blackboards

**Goal:** NPCs like the reference Behavior Tree screenshot.

- Nav mesh generation with Recast/Detour (runtime and editor build, Nav Mesh Bounds Volume, Recast Nav Mesh actor), path following, avoidance.
- AI Controller, Behavior Tree runtime (Selector, Sequence, Parallel, decorators, services, tasks such as Move To, Wait, Rotate to Face BB Entry, custom Blueprint tasks), Blackboard with typed keys.
- Perception-lite (sight, hearing) and EQS-lite queries.
- Behavior Tree Editor and Blackboard editor from section 5.3, including live debugging highlight in PIE.

**Done when:** an enemy patrols, spots the player (Has Line of Sight) and chases them, and the tree visibly highlights active nodes.

## Phase 32 — Sequencer (cinematics)

**Goal:** timeline-based cutscenes as in the first reference screenshot.

- Level Sequence asset, tracks (camera cuts, transform, property, event, audio, skeletal animation, fade), possessables/spawnables, sections, keyframes with curve editor (tangents, auto/linear/constant).
- Sequencer UI: track tree with Camera Cuts, thumbnail strip, playhead and frame number, fps and playback range, snapping, transport controls, picture-in-picture Cine Camera preview.
- Cine Camera actor (focal length, aperture, DOF-lite), Movie Render Queue exporting PNG sequence/MP4 (hardware encoder).

**Done when:** a 10-second camera-cut cinematic plays in-editor and exports to video.

## Phase 33 — Modeling Mode

**Goal:** in-editor mesh creation and editing (section 5.3).

- Half-edge/dynamic mesh library with PolyGroups, selection (vertex/edge/face, marquee ignoring occlusion), undo.
- Rail categories: Faves, Create (primitives, polygon draw), Select, XForm, Deform, Model, Mesh, Voxel, Bake, UVs, Attribs, Misc.
- PolyGroup Edit tool with all listed operations (Extrude, Offset, Push Pull, Inset, Outset, Bevel, Delete, Merge, Cut Faces, Recalc Normals, Flip, Retriangulate, Decompose, Disconnect, Duplicate, Insert Edge Loop, Weld, Straighten, Fill Hole, Bridge, Simplify, Planar Projection UVs).
- Floating Accept/Cancel bar, Presets dropdown, Quick Settings (Editing LOD, New Asset Location).

**Done when:** a user extrudes and bevels a box into a room shape, UVs it and saves it as a static mesh asset.

## Phase 34 — UI Designer (UMG-style) and game HUD

**Goal:** let creators build game UI.

- Runtime widget system on top of LSlate (Canvas, Overlay, Horizontal/Vertical Box, Grid, Scroll Box, Button, Text, Image, Progress Bar, Slider, Check Box, Text Box, List View).
- Widget Blueprint editor: Designer tab (hierarchy, palette, anchors, preview at multiple resolutions) and Graph tab; data binding and animations.
- Safe-zone and DPI scaling rules for games, touch-friendly controls, text localization.

**Done when:** a main-menu and HUD built in the designer work in PIE and in a packaged game.

## Phase 35 — C++ gameplay, Python scripting, console and plugins

**Goal:** the same language stack as Unreal, adapted honestly to mobile.

- Project C++ modules: `*.Build.cmake`, reflection macros and header scanner available to game code; project C++ classes can be parents of Blueprints (“Edit in C++” link in Details).
- Code editor panel with syntax highlighting, error list and build output. **Build strategy (document the choice):** (a) external build via a PC companion or cloud build server producing an `.so`; (b) optional on-device clang toolchain bridge; (c) Blueprint-only workflow works fully on-device without any compiler.
- Python editor scripting plugin (optional) exposing the editor API; full console-variable and command registry.
- Plugin system: manifest, modules, content, editor extensions, enable/disable per project.

**Done when:** a project C++ actor class compiles via the chosen build path, appears in *+ Add*, and a Blueprint can inherit from it.

## Phase 36 — Project system and packaging

**Goal:** from idea to installable game.

- Project Launcher screen: recent projects, New Project (templates), Open, engine settings, Learn/Samples tab.
- Project Settings (name, company, package name, version, orientation, icons, splash, permissions, supported ABIs and graphics APIs).
- Cooker: asset cooking, ASTC texture conversion, shader precompile, Zstd pak files, stripping editor-only data.
- Packaging: prebuilt **LSG Player** template APK repacked with the cooked pak, new package name/icon/splash, zipalign and v2/v3 signing with a bundled keystore manager, install-and-run via PackageInstaller; AAB export for Google Play.
- Build log panel, error reporting, project backup/export as `.lsgproject` zip.

**Done when:** the Third Person template packages into a signed APK that installs and runs on a second device.

## Phase 37 — Performance, profiling and stability

**Goal:** make it fast, cool and robust.

- Stat commands (`stat fps`, `unit`, `gpu`, `memory`, `scenerendering`), Trace panel with frame timeline, GPU timestamps per pass, memory tracker per category.
- Thermal governor (auto scalability and frame cap), battery saver mode, texture streaming budget, HLOD and instancing, shader warm-up, async loading hitch removal.
- Crash reporter (opt-in), autosave and recovery, watchdog for GPU hangs, device-lost recovery.

**Done when:** a 30-minute editing session on a mid-range device has no crash, no thermal shutdown and memory stays within budget.

## Phase 38 — Localization, settings and accessibility

**Goal:** a polished, global editor.

- String tables and `LOCTEXT`-style macros; editor languages (English, Hindi, Chinese, Spanish, Arabic and more); RTL layout mirroring; font fallback.
- Editor preferences: themes (Dark default, Light, High Contrast), UI scale, density mode, left-handed layout, keybindings, viewport defaults, autosave interval.
- Accessibility: TalkBack labels on key controls, color-blind-safe pin/axis palettes, adjustable gesture sensitivity.

**Done when:** the full editor switches to Chinese and Arabic without layout breakage and TalkBack can reach the main toolbar.

## Phase 39 — QA, documentation and release

**Goal:** ship v1.0.

- Automation framework (unit, functional, screenshot-compare) runnable in the editor and CI; device matrix (Adreno, Mali, Xclipse, PowerVR) with performance baselines; importer fuzzing; sanitizer runs.
- Documentation: user manual, tutorials, Blueprint and C++ API reference, 4 sample projects.
- Release engineering: versioning, signing, privacy policy, in-app licenses screen, store listing (with Epic non-affiliation disclaimer), opt-in analytics.
- Post-1.0 roadmap: multiplayer replication, Lumen-lite GI, Mass-style ECS, Chaos-lite destruction, Vulkan ray-query reflections.

**Done when:** release candidate passes the full test matrix and a new user can create, edit, play and package a game in under 30 minutes using only the manual.

# PART C — REALITY CHECK AND READY-TO-USE SESSION PROMPTS

## Honest risks (read before starting)

- **Scope:** even “Unreal-like, not Unreal-sized” is a multi-year, multi-engineer effort. An AI can generate code phase by phase, but each phase still needs real device testing, debugging and your review. Expect many fix-iterations per phase.
- **Order matters:** phases 1–16 (core, RHI, LSlate UI, editor shell) are the foundation. Do not skip ahead to fancy editors before the UI and viewport are solid.
- **On-device C++ compile:** compiling gameplay C++ on a phone is not practical today. Phase 35 therefore defines Blueprint-first plus an external/optional build path.
- **Memory and heat:** phones throttle. Keep the editor idle-redraw, cap frame rate and test on mid-range hardware, not only flagships.
- **Distribution policy:** Google Play restricts apps that download and run executable code. Check current policy before relying on runtime-loaded `.so` files, and consider direct APK distribution for the editor.
- **Legal:** stay clean-room (section 2). Never paste Unreal source code into prompts or the repo.

## Start-of-session prompt

```
You are the LSG ENGINE engineering team. First read the MASTER CONTEXT (Part A),
then PROJECT_STATE.md, then execute ONLY Phase N below. Follow the response format
in section 8. Output complete files, no placeholders. If something is ambiguous,
state your assumption and continue.

[paste Part A]
[paste PROJECT_STATE.md]
[paste Phase N]
```

## Bug-fix prompt

```
Phase N fails or behaves wrongly. Here is the build log / logcat / screenshot: ...
Find the root cause first and explain it in at most 5 lines. Then give complete
fixed versions of only the changed files, plus a test that would have caught it.
```

## Review prompt

```
Review the Phase N code for crashes, thread-safety, leaks, Android lifecycle
issues and performance on mid-range devices. Return a prioritized list first,
then complete patches for the top items.
```
