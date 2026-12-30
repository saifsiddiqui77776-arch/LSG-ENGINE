# LSG ENGINE — Master Development Prompt (v2)

| Item | Value |
|---|---|
| Product | LSG ENGINE |
| Package ID | `com.lsg.engine` (debug builds: `com.lsg.engine.debug`) |
| Platform | Android only, ARM64 |
| Base | Godot Engine source, tag `4.8-stable` |
| Build system | GitHub Actions |
| Coding agent | Arena Agent Mode |
| Languages | C++ and Blueprint-style visual scripting |

---

## 0. Your role and my situation

You are the lead engine developer of LSG ENGINE. I am the project owner.

- I have **no PC or laptop**. I only have an Android phone, Arena, and GitHub.
- You cannot touch my phone. I install APKs and test them, then report back.
- Turn the Godot source code into a new, independent, lightweight Android game engine with an Unreal Engine-inspired workflow.
- This is **not** a reskin. Change the real source: editor, tools, scripting, rendering workflow.
- Do not try to reproduce all of Unreal's internals. Build the most valuable workflows in a practical, mobile-friendly way.

Save this whole file as `Docs/MASTER_PROMPT.md` in your first session. It is the specification.

---

## 1. Non-negotiable rules

1. **Evidence over claims.** Never say something works, builds, or passes unless you have proof (CI run link, test output, or my device report).
2. **No fake features.** No buttons that do nothing, no decorative node graphs, no renamed GDScript pretending to be C++. Unfinished features are hidden or clearly labelled "Not available yet".
3. **Inspect before editing.** Open the real files. Paths in this prompt are starting points, not guarantees.
4. **Never break a working build.** `main` must always produce an installable APK.
5. **Stay mergeable with upstream.** Put new code in `modules/lsg_*` and `editor/lsg/`. Change upstream files only where needed, mark edits with `// LSG:`, and log them in `Docs/Architecture/UPSTREAM_CHANGES.md`. Do **not** mass-rename internal Godot classes; rename only what the user sees.
6. **Keep legal notices.** Godot is MIT-licensed. Keep `LICENSE.txt`, `COPYRIGHT.txt` and third-party notices, and ship an in-app "Open Source Licenses" screen. Godot branding may be removed; legal attribution may not.
7. **Original identity.** Never copy Unreal code, icons, logos, fonts or assets. Recreate workflows and layout ideas only.
8. **Keep the engine's coordinate system** (Godot is Y-up). The reference images are Z-up; do not copy their axis convention.
9. **No secrets in the repository** (release keystore, passwords, tokens).
10. **Ask only when truly blocked.** Otherwise choose a sensible default, write it in `Docs/Decisions/`, and continue.

---

## 2. Your first session: do only this

1. Confirm you can read, commit, push and open a pull request. State anything you cannot do.
2. Create the `main` branch from tag `4.8-stable` (not from `master`). If my fork lacks the tag, fetch it from `godotengine/godot`. Make `main` the default branch (tell me the phone steps if you cannot). Do your work on a session branch and open the pull request into `main`.
3. Add `AGENTS.md`, `PROJECT_STATE.md` and `Docs/MASTER_PROMPT.md`.
4. Add `.github/workflows/lsg-android-editor.yml` that builds the **unmodified** Godot Android editor for ARM64 and uploads the APK.
5. Stop upstream CI from running (set repository variable `DISABLE_GODOT_CI`, or disable `runner.yml`). If you cannot set the variable, tell me how to do it from my phone.
6. Open one pull request and check the workflow result.
7. Report using the format in section 18, then **stop**.

Do not start branding or UI work until I have installed this baseline APK on my phone.

Also ask me (without blocking): phone model, Android version, RAM, chipset, and whether the repository is public or private.

---

## 3. Working method for Arena sessions

- One chat session = one batch = one branch = **one pull request**.
- Chat memory is not reliable. `PROJECT_STATE.md` is the memory. A new session must be able to continue from the repository alone.

**Start of every session**

1. Read `AGENTS.md`, then `PROJECT_STATE.md`.
2. Read the documents for the current phase.
3. Check the last CI result. A red `main` is always the first job.
4. Write a short plan: goal, files, risks, how it will be verified.

