# EditorFramework

Phase 11's game-thread editor module depends on Core and Slate. Runtime modules
never include Editor. Host and Android compile the same implementation.

`FEditorShell` owns the menu bar, extensible toolbar, status bar and docking
workspace. `ExtendMenu` and `ExtendToolbar` accept registered command IDs, reject
duplicates and rebuild the chrome. Entries go in the overflow menu on phones.
Commands for later world/gameplay tools remain disabled until their owning phase.
Embedded docking uses the frame's Window menu and Content Drawer control, without
the standalone docking demo's header/footer. Toolbar glyphs use the original Slate
icon atlas. The console keeps its input and Run control visible in IME-sized views.
The central grid is an empty viewport; Outliner has zero actors. Details contains
one reflected test property to exercise transactions, without introducing actors.

`FScopedTransaction` installs Core's pre-edit `Modify()` handler. Snapshots use
property lifecycle/copy operations for inherited scalars, strings, arrays, structs,
enums and strong references, including transient fields. Nested scopes coalesce;
canceling any scope rolls back the outer transaction. No-op edits preserve redo;
new edits discard it. Defaults bound history to 128 entries and 8 MiB of estimated
value storage/text, including before/after snapshots. A failed post-edit capture
rolls back. Identity, create/delete and changes outside reflected values are not
captured. The registry and registered schemas must outlive the transaction manager.

Core's counted external roots retain targets and snapshot references independently
of object flags. GC follows retained targets' current references and outers. Explicit
destruction of retained objects/ancestors fails. Release history before intentional
deletion; `Clear()` on the registry invalidates all snapshots, and undo then fails
without dereferencing expired objects. Objects from another registry are rejected.
Mutations/GC/history belong to the game thread. History tracks saved-state identities
so undo/redo across a save updates the unsaved indicator correctly.

`FEditorLog` receives Core logs on any producer thread, forwards the previously
installed sink, and keeps 1,000 bounded records. Widgets read copies on the game
thread. The log panel offers category, severity and case-insensitive search filters
and severity colors. `FEditorConsole` runs Core commands/variables, caps history at
100, restores the draft on history navigation, and provides up to 32 completions.
The console has touch Run/Complete/Prev/Next controls and keyboard Enter/Up/Down.

`FEditorSettings` registers validated descriptors in Editor/Project scopes. Versioned
INI files load into staging before publication; invalid values preserve the current
settings. The preferences screen exposes UI scale, density and autosave interval;
project settings expose the project name. This is the extensible framework for
later phase settings. Shortcuts use canonical `Ctrl+Shift+Z`-style names or `None`;
duplicate chords fail and shortcut file loads are transactional.

Model text fields refresh after saved-document startup and undo/redo. Settings Save
validates and applies all current form fields together; pressing Enter applies an
individual field. Narrow frames combine menus and move toolbar actions into overflow.
The log follows new entries while scrolled to the bottom, preserving manual scrollback.

`FEditorRecovery` saves full registry archives atomically, with a separate pending
marker. Autosaving does not clear document dirty state. Launch offers Restore or
Discard when a marker and snapshot exist. Loading stages the archive and never
overwrites a corrupt backup. The shell's sample document restores its reflected
property through a transaction; user Save writes `EditorDocument.lasset`, marks
history saved and clears the marker. Recovery remains available across Android
activity/surface recreation; a successful save or explicit Discard resolves it.

`FEditorModeManager` registers mode toolkit factories and enter/exit callbacks.
Selection, Landscape, Foliage, Mesh Paint and Modeling are registered; concrete tool
implementations arrive in their roadmap phases. `FAssetEditorToolkit` provides an
independent Save command/toolbar, preview/details tabs and docking workspace for
concrete asset editors. Set its command list on its `FSlateApplication` when using
the toolkit in a separate application.

Android: select EDITOR after DOCKING, or launch with `lsg.renderer=editor`.
Storage uses app-private files: `EditorShellLayout.json`, `EditorDocument.lasset`,
`EditorPreferences.ini`, `ProjectSettings.ini`, `Shortcuts.ini`, `Console.ini`,
`Autosave.lasset`, and `Recovery.pending`. Build and run tests only in GitHub Actions.
Phase 11 core acceptance passes on RMX3785 / Android 15 using matching green CI
APKs: property edit/undo/redo, saved-document restart, console execution/output and
twenty fresh-frame lifecycle cycles with zero RHI errors. Short Details panels
reserve their value/action rows and hide the optional heading. See
`Docs/Phase11Validation.md` for exact evidence, device steps and wider manual limits.
