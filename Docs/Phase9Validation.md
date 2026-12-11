# Phase 9 — rendering, theme and text

Work is in progress on `feature/phase-9-slate-rendering`, stacked on Phase 8
`feature/phase-8-lslate`. Phase 8 PR #16 remains open. No Phase 9 pass is claimed.

Completion review separates the 16/20/40 px icon atlas bands and checks every
cell against all other sizes for overlap and atlas bounds. Host tests for
`5064d96` succeeded. Final implementation CI and matching phone acceptance are
being collected, including comparison with the locally supplied references.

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

- Shared Vulkan/GLES rendered pixels and primitives, zero validation errors.
- Atlas saturation/recreation and sanitizer evidence.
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
