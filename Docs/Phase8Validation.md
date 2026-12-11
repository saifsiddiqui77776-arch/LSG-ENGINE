# Phase 8 validation

Implementation and acceptance are in progress. No Phase 8 completion or phone
60 FPS claim is made yet.

## Final implementation CI — passed

Implementation `0680bdf764761b39c34ee1de4c6378b60ae7d470` passes both
[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48870689038)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48870688844).
Downloaded host logs confirm 991 tests passed, one Vulkan ASTC capability skip,
two object stress cases and three real offscreen GLES overlay cases passed.
ASan/LSan passes 123 cases, including all 23 Slate cases. Android unit XML records
33 tests with no failures, errors or skips. Debug, device-test and signed release
APKs are built and license/validation packaging checks pass. All builds ran in Actions.

The 600-frame expanded-tree host CPU p95 is **0.08568 ms**, maximum **0.090817 ms**.
Host CPU measurements alone do not establish phone FPS.

## First phone run — startup failure, fixed pending verification

The matching APK ZIP digests and installed APK hashes were verified on RMX3785 /
Android 15 through user-authorized Shizuku. Gallery launch failed before scrolling:
`setSingleLine(true)` synchronously called the text watcher while MainActivity's
`lateinit textEditor` assignment was still in progress. Fix by assigning the editor
first and configuring text transformations before attaching observers. Add API
28/35 regressions for constructor callback timing and IME Done/Unicode commit.
Fresh CI and phone rerun are required. The original failed run remains preserved
at `/sdcard/Download/lsg-phase8-0680bdf-20261212-021305`.

First implementation `fe38bee`: Android APK succeeded in run `48868398484`;
Host tests run `48868398419` compiled the toolkit but failed linking RTTI-enabled
test subclasses against non-RTTI widget bases. All public widget virtuals now use
inline wrappers around nonvirtual implementation helpers. Fresh verification is pending.

Review commit `506364a` passes Host tests run `48869452332`: 989 tests pass,
one host ASTC capability skip, two object stress and two overlay cases pass, and
all 100 existing sanitizer cases pass. The 600-frame expanded-tree CPU p95 is
0.147736 ms (max 0.188672 ms) on the host. These timings are not phone FPS evidence.
The final follow-up additionally covers focus reveal, GPU clip pixels, command
predicate mutation and runs the Slate suite under ASan/LSan; its CI is pending.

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

`Phase8GalleryDeviceTest` injects twelve real touch swipes while sampling presented
FPS (mean >=59, no one-second sample below 55), verifies bounded row allocation,
actual first-row advancement, all 5,000 rows, pause/resume with retained offset,
and compositor text pixels. It saves `Scroll.txt`, `Resume.txt` and `Gallery.png`
under `files/phase8-acceptance`. Run the class with the existing AndroidJUnitRunner
and retain these files with APK hashes. CI builds this test APK; execution is a
separate phone acceptance step.
