# Phase 9 — rendering, theme and text

Work is in progress on `feature/phase-9-slate-rendering`, stacked on Phase 8
`feature/phase-8-lslate`. Phase 8 PR #16 remains open. No Phase 9 pass is claimed.

Completion continuation: `fba8767` Android packaging succeeds, but ASan finds a
heap-use-after-free in pinned FreeType's outline-overlap SDF subdivision. Use
FreeType's documented bitmap-to-SDF path (normal rasterization followed by SDF)
to preserve filled intersections without that path. Existing intersection,
normal-weight, atlas and multilingual GPU checks exercise the replacement.
The buffer/descriptor reuse and flat-varying optimization are included in the
same final CI/device retest; scrolling thresholds remain unchanged.
Phone acceptance also taps the actual density/scale buttons, checks both density
modes and 100/150/200% scaling with a visible bounded tree and zero RHI errors,
and saves a compositor screenshot at each scale for visual inspection.

Implementation `5ef4f4ad112edf9bea4f81a79b05ac31c86460fa` passes
[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48887310501):
1,006 passes and one Lavapipe ASTC capability skip, two stress and three overlay
cases; all 137 ASan/LSan cases pass with zero failures/errors. Shared Vulkan/GLES
UI parity has mean RGBA error 0.0000038147/255 and zero channels above 16/255.
The GPU case includes retired instance/descriptor reuse, shrink, growth/rebind
and return to the original multilingual masked image.
[Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48887310684)
also succeeds for the same implementation: all 37 unit tests pass without
failures/errors/skips, and debug, device-test and signed release packaging pass.
Phone rendering acceptance passes in 33.351 s: multilingual pixels, twenty
surface cycles, both density modes and actual 100/150/200% button taps. Visual
inspection confirms the corrected Latin intersections and normal Chinese weight.
The unchanged gallery startup gate still fails at 41 FPS/19.872 ms in the final
snapshot. Preserve `/sdcard/Download/lsg-phase9-5ef4f4a/`; its Phase 8 exports are
old app-private files and must not be treated as fresh acceptance evidence.
The follow-up uses aligned immutable GLES push snapshots instead of repeated
overwrites of the same UBO between draws, removes a redundant default-framebuffer
clear, and records layout/wait/batch/submit/present times. Final retest pending.

Follow-up `afe91e7` passes Host/Android (1,007 host, 137 sanitizer and 37 Android
unit cases); the rendering phone case passes in 34.18 s. Twelve actual swipes
reach first row 45, using eight reused widgets and zero RHI errors, but mean FPS
58.75 (minimum 55) fails the unchanged >=59 gate. Timings show 9–12 ms fence waits
in serialized frames. The adapter now rotates two independent renderer/command/
fence slots with private instances/atlases/descriptors/stencil, waiting only for
the slot being reused. Matching CI/phone acceptance remains pending.

Reference review samples the supplied JPEGs as visual/color references only.
The first two references contain exact neutral #242424 panel pixels; the second
also contains #1A1A1A window pixels. The shared GPU image independently samples
these same exact colors. JPEG compression and unrelated scene content preclude
a whole-image pixel identity assertion. Phase 9 covers typography, colors,
brushes, controls and icon density; docking and editor-frame layout remain
Phases 10 and 11.

Completion review separates the 16/20/40 px icon atlas bands and checks every
cell against all other sizes for overlap and atlas bounds. Implementation
`864d04e34ca572767712fe02bc465f5f778a4262` passes
[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48881385397):
1,005 passes, one Lavapipe ASTC capability skip, two stress cases and three overlay
cases. All 136 ASan/LSan cases pass, including 36 Slate cases, without reported
memory errors or leaks. The shared 512×256 Vulkan/GLES image comparison reports
mean RGBA channel error 0.0000038147/255 and zero channels above 16/255. Independently
decoded RGB images report mean error 0.000005086263/255 and zero bad channels;
background/panel samples are exactly #1A1A1A/#242424.

[Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48881385459)
also succeeds for that exact implementation. Its 37 unit cases pass with no
failures/errors/skips; debug, device-test and signed release packaging pass.
The first attempt failed before Robolectric tests could run because repo1.maven.org
returned HTTP 429 fetching the instrumented SDK; the successful rerun used the
same commit. Matching phone acceptance is being collected, including comparison
with the locally supplied references.

