# Architecture map

| Boundary | Source | Decision |
| --- | --- | --- |
| Android host | `platform/android/java/editor/src/main/java/org/godotengine/editor/BaseGodotEditor.kt` and the Android flavor `GodotEditor.kt` | Keep lifecycle and platform integration here. Use flavor resources for launcher branding. |
| Shared editor | `editor/editor_node.cpp` creates EditorMainScreen, EditorDockManager, SceneTreeDock, FileSystemDock and InspectorDock | Reuse the existing selection, editing and undo paths. Change dock placement through `editor/docks/editor_dock_manager.cpp`. |
| Appearance | `editor/themes/editor_theme_manager.cpp` | Scope future theme defaults to the editor. Avoid global game control changes. |
| Rendering | `main/main.cpp` selects defaults. `platform/android/display_server_android.cpp` checks Vulkan and OpenGL availability. | Mobile uses the rendering device when compiled in. Project Manager prefers Compatibility when available without overrides. Keep GLES fallback for unsupported devices. |
| Game export | `platform/android/export/export_plugin.cpp` and `platform/android/java/app/` | Validate game templates independently of the editor APK. |

## GDScript transition

`modules/gdscript/register_types.cpp` registers ScriptServer language support, resource loading and saving, and editor integration. `editor/editor_node.cpp` and `editor/project_manager/project_manager.cpp` contain conditional scripting paths. Of 721 tracked `.gd` files, 716 are in the module and five in Android instrumented assets, including plugin signal and file access tests.

After replacements work, hide new GDScript template choices behind an editor preference first. Keep existing projects, generic script editing and tool scripts working. Before disabling the module, test exports, plugins, project reopening and Android instrumentation with equivalent fixtures.

## C++ and Blueprint proposals

Use `core/extension/gdextension_manager.cpp` as the loading boundary for a sample Node built with matching bindings in CI. Package the ARM64 library and `.gdextension` descriptor with a test project. Verify class creation in both editor and exported game before promising phone compilation. A built-in gameplay module would require rebuilding the engine for each sample change.

Use `scene/gui/graph_edit.h` and `scene/gui/graph_node.h` for authoring. Persist stable node IDs, typed ports, edges and a schema version in a Resource. Validate links and execution cycles on load. Compile validated graphs into bounded C++ operations independent of editor controls. Test save/reload, undo, invalid edges, execution limits and an exported event-driven scene. Avoid generated GDScript because it would tie runtime execution to the language slated for transition.