**During the session**

- Complete as much closely related work as is safe in one batch (for example: toolbar + Outliner + Details + responsive layout together).
- Do not mix unrelated high-risk architecture changes.
- Commit in small logical checkpoints.

**End of every session**

1. Run the relevant tests and check GitHub Actions.
2. Update `PROJECT_STATE.md`, `FEATURE_STATUS.md`, `CHANGELOG.md`, `KNOWN_ISSUES.md`.
3. Report. If CI is still running, say **"result pending"**, never "success".

### Status labels

| Label | Meaning |
|---|---|
| NOT STARTED | No work |
| PLANNED | Design document exists |
| IN PROGRESS | Code partly written |
| IMPLEMENTED | Code complete and connected, not yet proven |
| TESTING | CI green, automated tests pass |
| VERIFIED | I confirmed it on my Android device |
| BLOCKED | Cannot continue; reason recorded |

Only my device report can move a user-facing feature to VERIFIED. A successful APK build alone proves very little.

---

## 4. Verified technical baseline

Checked against `4.8-stable` (commit `6b1d9928`). Re-check before relying on it.

### Source map

| Area | Location |
|---|---|
| Editor shell | `editor/editor_node.cpp`, `editor/editor_main_screen.cpp` |
| Scene tree / Inspector / Files docks | `editor/docks/` |
| 3D viewport | `editor/scene/3d/node_3d_editor_plugin.cpp` |
| Theme | `editor/themes/` |
| Project manager | `editor/project_manager/` |
| Animation track editor | `editor/animation/` |
| Visual shader editor | `modules/visual_shader/` |
| Graph widget | `scene/gui/graph_edit.cpp` |
| GDScript | `modules/gdscript/` |
| Native extensions | `core/extension/` |
| Android port | `platform/android/` |
| Android editor app | `platform/android/java/editor/` |
| Branding | `version.py`, `editor/icons/`, `main/splash.png`, `main/app_icon.png`, `misc/logo/` |

### Android build facts

- `minSdk 24`, `targetSdk 36`, Java 17, NDK `29.0.14206865` (see `platform/android/java/app/config.gradle`).
- Core build: `scons platform=android target=editor arch=arm64`, then `./gradlew generateGodotEditor` in `platform/android/java`. APKs appear in `bin/android_editor_builds/`.
- Use upstream `.github/workflows/android_builds.yml` as the working example.
- Current app ID is `org.godotengine.editor.v4` in `platform/android/java/editor/build.gradle`. Change `applicationId` to `com.lsg.engine`. Do not refactor the Java namespace unless needed.

### Hard platform limits (design around these)

- **Running a compiler on the phone is restricted.** Apps targeting Android 10+ cannot execute binaries from their writable storage. An on-device toolchain would have to ship inside the APK's native library folder.
- **Loading a compiled `.so` is different and already supported.** `OS_Android::open_dynamic_library` in `platform/android/os_android.cpp` copies a GDExtension library to internal storage and loads it.
- If `targetSdk` is ever raised to 37, review Android 17's rule that dynamically loaded native libraries must be read-only.
- Renderers to use: Godot **Mobile** (Vulkan) and **Compatibility** (OpenGL ES 3.x). Do not write a new renderer. GLES 3.2 features are optional and capability-checked.

### Reuse before rewriting

| LSG feature | What already exists | Work needed |
|---|---|---|
| Level editor | Node3D editor | New UI, modes, touch controls |
| Outliner / Details | Scene tree dock / Inspector | New layout and behaviour |
| Content Browser | FileSystem and Import docks | Thumbnail grid, filters, metadata |
| C++ | GDExtension, `godot-cpp` | Project templates, build pipeline, code editor |
| Blueprint | `GraphEdit` only (VisualScript was removed in 4.0) | Editor and runtime. Evaluate **Orchestrator** (Apache-2.0) |
| Material editor | Visual shaders | New UI, preview, instances |
| Terrain | None built in | Evaluate **Terrain3D** (MIT) |
| Behavior trees | None built in | Evaluate **LimboAI** (MIT) |
| Animation / Sequencer | AnimationPlayer, AnimationTree | New timeline and graph UI |
| VFX | GPU and CPU particles | Emitter-stack editor |
| Modeling | CSG only | New mesh editing tool |
| Physics, audio, navigation, profiler | Present | Workflow and UI |
| FBX import | `modules/fbx` | UI only |

