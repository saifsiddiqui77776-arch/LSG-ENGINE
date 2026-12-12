# Phase 10 validation

Implementation branch: `feature/phase-10-docking`, draft PR #20. Host and Android
verification pass for `3b47326677117d179248a5f6b090749227a4ad91`; the core physical
drag/float/restart/lifecycle case passes on RMX3785 / Android 15. The user accepted
Phase 10 as complete on 2026-12-12. Manual right-edge swipe and the remaining
physical matrix below remain follow-ups; acceptance does not establish a fix or
additional passing results. PR #20 remains draft/unmerged.
No Phase 11 editor shell, real Outliner/Details editing or asset
browser is included: the five panels are docking acceptance content.

The default demo uses the tablet arrangement to expose all three acceptance tabs
on a landscape phone. Window → Phone preset uses collapsed edge tabs; Window →
Tablet preset restores the split arrangement. Defaults are registered separately
for Level and Asset modes; nomad factories share the workspace registry.

## Automated verification

Exact implementation Host workflow [48967590436](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48967590436)
succeeds: 1,026 main cases pass with one Lavapipe ASTC capability skip, two separate
stress cases and three offscreen overlay cases pass. ASan/LSan passes 155 cases,
including all 18 docking cases; no sanitizer errors/leaks are reported. Release
benchmarks and shared-shader validation also pass. Docking backend readback has
mean channel error 0/255 and zero channels above the 16/255 threshold.

Matching [Android workflow 48967590430](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48967590430)
succeeds: 37 unit cases, zero failures/errors/skips; debug, device-test and signed
release APK builds pass. Downloaded ZIP digests match GitHub's artifact metadata:

| Artifact | ZIP SHA-256 | Extracted APK SHA-256 |
| --- | --- | --- |
| Debug | `167707577f2c3ee722cb72fe10fc74ad608392ef818cb9ac2884aed98634845f` | `a587ed06795614f4542b3a23e24079fac5231f1bec84eaa42287de6af894af2b` |
| Device test | `e8817b5be49b35c9bc99200dc402f06df94e0bd964aab686cd4b76d221f1aeb5` | `400fb0727a1a32d0a031236bcf646786a219445acc1ba381d83901ed1fb108dc` |

The matching APKs are staged locally under
`/data/user/0/ai.antigem/files/usr/tmp/opencode/phase10-3b47326-apks/`.
Both APKs were installed through user-authorized Shizuku in this chat on
2026-12-12. Independently hashed installed APKs match the extracted hashes above.

The CI image below was exported from `9f5b0bd`, whose workspace renderer is
unchanged in `3b47326`; the latter adds a native generation assertion to restart
instrumentation. Both commits pass the same docking GPU comparison.

![Restored workspace on GLES](Evidence/Phase10DockingGles.png)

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

## Physical results (2026-12-12)

- RMX3785 / Android 15; matching green CI debug/test APKs, Shizuku shell uid=2000.
- `Phase10DockingDeviceTest`: `OK (1 test)`, 31.454 seconds. Actual MotionEvent
  injection docks Outliner below Viewport and floats Details. The atomic layout
  file is checked before recreation; workspace generation changes from 1 to 2
  and the same logical layout restores with fresh presented frames.
- All twenty pause/resume surface cycles retain the layout, present fresh frames
  and report zero RHI errors. Screenshot header contains 2,285 bright text pixels;
  exported compositor image was visually reviewed.
- Additional shell touch checks exercise Window menu, Phone/Tablet presets,
  left-edge swipe, right side-tab tap, Content Drawer open/close, and floating
  Details move/resize. A force-stop and cold launch change PID 5058 → 7791;
  persisted JSON remains identical and the docked/floating layout renders again.
- Right-edge swipes did **not** open Details in the manual attempts, including
  an attempt within the visible rail after accounting for the cutout inset.
  Tapping its right side tab works. The cause is not established; do not count
  this as a passing edge-swipe check or assume it is only an OEM limitation.
- Original reports/screenshots are in `/sdcard/Download/lsg-phase10-3b47326/`.
  App-private `Docking.txt`, `EditorLayout.json` and `DockedAndFloating.png` were
  exported and their SHA-256 hashes independently matched the originals.
  See `Docs/Evidence/Phase10-3b47326.txt` for exact hashes and scope.
- No implementation/test code changed during this verification. Existing staged
  documentation and the untracked UI reference folder were preserved.

## Outstanding evidence / follow-up

- Diagnose and resolve the manual right-edge swipe failure, then verify it on the phone.
- Physical smaller-viewport acceptance and the full manual tab/menu/modal matrix
  remain unrecorded; automated coverage does not certify those phone interactions.
- Tablet and physical mouse checks require hardware; preset host tests do not certify it.
