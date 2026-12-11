# LSlate core

Clean-room C++20 retained widgets for Phase 8, under `LSG::Slate`. UI state is
owned by the game thread. The module depends on Core and no graphics API.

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
read-only. Text is bounded to 64 KiB; shaping, visual caret placement, bidi and
production fonts belong to Phase 9. The phone IME bridge bounds input to 4,096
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

`FWidgetGallery` is the acceptance app. Its Android adapter intentionally uses
the existing original bitmap/shape diagnostics. The RHI batcher, brushes, fonts,
theme and advanced text/rendering stay in Phase 9; docking stays in Phase 10.
See `Docs/Phase8Validation.md` for verification and remaining acceptance.