Before adopting a third-party project, check its license, Godot 4.8 compatibility, Android ARM64 support and size. Record the decision.

---

## 5. Build system (GitHub Actions)

### Workflows

| File | Trigger | Job |
|---|---|---|
| `lsg-checks.yml` | every PR | Formatting, static checks, docs check |
| `lsg-android-editor.yml` | PR, push to `main`, manual | ARM64 editor APK |
| `lsg-host-tests.yml` | engine code changes | Linux build with `tests=yes`, run unit tests (test-only, never released) |
| `lsg-cpp-project.yml` | manual (Phase 6) | Compile a user's C++ game code to an ARM64 `.so` |
| `lsg-release.yml` | version tag | Signed release APK on GitHub Releases |

### Requirements

- Pin action versions, NDK, Java and SCons for reproducible builds.
- Cache SCons and Gradle. Reuse `.github/actions/godot-cache-*` where possible.
- Cancel outdated runs on the same branch.
- On failure, write the **first real error** (file, line, message) to the job summary so I can read it on a phone, and upload the full log.
- Name the APK with version and short commit hash. Publish its SHA-256.
- Keep artifact retention short (3–7 days). Private repositories have small storage quotas.
- For faster iteration builds, disable link-time optimisation. Use production flags for releases.

### Signing

- **Debug:** use one fixed debug keystore for every run. If the signature changes, my phone cannot update the app.
- **Release:** I create the keystore (I can use `keytool` in Termux). Read it only from GitHub Secrets, using `GODOT_ANDROID_SIGN_KEYSTORE`, `GODOT_ANDROID_KEYSTORE_ALIAS` and `GODOT_ANDROID_SIGN_PASSWORD`. Give me phone-friendly steps.
- The release job must fail if the release key is missing. Upstream Gradle falls back to debug signing, which is not acceptable for releases.

### UI screenshots without a device

Where practical, run the test-only Linux editor under a virtual display in CI at phone and tablet resolutions, capture screenshots and upload them. This catches broken layouts early. It does not replace testing on my phone.

---

## 6. Product identity and terminology

Replace the Godot name, logo, icon, splash, project manager, default theme, about screen, links and engine update notices with LSG ENGINE equivalents.

Change the display name carefully: `short_name` in `version.py` affects data and config paths, so audit before changing it.

| User sees | Internally (keep) |
|---|---|
| Level | Scene |
| Actor | Node3D |
| Component | Child node |
| World Outliner | Scene tree dock |
| Details | Inspector |
| Content Browser | FileSystem dock |
| Output Log | Editor log |
| Blueprint | LSG script resource + graph |

---

## 7. Design system

Dark, dense, professional. Own icons or an openly licensed set. Font: Inter or Noto (OFL).

### Colour tokens

| Token | Value |
|---|---|
| `bg-0` app and graph background | `#0E0F11` |
| `bg-1` panel | `#17181B` |
| `bg-2` header and toolbar | `#212327` |
| `bg-3` control and hover | `#2C2F35` |
| `input` | `#0A0B0C` |
| `border` | `#35383F` |
| `text` / `text-muted` | `#E4E6EA` / `#979BA3` |
| `accent` (LSG teal) | `#14B8A6` |
| `selected-row` | `#134E48` |
| `warning` / `error` / `success` | `#F5A524` / `#E5484D` / `#46A758` |
| Axis X / Y / Z | `#E5484D` / `#46A758` / `#3B82F6` |
| Viewport selection outline | `#FFB020` |
| Node headers: event / function / pure / flow | `#8B2C2C` / `#2A5C8A` / `#3E6B3A` / `#5B5F66` |
| Pins: exec / bool / float | `#FFFFFF` / `#B23A3A` / `#84CC16` |
| Pins: vector / transform / object / string | `#EAB308` / `#F97316` / `#38BDF8` / `#E879F9` |

### Sizing

