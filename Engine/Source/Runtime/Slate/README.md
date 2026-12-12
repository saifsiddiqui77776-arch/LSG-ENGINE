# LSlate core

Clean-room C++20 retained widgets and rendering, under `LSG::Slate`. UI state is
owned by the game thread. Widgets use Core; the renderer uses RHI and ShaderRuntime
without including a native graphics API.

```cpp
using namespace LSG::Slate;
auto Button = SNew(SButton)
    .Text(std::string("Run"))
    .OnClicked([] { /* game-thread action */ })
    .Build();
auto Column = std::make_shared<SVerticalBox>();
Column->AddSlot(FSlot{.Widget = Button, .Padding = FMargin(4)});
FSlateApplication App;
App.SetRoot(Column);
FDrawList Draw;
App.Frame({800, 480}, 1.0 / 60, Draw);
```

Widgets must use shared ownership (`SNew` or `std::make_shared`) before adopting
children. A child has one weak parent; cycle and multiple-parent adoption fail
without changing the tree. Do not keep owning widget captures in callbacks;
capture weak pointers or application state with a longer lifetime.

`Prepass` measures children then parents; `Arrange` distributes geometry and
clips; `Paint` reuses each widget's cached elements and traverses visible children.
Mutating APIs invalidate measurement/paint and propagate to parents. Bound text
attributes are polled each prepass and invalidate only when their value changes.
The application ticks, measures, arranges and paints in that order. All public
virtual methods stay inline so RTTI-enabled tools can subclass the no-RTTI runtime.

`FUIEvent` uses the same coordinates as the application's logical viewport.
Android converts physical pixels by density at its adapter boundary. Geometry
stores bounds, inherited clip and local scale. Routing previews root-to-target,
then bubbles target-to-root. Replies can handle, capture/release and request focus.
Detachment, disablement, lifecycle cancellation and capture takeover clear held
state. Tab/Shift-Tab cycles enabled visible widgets and scrolls focused controls
into view. Open menu layers paint/hit-test after ordinary content and dismiss on
outside pointer-down or Escape. Drag operations carry a typed string payload;
widgets handle enter/over/leave/drop through their event handler.

Editable selections/composition offsets are UTF-8 byte boundaries. Insert events
replace selection; `bTextSnapshot` replaces the complete platform editable state.
The Android adapter converts UTF-16 offsets at that boundary. Bound editables are
read-only. Text is bounded to 64 KiB; Phase 9 adds shaping, bidi and production
fonts. Visual caret navigation remains cluster based work described below.
The phone IME bridge bounds input to 4,096
UTF-16 units using the existing Android editable.

List/tree rows have a fixed configurable height; tiles add fixed-width columns.
Only viewport rows plus two overscan lines have widgets. Scrolling rebinds these
widgets without allocating one per data item. Custom rows require both a factory
and an update callback. Tree loading validates unique identities, existing edges,
single ownership, reachability and cycles transactionally. Flattening happens
when the model or expansion changes, not each scroll frame.

`FUICommandList` binds names/chords to callbacks and enabled/checked predicates;
the builders create matching menus/toolbars. `FCurveSequence` supplies bounded
linear/ease-in/ease-out/smoothstep curves, looping, pause and completion.

`FWidgetGallery` is the acceptance app. Its Android adapter now uses the GLES
RHI; the same renderer has Vulkan host image comparisons. Docking stays in Phase
10. See `Docs/Phase8Validation.md` and `Docs/Phase9Validation.md` for evidence.

Phase 10 adds `Docking.h`: `FTabManager` registers stable tab IDs/factories, owns
validated binary split trees/tab wells and records floating order, side/drawer
placements, mode and phone/tablet preset. `DockTab`, `FloatTab`, `CloseTab`,
`SetPlacement` and `SetSplitRatio` publish revisions after validation. Defaults
are registered by mode/preset. A nomad definition is available across modes;
mode-specific inclusion is selected by the registered default layout.

`SDockingWorkspace` retains each spawned tab host, exposes drag targets and split
handles, handles floating move/resize and clamps windows to the current viewport.
The `...` tab menu also supports touch actions. Window lists all registered tabs
and presets. Side rails accept inward swipes; Content Drawer overlays the lower
workspace. `ShowModal`/`DismissModal` isolate focus and commands; `Notify` displays
at most eight timed, noninteractive toasts. Cancel/Escape abandons a drag.

`SaveJson`/`RestoreJson` use schema version 1, 64 KiB/128-tab/16-level bounds and
transactional validation; `SaveFile` uses Core's atomic file replacement. Tab IDs
must be registered before restoring; unknown tabs reject the layout. `FDockingDemo`
is the Phase 10 acceptance app. See `Docs/Phase10Validation.md` for run steps and
pending verification. Its panel content demonstrates layouts only.

`FSlateText` owns font bytes, FreeType faces and HarfBuzz fonts on the game thread.
Register its thread-local measurement service with `FSlateText::Set` before
layout. Unicode bidi visual runs are segmented by script and fallback face;
inherited marks and joiners stay in their preceding shaping run. Shaped clusters
retain UTF-8 byte offsets. The shape cache is bounded by count and bytes. SDF
rasterization uses a fixed 48 px em and six-pixel distance spread; pages are
1024-square RGBA8 with padding, at most eight pages (32 MiB CPU texels).
Reset the atlas only after retiring its previous GPU frame. Full atlases retire
on the next batch build; revisions remain monotonic across retirement.
Variable fonts use normal weight 400, clamped to their supported range; other
axes keep their font defaults. SDF overlap handling supports intersecting outlines.

`FSlateBatcher::Build` converts draw elements to a bounded std140 instance array,
preserving painter order and batching adjacent compatible textures/scissors/masks.
Rect instances include gradient colors, rounded/border widths and rotations;
nine-slice brushes generate nine quads and cubic splines generate 64 line quads.
Rounded clips use a real D24/S8 stencil mask and analytic coverage edges.
Instance draws use 64-quad, 10 KiB uniform-buffer chunks, below the GLES minimum
16 KiB block size; vertex-stage storage buffers are not required. Batch splitting
preserves painter order and rounded stencil masks across chunk boundaries.
Glyphs use FreeType's normal rasterizer followed by bitmap-to-SDF conversion,
preserving intersecting contours without outline-overlap subdivision.
Quad parameters pass from the vertex stage as flat varyings; the fragment stage
only binds the atlas. Retired instance-buffer capacity and descriptor sets are
reused across frames, growing only when the visible instance count requires it.
`FSlateRenderer::Prepare` uploads changed atlas pages and instance data. Initialize,
Prepare and Draw use only IRHIDevice/IRHICommandList. Wait the previous submission
fence before reusing the renderer, atlas reset or destruction. The Android
adapter rotates two independent renderer/command/fence slots so CPU preparation
can overlap the preceding GPU frame without overwriting its instances or atlas.
Each slot retires before reuse; surface teardown waits for both through device idle
and releases GPU resources before EGL teardown.

`FSlateStyleSet` loads the embedded `LSGDark.theme.json` transactionally. Its
display-space tokens match section 5.1 of the master prompt. Runtime scale is
clamped to 100–200%; density changes hit slop (40 logical pixels minimum in Touch)
without enlarging visual geometry. Theme/density changes invalidate cached paint.
The gallery collapses its decorative header below 260 logical pixels in height.
Original icon strokes are rasterized with 4x coverage into 16/20/40 px atlas cells.
The pinned fonts and OFL notices come from `Scripts/FetchSlateFonts.py`, run in CI.
