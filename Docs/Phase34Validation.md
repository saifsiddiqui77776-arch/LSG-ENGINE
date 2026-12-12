# Phase 34 — UI Designer validation

The user explicitly prioritized Phase 34 before Phase 10 on 2026-12-12 and asked
for absent tools/functions to show Coming Soon with their planned phases. This
overrides the roadmap's sequential order. Phase 10 remains unstarted.

Implementation includes a runtime GameUI module and a separate standalone LSlate
Designer. Fourteen widgets, hierarchical editing, anchors/resize, properties,
local undo/redo, atomic JSON save/open, sample Main Menu/HUD, resolution/safe-zone/
DPI preview, direct data binding, game text translations and linear animations
are implemented. Graph/VM execution, global editor integration, asset import,
PIE and game packaging retain explicit phase notices. The original roadmap's
PIE/packaged-game completion gate is deferred to Phases 23/36, not declared passed.

## Verification record

Implementation `7c7d5e88b827548427833bc58d60f2063d1b6d58` passes Host workflow
`48910406877`: 1,027 host tests with one existing ASTC capability skip, two stress
and three overlay cases, plus 156 ASan/LSan tests with zero failures/errors.
The drag/undo/preview interaction case passes using current canvas geometry.
All three Vulkan/GLES image comparisons pass: menu/editor mean error zero,
HUD 0.0000824653/255, and zero channels above 16/255 in every scene. Actual GPU
images were visually reviewed. Matching Android workflow `48910406900` succeeds:
debug, signed release and instrumentation APKs build, with 37 Android unit tests,
zero failures/errors/skips. Downloaded APK hashes are recorded in
`Docs/Evidence/Phase34-7c7d5e8.txt`. Phone acceptance remains pending.

Earlier failures below are historical and superseded by the Host result above.

Draft PR #18 contains the implementation. Initial exact-commit workflows for
`c3a0127` are Host `48908749507` and Android `48908749496`. Host failed during new
test compilation because GCC rejects implicit `{}` conversion to explicit FMargin
under `-Werror`; runtime/editor targets compiled. Use `FMargin{}` and rerun.
Follow-up review adds palette search, retained property scroll and key insertion/removal.
Phone diagnostics keep toolbar Preview coordinates separate from the canvas origin.
For `0c21836`, Android was blocked before compilation by a hosted Microsoft feed
returning HTTP 403; Host compiled and GPU parity passed but the interaction test
used stale canvas coordinates after toolbar wrapping. Recompute current preview
geometry and assert actual button capture. The first infrastructure patch had
invalid YAML indentation; correct it and select official Ubuntu feeds, including
modern deb822 ubuntu.sources, through `Scripts/InstallCIDependencies.sh`.
The corrected exact-commit run is required before claiming verification.
Both implementation workflows pass. No device pass, packaged-game pass or complete
Phase 34 acceptance is claimed yet. A signed release editor APK is not the future
game-packaging workflow.

Host `UIDesignerTests.cpp` covers bounded transactional parsing, invalid graphs,
UTF-8/numbers/budgets, disk round trips, anchors/DPI/safe zones, real routed input,
bindings/local control state, all palette widgets, animations, editing/undo,
save/open/dirty state, touch drag and narrow layouts. Tests are explicitly listed
in Core's test CMake file. The sanitizer job includes GameUI/UIDesigner tests.
`UIDesignerGpu` renders actual Main Menu, HUD and Designer images through Vulkan
and GLES, with mean channel error below 1/255 and less than 1% channels above
16/255; it also asserts content pixels. Images are part of `slate-render-images`.

## Phone acceptance

Use the matching debug and device-test APKs from the same green Android commit.
Run `com.lsg.engine.Phase34DesignerDeviceTest` through instrumentation. It opens
the actual Designer, edits/drags and saves a widget, reopens it, presses a game
button in preview, checks compositor pixels and repeats surface recreation.
Review the exported screenshot for overlapping controls or missing text.

The original `7c7d5e8` phone case fails at the final text-pixel assertion (zero)
after passing drag, save/open, undo, game action and five resume assertions.
Diagnostic compositor captures show transient portrait test-host windows while
native coordinates remain landscape. The follow-up waits for focused landscape
decor/native surface agreement and matching screenshot dimensions, and exports
the image/state before the unchanged >100 bright-pixel assertion. Original reports
remain in `/sdcard/Download/lsg-phase34-7c7d5e8/`. Fresh CI/device verification pending.

Phone interaction/visual acceptance is pending. Tablet/physical external-device
checks require hardware and are not implied by resolution simulation.

## Scope limits

- Runtime documents are `.lui.json`, independent of the future asset/package format.
- Bindings target local typed data fields/actions; Graph is Coming Soon — 21/22.
- Interactive preview is local; PIE is Coming Soon — 23.
- Standalone runtime is linked in the editor APK; game APK packaging is Coming Soon — 36.
- Images currently use Slate's checker/original icon atlas; asset import is 13/14.
- Undo is local to this document; reflection/global transactions remain 11.
- Game strings are translated; automatic RTL layout/full editor languages remain 38.
- Animations support one linear X/Y/value track at a time.
- Fixed mobile panes do not implement Phase 10 docking/floating layouts.