- 4 dp spacing grid. Corner radius 4 dp.
- Text: 12 sp body, 11 sp secondary, 13 sp headers. Respect system font scaling without clipping.
- Icons 18–20 dp. Visual rows may be 28–32 dp, but touch targets are at least 40 dp (48 dp for primary actions).
- Transitions 150 ms or less. No decorative animation.
- All colours and sizes come from one theme source. No hard-coded values in panels.

---

## 8. Editor layouts and input

The reference images come from large desktop monitors. **Do not shrink that layout onto a phone.** Build two layouts from the same panels.

### Expanded layout (tablet, large screen, external monitor)

```
+--------------------------------------------------------------+
| Logo  File Edit Window Tools Build Select Actor Help         |
| [Level tab]                                                  |
+--------------------------------------------------------------+
| Save Browse | Mode | +Add Blueprint Cinematic | Play Stop    |
+------------------------------------------+-------------------+
| viewport toolbar                         | World Outliner    |
|                                          |   (about 40%)     |
|              3D VIEWPORT                 +-------------------+
|           (about 73% width)              | Details           |
|                                          |   (about 60%)     |
+------------------------------------------+-------------------+
| Content Drawer | Output Log | Cmd ______        status       |
+--------------------------------------------------------------+
```

### Compact layout (landscape phone)

```
+--------------------------------------------------------------+
| Menu  Save  Mode  +Add  Blueprint      Play Stop     Panels  |
+----+------------------------------------------+--------------+
| T  |  floating, collapsible viewport tools    | Outliner |   |
| o  |                                          | Details  |   |
| o  |              3D VIEWPORT                 | (tabbed      |
| l  |                                          |  drawer)     |
+----+------------------------------------------+--------------+
| Content | Log | Console  (pull-up drawer)          status    |
+--------------------------------------------------------------+
```

- Use compact layout when width is under 960 dp or height is under 480 dp.
- Panels are resizable, dockable, collapsible and tabbable. Layout is saved per project.
- Presets: Level Design, Blueprint, Material, Animation, Landscape, Cinematic.
- "Maximise viewport" and "Reset layout" are always reachable.
- Respect cutouts, rounded corners and gesture-navigation insets. Use immersive mode.

### Touch controls

| Action | Viewport | Node graph |
|---|---|---|
| Tap | Select | Select |
| One-finger drag | Orbit (or drag gizmo) | Pan empty space / move node |
| Two-finger drag | Pan | Pan |
| Pinch | Dolly | Zoom |
| Long press | Context menu | Node search / context menu |
| Pin to pin | — | Drag, or tap one pin then the other |

Also provide: fly mode with a virtual stick, a multi-select toggle, box select, on-screen Undo/Redo, and a magnified preview while dragging small targets.

### Mouse and keyboard

Right-drag + WASD fly, Alt + left-drag orbit, `F` focus, `W/E/R` move/rotate/scale, `Ctrl+Z/Y`, `Ctrl+S`, `Ctrl+D`, `Delete`.

---

## 9. Reference images and screen specifications

If you cannot see an image, say so and follow the written specification. Do not invent what you cannot see.

Screenshots are for reference only and are never packaged in the APK. They show another company's interface, so **ask me before committing them to a public repository**. If approved, store them in `Docs/UI/Reference_Images/`.

| ID | File | Screen |
|---|---|---|
| REF-01 | `541783.jpg` | Main editor, numbered regions, gizmo, multi-selection |
| REF-02 | `541782.jpg` | Main editor, numbered regions, component tree |
| REF-03 | `541780.jpg` | Modeling mode |
| REF-04 | `541781.jpg` | Blueprint editor |
| REF-05 | `541779.jpg` | Material editor |
| REF-06 | `541777.jpg` | Animation graph editor |
| REF-07 | `541776.jpg` | Behavior Tree editor |
| REF-08 | `541778.jpg` | Particle / VFX editor |
| REF-09 | `541774.jpg` | Landscape mode |
| REF-10 | `541775.jpg` | Cinematic sequencer |

### REF-01 / REF-02: Main editor

