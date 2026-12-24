# UI Specification

## Principles

Phone-first, landscape, touch-first, compact but readable. The editor uses a near-black workspace, dark-grey headers, blue selection, compact labeled icons, tabs, and dockable/resizable panels. This specification describes planned UI; it is not evidence of an implemented interface.

## Touch and layout

- Minimum 48dp hit targets, safe-area awareness, and a UI scale slider.
- One finger looks in the viewport; two fingers pan; pinch zooms. Long press is the right-click equivalent.
- Provide a virtual fly joystick. Side panels collapse into slide-in drawers; any panel can open full-screen.
- Tabs and panel layout should be saveable/restorable when the docking system exists.

## Level Editor zones

1. Menu bar: File, Edit, Window, Tools, Build, Select, Actor, Help; map tab below.
2. Main toolbar: Save, Browse, Mode, Quick Add, Blueprint, Cinematics, Play/Step/Stop/Eject, Platforms, Settings.
3. Viewport toolbar: selection/transform, world/local, snapping, camera speed, Perspective/Ortho, Lit/Unlit/Wireframe, Show.
4. 3D viewport: gizmo, axis indicator, actor/light billboards, camera preview inset.
5. Outliner: search, folders, visibility, Label and Type columns, actor count.
6. Details: actor name, Add Component, component tree, search/filter, Transform, Mobility, Mesh, Materials, Physics, Rendering.
7. Content Drawer button.
8. Bottom bar: Output Log, command console, unsaved count, source-control status.

Unimplemented controls must be disabled and labeled “Not implemented”; never imply they work.

## Other editor tabs

- **Blueprint:** Components, My Blueprint/Graphs/Functions/Macros/Variables, Compile, Find, Class Settings/Defaults, Play, Viewport, Construction Script, Event Graph, Details, compiler results.
- **Material:** preview sphere, Details/Parameters, node graph/comments, Apply, Stats, Palette.
- **Modeling:** category rail, tool options, Accept/Cancel.
- **Landscape:** Manage/Sculpt/Paint, tool grid, brush settings, layers.
- **Particles:** preview, emitter cards, timeline, properties, parameters.
- **Animation:** skeletal preview, AnimGraph, variables, asset list.
- **Behavior Tree:** tree graph, Blackboard, Details.
- **Sequencer:** tracks, timeline, camera cuts, keyframes, playback.

## Accessibility and performance

Use clear labels, adequate contrast, predictable back/cancel behavior, and avoid precision-only controls. Keep UI responsive under the 60 FPS and 1.5 GB app-memory goals; account for thermal throttling and scalability settings.
