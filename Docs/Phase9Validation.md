# Phase 9 validation — passed

Phase 9 acceptance is complete for implementation
`15cb5dbbe20d3127410a57e5b503e9da8ea65156` on
`feature/phase-9-slate-rendering`, stacked on the accepted Phase 8 branch.
PR #17 and its base PR #16 remain unmerged. Phase 10 has not started.

## Exact-commit CI

[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48890551601)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48890551520)
both succeed for the implementation above. All builds ran on GitHub Actions.

- Host: **1,007 passes**, one Lavapipe ASTC capability skip, two separate object
  stress cases and three offscreen overlay cases pass.
- ASan/LSan: **137 cases pass**, including **37 Slate cases**, with no reported
  memory errors or leaks.
- Android unit XML: **37 cases pass**, zero failures/errors/skips. Debug,
  device-test and signed release APK builds and license/validation packaging pass.
- Shared 512×256 UI GPU comparison: mean RGBA channel error **0.0000038147/255**,
  zero channels above 16/255. Independent RGB decoding gives mean
  **0.000005086263/255**, zero bad channels; window/panel samples are exactly
  **#1A1A1A / #242424**.
- GPU checks cover four language bands, real rounded stencil masks, painter-order
  alpha, nine-slice/icon/wire/gradient pixels, 130 masked markers spanning uniform
  chunks, retired buffer/descriptor reuse, shrink/growth and rebinding. A GLES
  regression checks 64 distinct push snapshots, partial writes and command reuse.

## Physical-phone acceptance

Tested through previously user-authorized Shizuku on **RMX3785 / Android 15 /
Mali-G57 MC2 / GLES 3.2**. Installed debug and test APK hashes match the extracted
CI APKs, and every artifact ZIP digest matches GitHub metadata. Exported reports
and screenshots are independently hashed against their app-private originals.

`Phase9RenderingDeviceTest` reports **OK (1 test)** in **34.364 seconds**:

- Four fonts, one atlas page, actual compositor glyph pixels for English,
  Chinese, Arabic and Hindi, and zero RHI errors.
- All **20 surface recreation cycles** produce fresh frames with retained
  5,000-row model, fonts and zero errors.
- Actual pointer taps switch Compact/Touch and **100/150/200% UI scale**. Each
  scale retains a visible bounded tree and zero errors; all three screenshots
  were exported for inspection. At 200%, overflowing sample content remains
  clipped within its scroll pane.

`Phase8GalleryDeviceTest` reports **OK (1 test)** in **41.495 seconds**:

- **12 real touch swipes**, **5,000 expanded rows**, eight live/reused row widgets.
  The first visible row reaches **45**, offset **1445.6** logical pixels.
- FPS samples: **62, 60, 61, 61, 61, 61, 61, 61, 61, 61, 61, 60**; mean
  **60.9167**, minimum **60**. The original >=59 mean and >=55 per-sample gates
  are unchanged. This is the swap-paced render-loop counter, not a separate
  SurfaceFlinger frame-timestamp measurement.
- Pause/resume retains offset **1445.6**, produces over 90 fresh frames, and
  presents actual tree text at 60 FPS with zero errors. Eight rows remain live;
  lifecycle relayout creates three additional rows, eleven total after resume.
- Per-slot fence waits in the scroll samples are **0.012–0.035 ms**. The reported
  total `cpuMs` includes blocking presentation/vsync; it is not pure CPU work.

Complete logs, ZIP/APK/export hashes and snapshots:
[acceptance record](Evidence/Phase9-15cb5db.txt). Original APKs/reports and scale
screenshots remain at `/sdcard/Download/lsg-phase9-15cb5db/`.

![Multilingual phone gallery](Evidence/Phase9Multilingual.png)

![Gallery after twelve swipes and resume](Evidence/Phase9Gallery.png)

## Visual and reference review