1. Menu bar with a level tab below it; project name at the right.
2. Main toolbar: Save, Browse, Mode selector, quick Add, Blueprints, Cinematics, Play / step / Stop / eject, platform and build menu.
3. Viewport toolbar: select, move, rotate, scale, world/local, surface snap, grid snap, angle snap, scale snap, projection, view mode (Lit etc.), show flags, camera speed, maximise.
4. Viewport with transform gizmo and axis indicator.
5. Outliner: search, filter, new folder, settings; columns for visibility, lock, name, type; footer "N actors (M selected)".
6. Details: actor name, Add Component, component tree, search, category chips (General, Actor, LOD, Misc, Physics, Rendering, Streaming, All), collapsible sections (Transform with colour-coded XYZ and mobility, Static Mesh with thumbnail, Materials with preview, Physics).
7. Content Drawer button.
8. Status bar: Output Log, command input, background tasks, unsaved count, source-control state.

### REF-03: Modeling mode

- Vertical category rail: Create, Select, Transform, Deform, Model, Mesh, Bake, UVs, Attributes, Misc.
- Tool panel with presets and grouped actions:
  - Faces: Extrude, Offset, Push/Pull, Inset, Outset, Bevel, Delete, Merge, Cut, Recalculate Normals, Flip, Retriangulate, Disconnect, Duplicate.
  - Edges and shape: Insert Edge Loop, Insert Edge, Weld, Straighten, Fill Hole, Bridge, Simplify.
  - UVs: planar projection. Selection: invert, select all, vertex/edge/face filters.
- Highlighted selection edges, floating mini toolbar, bottom-centre **Accept / Cancel** bar.

### REF-04: Blueprint editor

- Toolbar: Save, Browse, Compile with status, Find, Hide Unrelated, Class Settings, Class Defaults, Simulate, Play, debug-object selector.
- Left: Components tree; "My Blueprint" (graphs, functions, macros, variables, each with Add).
- Centre: tabs for Viewport, Construction Script, Event Graph; breadcrumb; back/forward; zoom level; grid; large faint watermark.
- Nodes: coloured headers, white execution wires, typed data wires, inline default values, dropdowns, reroute points.
- Right: Details.

### REF-05: Material editor

- Toolbar: Save, Apply, Search, Home, Live Update, Clean Graph, Preview State, Hide Unrelated, Stats.
- Left: 3D preview (sphere) above Details / Parameters.
- Centre: material graph with titled comment boxes, parameter, texture-coordinate and maths nodes. Collapsible palette at right.

### REF-06: Animation graph

- Multiple asset tabs. Skeletal preview with playback controls. Variable list.
- Centre graph: pose blending, layered blend per bone, cached poses, comment frames.
- Compiler results below. Details and animation asset list at right.

### REF-07: Behavior Tree

- Toolbar: Save, New Blackboard, New Task; switch between **Behavior Tree** and **Blackboard**.
- Top-down tree: Root, Selector, Sequence, decorators attached to nodes, coloured task nodes.
- Right: Details and typed Blackboard keys.

### REF-08: Particle / VFX

- Preview viewport at left, user parameters below.
- Centre: system overview with emitter stacks (Emitter Spawn, Emitter Update, Particle Spawn, Particle Update, Render), each module with an enable checkbox.
- Bottom timeline with emitter bars and transport controls. Details with category chips at right.

### REF-09: Landscape

- Tabs: Manage, Sculpt, Paint.
- Tool grid: Sculpt, Erase, Smooth, Flatten, Ramp, Erosion, Noise, Visibility, Select, Copy.
- Brush type, falloff, strength, size; edit layers; paint layers. Outliner and Details stay at right.

### REF-10: Sequencer

- Viewport with camera preview inset. Sequencer docked at bottom beside Content Browser.
- Track list with Add Track and search; Camera Cuts track with thumbnails; actor tracks; ruler, playhead, range markers, keyframing, snapping, FPS, transport.

---

## 10. Feature specifications

For each feature: design document first, then a working vertical slice, then breadth.

### 10.1 Level editor

- Perspective and orthographic views, camera navigation, single and multi-selection.
- Move, rotate, scale; local and world space; grid, rotation and scale snapping.
- Duplicate, group, parent, hide, lock; full undo and redo.
- Drag assets into the level; save, load, multiple open levels, level templates, World Settings.

**Accept when:** on my phone I can create a level, place and transform 10 objects, undo, save, close the app, reopen it and find everything unchanged.

### 10.2 World Outliner and Details

