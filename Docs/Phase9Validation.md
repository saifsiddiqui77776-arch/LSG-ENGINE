# Phase 9 — rendering, theme and text

Work is in progress on `feature/phase-9-slate-rendering`, stacked on Phase 8
`feature/phase-8-lslate`. Phase 8 PR #16 remains open. No Phase 9 pass is claimed.

Scope: instanced RHI UI, painter-order batching, brushes and advanced primitives,
FreeType SDF glyphs, HarfBuzz shaping, Unicode bidi and fallback, the specified
dark JSON theme, original icons at 16/20/40 px, DPI scale and density/states.
Docking/editor shell belong to later phases.

Builds run only on GitHub Actions. Both Host tests and Android APK must pass for
the pushed implementation commit. Host coverage includes text metrics/kerning,
ligatures, Arabic visual clusters/mixed digits, Chinese/Indic font fallback,
SDF atlas caching/reset, bounded malformed input, theme validation, ordered
batches, nine-slice/spline/rotation/masks, icon coverage and shader reflection.

Pending acceptance:

- Shared Vulkan/GLES rendered pixels and primitives, zero validation errors.
- Atlas saturation/recreation and sanitizer evidence.
- Exact CI APK hashes and physical phone multilingual screenshot inspection.
- Reference comparison: use the screenshots under `Docs/UI reference image/`
  as layout/color references only; no copied assets or typefaces.
- Gallery interaction, scrolling, DPI/density changes and pause/resume.

The phone adapter uses the GLES RHI on its platform-owned EGL context. The same
renderer supports Vulkan through IRHIDevice. GPU resources must be retired with
their fence before Prepare, atlas reset, Release or destruction.

The renderer clears a D24/S8 attachment, writes per-batch rounded clip geometry
with color writes disabled, and draws content with stencil equality plus an
analytic coverage edge. Ordinary rectangles use scissors. Vulkan/GLES use the
same straight-alpha blend equation, including destination alpha.
