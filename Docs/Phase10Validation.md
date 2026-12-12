# Phase 10 validation

Implementation branch: `feature/phase-10-docking`. CI and physical-device execution
are pending. No Phase 11 editor shell, real Outliner/Details editing or asset
browser is included: the five panels are docking acceptance content.

The default demo uses the tablet arrangement to expose all three acceptance tabs
on a landscape phone. Window → Phone preset uses collapsed edge tabs; Window →
Tablet preset restores the split arrangement. Defaults are registered separately
for Level and Asset modes; nomad factories share the workspace registry.

## Automated verification

Build only on GitHub Actions. `SlateDocking.*` cases are registered manually in
Core/Tests/CMakeLists.txt and included by the existing `Slate*` sanitizer filter.
They cover tab docking in every direction, routed splitter/window resizing and
floating-window input occlusion, the Outliner-bottom/Details-floating
restart round-trip, corrupt/oversize/deep/unknown/duplicate JSON rejection without
mutation, atomic files, close/reopen/empty-tree normalization, presets, cancellation,
edge swipes, drawers, Window/context menus, modal focus/command isolation, toast
bounds/expiry and floating-window clamping on smaller viewports.

The Android adapter exposes `lsg.renderer=docking` and a JSON snapshot through
`nativeGallerySnapshot()` containing layout, actual physical tab/content rectangles,
presented-frame count, native workspace generation and RHI error count. Restart
acceptance requires a changed generation and fresh presented frames. Device tests must use the exact green CI
debug/test APKs and real MotionEvent injection; model-only round-trips do not satisfy
physical acceptance.

`SlateGpu.DockingWorkspaceRendersFloatingOcclusionAndRestoredGeometryOnBothBackends`
renders the restored workspace through both RHIs, checks floating body/header
pixels and compares images with mean channel error below 1/255 and fewer than 1%
channels above 16/255. CI exports `SlateDockingVulkan.ppm`/`SlateDockingGles.ppm`.

Run the matching installed test APK with instrumentation class
`com.lsg.engine.Phase10DockingDeviceTest`. It writes `phase10-acceptance/Docking.txt`,
`DockedAndFloating.png` and a copy of `EditorLayout.json` below app-private files.
The test preserves any existing layout and restores it after closing its scenario.

## Physical acceptance

1. Open GALLERY, then DOCKING (or launch with string extra `lsg.renderer=docking`).
2. Drag Outliner by the left part of its header onto the lower edge of Viewport.
   The dock hint highlights the destination; Outliner appears below Viewport.
3. Drag Details into the top workspace margin, outside a dock area, or choose
   its `...` menu → Float window. Move and resize the floating window.
   Moving over the center of a dock area preserves floating placement; dropping
   near a dock edge docks it. Short menus scroll by touch or mouse wheel.
4. Stop and restart the activity/process. Verify Outliner remains below Viewport,
   Details remains floating and its rectangle/order matches `EditorLayout.json`.
5. Close/reopen a tab from Window; use tab `...` actions to collapse left/right
   and open panels by edge swipe. Open/close Content Drawer.
6. Exercise both presets, resume/surface recreation and a smaller viewport. Check
   visible compositor text, retained layout, fresh frames and zero RHI errors.

`EditorLayout.json` lives in app-private files. Saving uses Core's flushed adjacent
temporary file + rename; invalid restores keep the valid default/current layout.
Factories are evaluated once per workspace; close preserves widget state until
workspace destruction. Layout is game-thread state and persisted after pointer
capture ends. Floating bounds are stored in logical units and clamped for display.

## Outstanding evidence

- Exact pushed-commit Host tests and Android APK workflows.
- Host/sanitizer/Android unit counts and device-test APK compilation.
- Exact APK hashes and physical-phone drag/float/restart/compositor/lifecycle results.
- Tablet and physical mouse checks require hardware; preset host tests do not certify it.