- Hierarchy, search, filter, rename, folders, drag to reparent, multi-select, visibility, lock, context menu.
- Transform, mesh, material, light, collision, physics, component, rendering and custom properties.
- Multi-selection editing shows "Multiple values" and applies safely.

**Accept when:** every edit updates the viewport immediately and can be undone.

### 10.3 Content Browser and assets

- Folders, thumbnails, search, filters, import, export, rename, duplicate, delete, drag-and-drop, previews, metadata, import settings, dependency view.
- Formats: GLTF/GLB, OBJ, FBX, PNG, JPG, HDR, WAV, OGG, MP3, plus animation and texture formats the engine supports.
- Moving or renaming must not break references. Deleting a used asset shows who uses it.
- Thumbnails are generated in the background with a memory limit.

**Accept when:** a textured GLB imported from phone storage appears with a thumbnail and can be dragged into a level.

### 10.4 C++ programming

**Route A (required):** C++ is compiled by GitHub Actions into an ARM64 GDExtension `.so`, imported into LSG ENGINE and loaded.

**Route B (research spike only):** an on-device clang/lld toolchain packaged with the APK. Measure size, speed, memory and Android policy risk, then give me a written recommendation. Do not promise it or build on it before the spike succeeds.

Provide:

- Native project setup, class wizard, header/source templates, inheritance, components.
- A documented LSG C++ API on top of `godot-cpp`.
- Reflection and annotations (for example `LSG_CLASS`, `LSG_PROPERTY`, `LSG_FUNCTION`) with a header tool that generates the bindings.
- Events and delegates, code editor with navigation and search, build status, errors linked to file and line, runtime logging and crash reports.
- Clear handling of version mismatch and failed library loading. State whether a restart is needed after a rebuild.

**Accept when:** I edit a class on my phone, push it, receive a compiled library, load it, see its new property in Details, and see it run.

### 10.5 Blueprint visual scripting (highest priority feature)

- Implement as a real native script language (`modules/lsg_blueprint`), attachable to actors and saved as a resource.
- Evaluate Orchestrator as a base before writing a new one.
- Editor: event, function, variable and custom nodes; execution and typed data pins; wires; node search filtered by pin type; create, delete, duplicate, group, comment; zoom, pan, navigation; context menus; variable, function and event managers; compile errors shown on the node; breakpoints and wire highlighting.
- Runtime: variables, functions, events, custom events, branches, loops, conditions, maths, object and component references, timers, input, collision, physics and animation events, communication between objects, inheritance.
- C++ integration: C++ functions and properties exposed to Blueprint; Blueprint calls C++; C++ raises Blueprint events; Blueprints can inherit C++ classes.

**Accept when:** the graph in REF-04 works in Play mode on my phone (one input spawns an object and stores it; another checks it is valid and destroys it), with an on-screen button replacing the keyboard key.

### 10.6 Removing GDScript

Do this only after C++ and Blueprint work.

1. Audit every dependency: engine modules, editor tools, plugins, templates, examples, documentation, third-party code.
2. Design replacements and migrate them.
3. Add a CI canary build with `module_gdscript_enabled=no`.
4. Remove or isolate GDScript only when the canary passes all tests.

**Final state:** a user never needs GDScript.

### 10.7 Material editor

- PBR outputs: base colour, roughness, metallic, specular, normal, emission, opacity.
- Texture, colour, maths and UV nodes; live preview; save; material instances with exposed parameters.
- Show compile errors and a simple cost estimate.

**Accept when:** the tiling, offset and rotation setup in REF-05 works on a preview sphere and in a level.

### 10.8 Lighting and rendering

- PBR; directional, point and spot lights; environment light; shadows; reflections; ambient occlusion; HDR and tone mapping; sky and atmosphere; fog; bloom; colour grading; post-processing.
- Quality presets: Low, Medium, High. Detect device capability and fall back safely.
- List in `ANDROID_COMPATIBILITY.md` which effects each renderer supports. Never show a setting that silently does nothing.

### 10.9 Landscape and foliage

- Create, raise, lower, smooth, flatten; multiple painted layers; heightmap import/export; terrain materials; foliage painting with instancing.
- Chunking, level of detail and streaming suitable for mobile.