The exact CI APK failed the first phone presentation check (`snapshot={}`). Device
logs identify Mali-G57's zero vertex-stage shader-storage-block limit. The shared
renderer now uses 64-quad/10 KiB uniform blocks, splitting draws and replaying masks
at chunk boundaries. A 130-marker masked GPU batch checks offsets/indices across
multiple chunks. New matching CI and phone evidence are required before acceptance.
An intermediate UBO Android smoke run presents the gallery; visual review also
identified intersecting-outline SDF artifacts and Noto Sans SC's default weight
100. Enable SDF overlap handling and normal weight 400 before final validation.
Phone language pixel bands use the visible language widget's actual geometry,
including the collapsed-header layout, instead of fixed header offsets.
The intermediate UBO phone rendering case passes in 29.26 s, including all 20
surface cycles. The scroll case fails its unchanged 59+ FPS startup gate (51 FPS,
13.028 ms CPU in the final snapshot). Reuse retired instance buffers/descriptors
and pass flat quad parameters from vertex to fragment to remove per-pixel UBO
reads before the final performance retest. No full phone pass is claimed yet.

Intermediate implementation `98e00c2`: Android APK workflow `48878640999`
succeeded. The regular Host GPU test passed with mean Vulkan/GLES channel error
0.00000190735/255 and zero channels over 16/255. All four language bands contain
actual rendered pixels; rounded masks, painter order and validation checks pass.
The overall Host workflow still failed a font-test assumption; the sanitizer job
also accidentally selected a GPU test without its validation-layer environment.
The corrected conjunct check uses the pinned Noto Devanagari `akhn` lookup
(ka/virama/ssa → glyph 90). GPU acceptance remains in the regular driver job;
text/layout/batching continue under ASan/LSan. Final pushed-head evidence is pending.

Scope: instanced RHI UI, painter-order batching, brushes and advanced primitives,
FreeType SDF glyphs, HarfBuzz shaping, Unicode bidi and fallback, the specified
dark JSON theme, original icons at 16/20/40 px, DPI scale and density/states.
Docking/editor shell belong to later phases.

Builds run only on GitHub Actions. Both Host tests and Android APK must pass for
the pushed implementation commit. Host coverage includes text metrics/kerning,
ligatures, Arabic visual clusters/mixed digits, Chinese/Indic font fallback,
SDF atlas caching/reset, bounded malformed input, theme validation, ordered
batches, nine-slice/spline/rotation/masks, icon coverage and shader reflection.
The bounded-atlas test uses two 64-square pages to force exhaustion and verify
next-frame retirement and monotonic upload revisions without a slow CJK flood.
The production default remains eight 1024-square pages. A font-measured gallery
test retains a visible, scrollable 5,000-row tree at a 380×136 logical viewport.

Pending acceptance:

- Exact CI APK hashes and physical phone multilingual screenshot inspection.
- Reference comparison: use the screenshots under `Docs/UI reference image/`
  as layout/color references only; no copied assets or typefaces.
- Gallery interaction, scrolling, DPI/density changes and pause/resume.

Physical-phone runner (after installing matching debug and device-test APKs):

```sh
am instrument -w -r -e class com.lsg.engine.Phase9RenderingDeviceTest \
  com.lsg.engine.test/androidx.test.runner.AndroidJUnitRunner
am instrument -w -r -e class com.lsg.engine.Phase8GalleryDeviceTest \
  com.lsg.engine.test/androidx.test.runner.AndroidJUnitRunner
```

Run these through the user's authorized device shell, never as a local build.
The first case writes `files/phase9-acceptance/Multilingual.png` and
`Rendering.txt`; it checks four fonts, bounded atlas pages, actual presented
glyph pixels and twenty surface recreations with new frames and zero RHI errors.
The existing gallery case checks twelve real scroll swipes and 60 FPS, row reuse
and resume state. Manually inspect text joining/marks/order and theme samples
beside the references; glyph-pixel counts alone do not establish correctness.

The phone adapter uses the GLES RHI on its platform-owned EGL context. The same
renderer supports Vulkan through IRHIDevice. GPU resources must be retired with
their fence before Prepare, atlas reset, Release or destruction.

The renderer clears a D24/S8 attachment, writes per-batch rounded clip geometry
with color writes disabled, and draws content with stencil equality plus an
analytic coverage edge. Ordinary rectangles use scissors. Vulkan/GLES use the
same straight-alpha blend equation, including destination alpha.
