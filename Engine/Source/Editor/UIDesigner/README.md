# UI Designer

`LSGUIDesigner` is a standalone Phase 34 editor on `LSGGameUI`, using the existing
LSlate theme, renderer and IME bridge. It runs on the game thread. Android opens it
by default; explicit `lsg.renderer=designer` selects it, and the debug shell retains
the cube, gallery, shader and input screens.

Use the searchable-in-future, scrollable palette to add any of the fourteen widget
types to the selected container. Select hierarchy rows or tap the canvas. Canvas
children can be dragged and resized from their lower-right corner. Properties
include name/text, parent, anchor preset, offsets, font/value, visibility/enabled,
grid cell, bindings, actions, translations, image resource and list items. Parent
changes reject cycles/invalid leaf parents. Duplicate/delete operate on subtrees;
document-local undo/redo retains sixteen edits, and a full drag is one edit.

Save/Open uses `files/ui/Designer.lui.json` on Android. Saving is explicit; opening a
saved document or choosing another template replaces current edits, which remain
available in local Undo. No asset registry or project browser is required.

Preview enables real widget input and local actions. Main Menu Play/Settings update
the status; HUD Action reduces Health and changes Score. These are preview actions.
Resolution choices include landscape, portrait, ultrawide phone and tablet sizes.
Properties can simulate safe insets, change the preview locale and author/play/
pause/scrub numeric/position animation keys. Narrow layouts use Designer/Widgets/
Properties pane buttons; wider ones show three panes. This is a fixed layout.

The Coming Soon menu is sourced from `PlannedTools()` and disables commands for
docking (10), global editor/history (11), assets/browser (13/14), graph scripting
(21/22), PIE (23), packaging (36) and editor localization/accessibility (38).
The Graph tab displays the matching phase notice. Local property undo, game text
translations, preview and JSON persistence work without those future systems.

Host tests and ASan/LSan cover the model, player and editor. GPU tests render Main
Menu, HUD and editor through both Vulkan and GLES, compare pixels and upload images.
The Android instrumentation suite checks real touch, save/reopen, preview actions,
compositor pixels and surface recreation. See `Docs/Phase34Validation.md`.