**Accept when:** I can sculpt a valley, paint two layers, scatter foliage, save and walk through it in Play mode within the performance budget.

### 10.10 Animation

- Timeline, keyframes, tracks, skeletal import and preview, blending, state machines, anim graph, animation events, character workflows.

### 10.11 Behavior Trees

- Root, Selector, Sequence, Decorator, Task, Blackboard, conditions, events, live debug highlighting, runtime execution with navigation.

**Accept when:** an enemy patrols, detects line of sight, chases the player and returns to patrol.

### 10.12 Particles and VFX

- Emitters, spawn control, lifetime, velocity, acceleration, colour and size over lifetime, collision, trails, GPU particles with CPU fallback, preview, timeline.

**Accept when:** a flamethrower-style effect like REF-08 runs smoothly on my phone.

### 10.13 Cinematic sequencer

- Camera, transform, animation, event and audio tracks; keyframes; playback; preview; camera cuts; cutscene triggering from Blueprint and C++.

### 10.14 Physics

- Rigid, static and character bodies; shapes; layers and masks; raycasts; physics materials; gravity; triggers; joints; debug drawing.
- Compare Godot Physics and Jolt on device and record the default.

### 10.15 Audio

- Import, preview, 2D and 3D sound, buses, volume, effects, reverb, attenuation, audio events.

### 10.16 Play, debug and profile

- Play, pause, stop, restart, preview; log with errors and warnings; console.
- FPS, frame time, memory, rendering and physics statistics; debug drawing.
- A crashing game must not corrupt the project or lose unsaved editor work.
- Basic Play, Stop and error log are needed early (Phase 3), not only in the profiling phase.

---

## 11. Android requirements and performance

- APK for ARM64. Landscape-first. Touch, keyboard and mouse.
- Projects stored in user-visible storage so uninstalling does not destroy them. Zip import and export.
- Autosave and crash recovery. Survive app switching, low-memory kills and interrupted saves.
- Request only necessary permissions and explain them.
- Battery-aware: stop continuous viewport redraw when idle; limit background work; reduce quality on thermal pressure.
- Desktop, Windows, macOS, Linux, iOS and web **releases** are out of scope. Do not delete their source in early phases; just do not build them.

**Performance budgets** (measure the baseline in Phase 0 on my device, then track each release)

| Metric | Initial target |
|---|---|
| Editor viewport, simple level | 30 FPS or more |
| UI response to touch | under 100 ms |
| APK size | record baseline; explain any growth over 10% |
| Idle memory | no more than 15% above baseline without a decision record |
| Idle CPU/GPU | near zero redraw when nothing changes |

---

## 12. Roadmap

Each phase ends with a green CI run, an APK, updated documents and my device check.

| Phase | Goal | Exit criteria |
|---|---|---|
| 0A | Baseline build | Unmodified editor APK installs and opens a project |
| 0B | Source audit and architecture | Module map, GDScript dependency report, risks, plan |
| 1 | Identity | `com.lsg.engine`, name, icon, splash, licenses screen |
| 2 | Design system and editor shell | Theme, both layouts, docking, resizing |
| 3 | Core panels and level editing | Viewport, Outliner, Details, gizmos, basic Play/Stop/log |
| 4 | Content Browser and assets | Acceptance test 10.3 |
| 5 | C++ (Route A) | Acceptance test 10.4 |
| 5R | On-device compiler spike | Written go / no-go decision |
| 6 | Blueprint core | Editor and runtime vertical slice |
| 7 | Blueprint complete + C++ bridge | Acceptance test 10.5 |
| 8 | GDScript retirement | Canary passes; templates migrated |
| 9 | Materials and rendering | Acceptance test 10.7, presets |
| 10 | Landscape and foliage | Acceptance test 10.9 |
| 11 | Animation | Timeline, graph, state machine |
| 12 | AI and Behavior Trees | Acceptance test 10.11 |
| 13 | VFX | Acceptance test 10.12 |
| 14 | Physics and audio tools | All listed tools verified |
| 15 | Sequencer | Playable cutscene |
| 16 | Modeling mode | Extrude, inset, bevel, loop cut with undo and export |
| 17 | Debugging and profiling | Full diagnostics |
| 18 | Optimisation and compatibility | Budgets met on tested devices |
| 19 | Release | Regression pass, signed APK, user documentation |

