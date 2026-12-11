# Phase 8 validation

Implementation and acceptance are in progress. No Phase 8 completion or phone
60 FPS claim is made yet.

## Host checks

`SlateTests.cpp` is manually registered in the Core test target outside Core-only
builds. Tests cover ownership/cycles, two-pass panel layout, padding/alignment,
bound attributes/cache reuse, visibility, scroll clipping, preview/bubble routing,
capture/cancellation/detachment, focus/Tab, drag/drop, controls, UTF-8 edits,
commands, animations and virtual views. The gallery test checks all 29 specified
widget types and 5,000 visible tree rows, then reports 600 CPU frame timings with
a 16.667 ms p95 budget. Host CPU timings do not certify phone presentation FPS.

## Android gallery

Tap `GALLERY` in the debug shell or launch MainActivity with
`--es lsg.renderer gallery`. Drag either pane to scroll; drag the center divider;
use the command toolbar to jump to the first/last tree row. Controls appear in the
left scroll pane and the 5,000-row expanded tree on the right. Bitmap text is an
interim Phase 8 presentation, with production text/theme deferred to Phase 9.

`nativeGallerySnapshot()` exposes locked game-thread evidence: FPS, item count,
live/created row widgets, first row, offset, CPU time and physical tree bounds.
Use matching debug/test APKs for phone instrumentation. Install and execute only
with user-authorized device access. No new device result has been recorded.
