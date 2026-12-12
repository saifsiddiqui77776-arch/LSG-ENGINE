# Game UI runtime

`LSGGameUI` depends on LSlate and Core, with no Editor dependency. All calls run on
the game thread. `FWidgetBlueprint` is a portable, versioned `.lui.json` document;
the editor's Widget Blueprint name does not imply compiled graph bytecode.

`FGameUI::SetBlueprint` validates a document and creates its retained widget tree.
`GetData()->Fields` holds string, float and bool values; widgets read their named
text/value/visibility bindings each frame. Sliders, checkboxes and text boxes write
back to their binding or retain private local state when unbound. `OnAction` receives
button/list action names on the game thread. Callbacks capture weak data ownership;
the player cannot be copied. Application code must bound and validate external data.

Canvas children use normalized minimum/maximum anchors and alignment. Fixed axes
interpret offsets as position/size; stretched axes interpret them as edge margins.
Overlay fills, linear panels use child slot width/height, Grid divides into equal
cells, and Scroll Box accepts one sized child. Button accepts one optional child.
List View uses LSlate's existing fixed-height virtualization. Image resources use
the current Slate checker/icon atlas; external texture assets await Phases 13/14.

`Frame(resolutionPixels, safeInsetsPixels, delta, drawList)` uses a short-edge DPI
curve (720 px baseline, bounded 0.5–4) and returns logical draw coordinates.
Render with `FSlateBatcher::Build(drawList, text, player.GetDPIScale())`.
`RouteEvent` accepts physical pixel positions and converts them at this boundary.
Embedding editors can render the logical draw list at a different preview zoom.
Safe insets apply once at the root, after DPI conversion. Insets are clamped.

Translations live in document string tables, selected with `SetLocale`. Unknown
languages/keys fall back to source text. Existing LSlate font shaping handles
Hindi, Arabic and Chinese. Automatic RTL layout mirroring and the full editor's
language/accessibility settings remain Phase 38.

Animations have ordered, linear keys for X, Y or numeric value. One track plays at
a time; playback, looping, pause, seek and stop are supported. Animation overrides
bindings while active. Save/load validates IDs, unique names, one reachable root,
parent capacity, cycles, maximum depth, finite numbers, valid UTF-8 and a bounded
document budget. Limits: 512 nodes, depth 32, 128 tracks, 256 keys/track, 32 locales,
4 KiB/string and 2 MiB/file. Atomic disk writes use Core's `FPlatformFile`.

The Main Menu and HUD examples run in this player and the editor's local preview.
PIE/world integration is Phase 23 and cooked player APK integration is Phase 36;
neither is claimed by this runtime.