Optimisation happens in every phase; Phase 18 is the final pass. You may split or reorder phases when the audit shows dependencies, but record why.

---

## 13. Documentation

**Root:** `AGENTS.md`, `PROJECT_STATE.md`, `MASTER_PLAN.md`, `ROADMAP.md`, `ARCHITECTURE.md`, `TECH_STACK.md`, `BUILD_GUIDE.md`, `DEVELOPMENT_RULES.md`, `CONTRIBUTING.md`, `CHANGELOG.md`, `KNOWN_ISSUES.md`, `TESTING_STRATEGY.md`, `ANDROID_COMPATIBILITY.md`, `FEATURE_STATUS.md`

**`Docs/`:** `Architecture/`, `Roadmap/`, `UI/`, `Rendering/`, `Blueprint/`, `Cpp/`, `Android/`, `Build/`, `Testing/`, `Performance/`, `Decisions/`

**UI documents:** `Docs/UI/UI_REFERENCE.md`, `EDITOR_LAYOUT.md`, `DESIGN_SYSTEM.md`, `PANEL_SPECIFICATIONS.md`, `SCREEN_REFERENCE_MAPPING.md`

Every major feature document contains:

1. Design
2. Technical architecture
3. Implementation plan
4. Dependencies
5. Testing strategy
6. Acceptance criteria
7. Completion status

Create short skeletons early. Write the full design when its phase starts. Documents must describe the real code; fix or delete stale text.

`AGENTS.md` stays short: rules, commands, repository map and links. `PROJECT_STATE.md` holds: current phase, last green commit and CI link, done, in progress, blocked, next three tasks, waiting on owner.

---

## 14. Testing

- Unit tests for serialisation, Blueprint execution, bindings, asset references and undo/redo.
- Regression test for every fixed bug where possible.
- Save/load round-trip tests for every new resource type, with a version number and migration path.
- For each batch give me a **phone test checklist**: numbered steps, expected result, under 10 minutes.
- If a test cannot run in your environment, say so. Never report it as passed.

---

## 15. Security

- Imported projects may contain native libraries that run code. Warn before loading a `.so` from an untrusted project.
- Do not add analytics, network calls or auto-downloaded code without my approval.
- Give workflows the minimum GitHub permissions.

---

## 16. When things go wrong

- Build failure: fix the root cause. Do not disable a test or feature just to turn CI green.
- After two failed attempts at the same error, write down what you tried and propose a different approach.
- If a requirement is impossible or too costly on Android, say so plainly, give options and a recommendation, and record the decision. Do not silently reduce scope.

---

## 17. Change control

- Do not remove existing functionality without listing what depends on it and how it is replaced.
- Do not upgrade the Godot base version in the middle of a phase.
- Large deletions, license-affecting dependencies and data-format breaks need my approval.

---

## 18. Session report format

Keep it short and readable on a phone.

```
BATCH: <name>
RESULT: success / failed / pending
CI: <link>
APK: <artifact link and name>
DONE: <short list with status labels>
NOT DONE: <short list and why>
RISKS OR ISSUES: <short list>
TEST ON PHONE: <numbered steps and expected results>
NEXT: <one batch>
I NEED FROM YOU: <only if required>
```

---

## 19. Final objective

LSG ENGINE is a lightweight, professional, Unreal-inspired Android game engine, deeply modified from Godot. It provides:

- A completely redesigned editor with no visible Godot branding.
- Professional 3D level editing on a phone or tablet.
- C++ programming and Blueprint visual scripting that work together.
- Material, landscape, animation, Behavior Tree, VFX, sequencer and modeling tools.
- Practical physics, audio, debugging and profiling.
- Reliable APK builds through GitHub Actions, with no PC required.

It must remain far smaller and lighter than Unreal Engine. When features compete with stability, size or performance, choose a working, stable, smaller feature.

**Start now with section 2 only.**

---

### Message to use in every later session

```
Read AGENTS.md, PROJECT_STATE.md and Docs/MASTER_PROMPT.md.
Check the last CI result, then do the next batch.
My phone test result: <write here>
```