The phone and shared GPU images were opened for visual inspection. Latin
intersections are filled correctly, Chinese uses normal weight 400, Arabic joins
and mixed Latin/digits retain visual order, and Hindi marks/conjuncts are present.
Rounded borders, gradients, shadows, rotation, clipping, focus outlines and dense
dark controls are visible. GPU images show original icons, spline and nine-slice
samples; icon tests verify every 16/20/40 px atlas cell is disjoint and in bounds.

The supplied images under `Docs/UI reference image/` were compared as color,
typography and control references only. The first two JPEGs contain #242424 panel
pixels; the second also contains #1A1A1A window pixels, matching independent GPU
samples. No source assets, icons or fonts were copied from the reference editor.
JPEG compression and unrelated scene content preclude whole-image pixel identity.
Full docking/editor-frame layouts belong to Phases 10 and 11.

![Shared GPU rendering samples](Evidence/Phase9Gpu.png)

## Rendering and coverage

Instanced quads use **64-quad / 10 KiB UBO chunks**, compatible with the phone's
zero vertex SSBO blocks. Flat quad parameters keep UBO reads out of fragment
shaders. Atlas/instance capacity and descriptor sets are reused. FreeType's normal
rasterizer followed by bitmap-to-SDF conversion preserves intersecting contours;
HarfBuzz and SheenBidi provide shaping, fallback and visual runs. Fonts are pinned
OFL Google Fonts assets with bundled notices.

GLES uploads aligned immutable push snapshots once per submission. Android rotates
two independent renderer/command/fence slots, each owning its mutable instances,
atlas uploads, descriptors and stencil. Each slot retires before reuse; teardown
waits for device idle. Real D24/S8 stencil clear/write/test and analytic edge
coverage handle rounded masks; ordinary rectangles use scissors. Vulkan/GLES
share the straight-alpha blend equation, including destination alpha.

Host tests also cover kerning, ligatures, bidi digits, fallback, malformed input,
bounded shape/atlas caches, atlas retirement/revisions, style tokens and density,
rotated text pivots, and a font-measured 200% phone viewport. The production atlas
limit remains eight 1024-square pages. The phone gallery uses GLES; Vulkan UI is
covered by real host driver images and validation, not a new phone Vulkan UI run.
Tablet/peripheral checks remain separate Phase 5 release checks.

## Superseded failures and fixes

- `864d04e`: Host/Android green but phone presentation failed on unsupported
  vertex SSBOs. The preserved [failure record](Evidence/Phase9-864d04e.txt) remains.
- `fba8767`: outline-overlap SDF hit a FreeType heap-use-after-free under ASan;
  the bitmap-to-SDF path passes the same atlas/intersection coverage.
- `5ef4f4a`: multilingual/lifecycle/density/scale pass, scrolling startup fails
  at 41 FPS. Its old Phase 8 exports are stale and do not establish a new pass.
- `afe91e7`: immutable push snapshots improve scrolling to 58.75 FPS mean, still
  below the unchanged gate; 9–12 ms serialized fence waits motivated two slots.
- An intermediate Host attempt failed package setup on an external HTTP 403;
  subsequent exact-commit workflows pass without changing test requirements.

## Reproduction

After installing matching green debug and device-test APKs, run through the
authorized device shell, never as a local build:

```sh
am instrument -w -r -e class com.lsg.engine.Phase9RenderingDeviceTest \
  com.lsg.engine.test/androidx.test.runner.AndroidJUnitRunner
am instrument -w -r -e class com.lsg.engine.Phase8GalleryDeviceTest \
  com.lsg.engine.test/androidx.test.runner.AndroidJUnitRunner
```

The first writes `files/phase9-acceptance/Rendering.txt`, `Multilingual.png` and
`Scale100/150/200.png`; the second writes `files/phase8-acceptance/Scroll.txt`,
`Resume.txt` and `Gallery.png`. Inspect joining, marks, ordering and reference
appearance alongside numerical pixel checks.
