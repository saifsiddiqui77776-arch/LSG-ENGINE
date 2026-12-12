# Phase 8 validation — passed

Phase 8 acceptance is complete for implementation
`2b987431ee8a7ef538a249904ab8a43195de576d` on `feature/phase-8-lslate`.
PR #16 remains unmerged. Phase 9 has not started.

## Exact-commit CI

[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48872223761)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48872223570)
both succeed for the implementation above. Confirmed with `gh run list` and
downloaded artifacts; all builds ran on GitHub Actions.

- Host: **991 tests pass**, with one Vulkan ASTC capability skip on Lavapipe.
- Separate object stress process: **2 cases pass**.
- Real offscreen GLES bitmap/shape/clip rendering: **3 cases pass**.
- ASan/LSan: **123 cases pass**, including all **23 Slate cases**; no memory errors/leaks.
- Android unit XML: **37 cases pass**, zero failures/errors/skips, including API
  28/35 initialization timing and Unicode IME commit regressions.
- Debug, device-test and signed release APKs build; license and debug-only Vulkan
  validation packaging checks pass.

The expanded 5,000-row gallery runs 600 host CPU frames with p95 **0.123411 ms**
and maximum **0.163271 ms**, below the 16.667 ms CPU budget. Host timings are
separate from the phone measurements below.

## Phone acceptance

Tested on **RMX3785 / Android 15**, through Shizuku explicitly authorized by the
user in this session. Both installed APK hashes match the artifacts from the
same green implementation; ZIP digests also match GitHub artifact metadata.

`Phase8GalleryDeviceTest` reports **OK (1 test)** in **34.448 seconds**:

- Twelve actual touch swipes retain all **5,000 expanded tree rows** and advance
  the first row to **32**, reaching scroll offset **1024.4** logical pixels.
- All twelve swap-paced render-loop FPS samples are **60 or 61**; average
  **60.6667**, minimum **60**. Acceptance requires mean >=59 and no sample below 55.
- Only **7 row widgets** are alive and **7 total** are created throughout scrolling.
  Scrolling rebinds rows instead of constructing thousands of widgets.
- Pause/resume produces at least 90 fresh frames, preserves offset **1024.4**,
  and retains 7 live rows. Surface/layout recovery creates one additional row
  during the transition, for 8 total created after resume.
- The compositor screenshot contains actual white tree text pixels; it was
  independently opened for visual inspection. The left pane contains the widget
  examples and the right pane shows the scrolled tree.

Evidence, hashes and exact samples: [acceptance record](Evidence/Phase8-2b98743.txt).
Full original artifacts/reports remain at
`/sdcard/Download/lsg-phase8-2b98743-20261212-021657/`.
`Scroll.txt`, `Resume.txt` and `Gallery.png` were exported through base64 and
independently hashed against the unchanged app-private originals.

![Phone gallery after scrolling and resume](Evidence/Phase8Gallery.png)

## Coverage and scope

`SlateTests.cpp` is manually registered in the Core test target outside Core-only
builds. It covers ownership/cycles, two-pass panel layout, padding/alignment,
bound attributes/cache reuse, visibility, scroll clipping, preview/bubble routing,
capture/cancellation/detachment, focus/Tab/reveal, drag/drop, controls, UTF-8 edits
and IME snapshots, popup layers, mutable command callbacks, animations and virtual
views. The gallery test checks all 29 specified widget types and 5,000 visible rows.

The original bitmap/shape adapter presents Phase 8's UI core. Production RHI
batching, brushes, theme, font shaping, bidi/fallback and visual polish remain
Phase 9. Docking remains Phase 10. Phone FPS is based on the swap-paced native
loop counter; the screenshot separately proves compositor output.

Tap `GALLERY` in the debug shell or launch MainActivity with
`--es lsg.renderer gallery`. Drag either pane to scroll and the center divider
to resize; toolbar commands jump to the first/last tree row. API usage and limits
are in [the module guide](../Engine/Source/Runtime/Slate/README.md).

## Fixed failures

The first Host link failed at the boundary between no-RTTI runtime classes and
RTTI-enabled test subclasses. All public widget virtuals now stay inline with
nonvirtual implementation helpers; subsequent normal and sanitizer builds pass.

The first phone run (`0680bdf`) exposed a startup crash: `setSingleLine(true)`
synchronously called a watcher before MainActivity's `lateinit textEditor`
assignment completed. The accepted implementation assigns the editor first,
configures transformations before observers, and passes new API 28/35 regressions
plus the unchanged phone acceptance test. The original failure report is retained
at `/sdcard/Download/lsg-phase8-0680bdf-20261212-021305/`.
