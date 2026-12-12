# Phase 11 validation

Phase 11 implementation and core done-when acceptance are complete for
`9ae73e326e4ade8a413053d9f74c6e34348c6079` on `feature/phase-11-editor`.
Matching Host/Android CI and physical-phone acceptance pass. Phase 12 remains
unstarted and PR #21 remains unmerged. Earlier pending notes below are historical.
PR #20 was merged externally before this branch; Phase 11 is based on current main.

## Final verification (2026-12-12)

[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48982445908)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48982445934)
succeed for the exact implementation above. Downloaded logs/XML confirm 1,051 main
host passes and one Lavapipe ASTC capability skip, two stress/three overlay passes,
179 ASan/LSan passes including 24 editor cases and 37 Android unit passes with
zero failures/errors/skips. The short-height Details regression routes real taps
through edit, undo and redo at 760×245. Editor Vulkan/GLES comparison has mean channel
difference 0.000630787/255, with zero channels above the 16/255 threshold.

The downloaded ZIP SHA-256 values match GitHub artifact metadata. Installed debug
and test APK SHA-256 values independently match the extracted artifacts:

| Artifact | ZIP SHA-256 | Extracted and installed APK SHA-256 |
| --- | --- | --- |
| Debug | `db5534c78d1134c3ba83bdd7e94992c0bc24b8fb3a96974dbdf78b5b0e20ed42` | `8afa489d0d1b85fe58ccfaf8bc9cf296c651d3abe7d963feea6a31a577c9390f` |
| Device test | `e7cf38f6dbe8452aa84f241f93fc0cb51021e20229dff6c430757a34dfdc2232` | `55d19302691ac6b5bebc8dfe9cce02dc4cce2300917e51119432b3b1ddafd0bb` |

User-authorized Shizuku testing on RMX3785 / Android 15 passes
`Phase11EditorDeviceTest.propertyUndoConsoleSaveRestartAndLifecycle`: **OK (1 test)**,
33.892 seconds. Actual touch events change TestValue 10→11, Undo returns 10/clean,
Redo returns 11/dirty, Save persists it, and recreation changes native workspace
generation 1→2 before reading value 11. The Android text bridge enters `help` into
the native console; persisted history contains it and two Cmd lines confirm echo
plus command output. Twenty pause/resume cycles each present fresh frames, retain
value 11 and report zero RHI errors. Actual native menu has 288 bright text pixels.
The eight editor storage files are restored to their original absent state and
independently checked after the scenario.

![Phase 11 empty editor on the phone](Evidence/Phase11EditorPhone.png)

The initial landscape compositor image was reviewed against the numbered reference:
eight menus/project name, toolbar/mode selector, level tab, empty grid viewport,
Outliner/Details and bottom status are present. Debug Android scene-switch buttons
remain above the native frame. The final instrumentation screenshot is rotated and
includes a white IME region; its whole-screen bright count is not treated as native
text evidence. The native-menu pixel assertion and initial landscape frame provide
the scoped rendering evidence. Raw screenshots/reports remain at
`/data/user/0/ai.antigem/files/usr/tmp/opencode/phase11-9ae73e3-phone/`.
Hashes and lifecycle snapshots are preserved in `Evidence/Phase11-9ae73e3.txt`.

Host tests cover settings/rebinding, log filtering/colors, recovery/corrupt load,
modal isolation, modes/extensions and compact layouts. The wider manual phone matrix
listed below is not claimed as executed, nor is physical tablet/peripheral testing.
These remain follow-ups beyond the passing core done-when checks. Phase 10's known
right-edge swipe issue is unchanged.

## Implementation history

Phone attempt `161fea1` on RMX3785 / Android 15 fails before editing: the
`Increment` control has zero visible bounds. The compositor shows the editor,
but the short logical Details panel clips the actions beneath heading/value rows.
Installed hashes match CI; original editor files were restored and verified.
Failure report/image: `/data/user/0/ai.antigem/files/usr/tmp/opencode/phase11-161fea1-phone/`.
The fix reserves visible value/action rows and hides the optional heading when
height is short. A 760×245 actual edit/undo/redo regression protects this case.
The final verification above supersedes this failed attempt; the original failure
is retained and is not counted as a pass.

Baseline implementation `e606c8720f543bab0c209c01ea967ecac1cee0f4` succeeds in
[Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48979036433)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48979036414).
Downloaded Host logs confirm 1,050 passes and one ASTC capability skip, two stress
and three overlay cases. The sanitizer XML confirms 178 passes including 23 editor
cases, with zero failures/errors. Editor Vulkan/GLES comparison has mean channel
difference 0.000630787/255 and zero channels over the test threshold.

The phone acceptance follow-up records the initial editor frame, checks actual
native-menu text pixels separately from the whole display, requires console output
alongside persisted command history and records each fresh-frame lifecycle cycle.
The report is written even on failure; original editor files are restored in an
inner `finally`. These changes require their own CI APKs before execution.

The new `LSGEditorFramework` module supplies the empty frame, menu/toolbar extension
points, shortcuts editor, reflected property transactions and history, Output Log
filters/colors/search, command console/completion/history, scoped settings,
autosave/recovery, notifications, mode toolkit registry and asset editor base.
No actors, asset database, working Play session or concrete landscape/modeling tools
are claimed in Phase 11. Their chrome entries are disabled or expose mode hosts.

Initial implementation `e1a8077`: Android workflow `48976967590` succeeds. Host
`48976967570` compiles and reports one failing UI acceptance case in both normal
and sanitizer runs: the diagnostic control map selected a closed menu's Undo/Redo
instead of the visible Details buttons. Replace single control pointers with visible
candidate selection; retain actual input assertions. No sanitizer memory error was
reported. The final follow-up also adds compact chrome, idempotent mode panels,
dynamic log categories/severity colors and Vulkan/GLES editor-frame images. Fresh
exact-head CI remains required.

Startup review also refreshes panel editors after loading persisted settings and
shortcuts, synchronizes the property input after undo/redo, applies settings form
fields together on Save, and uses aligned unique ownership for snapshot values.
The original worktree remains intact; this session now uses the Phase 11 worktree.

Intermediate `42ae9b6` passes Host `48977914874` (including 175 sanitizer cases)
and Android `48977914839`. Review of its actual GPU image against the user's
numbered editor reference exposed the extra standalone docking header/drawer.
The editor now embeds the workspace under its own chrome, uses original toolbar
icons and readable tab titles, and reserves the console row when the IME shrinks
the viewport. Default Phase 10 standalone chrome is preserved. Final changed-head
verification and physical-phone acceptance remain required.

`7a21b05` Host `48978330885` passes. Android `48978330906` fails before its
Robolectric tests can initialize: dependency downloads from `repo1.maven.org`
return HTTP 429 (confirmed in the uploaded XML). Point Robolectric at Maven
Central's canonical `repo.maven.apache.org/maven2` endpoint; keep all tests and
assertions enabled. The same failing checksum URL returns HTTP 200 there.

Host regression cases are manually registered in `EditorFrameworkTests.cpp` and
included in the existing ASan/LSan job. They exercise composite snapshots, nested
cancel, deduplication/no-op, dirty state across save, redo branching, retained GC
references/release, registry invalidation, entry/byte bounds, oversized rollback,
shortcut conflict/atomic load, scoped settings, console execution/completion/history,
worker logs/filtering/bounds, autosave/corruption, actual pointer/key routing,
extensions, modes/toolkit, persistence/recovery and modal/lifecycle isolation.

Builds run only on GitHub Actions. Before accepting a pushed implementation, run
`gh run list --limit 3 --json status,conclusion,name` and check both Host tests and
Android APK belong to the exact commit. Inspect failure logs with the repository's
documented `gh run view <id> --log-failed | tail -n 150` command.

On the phone, install the debug and androidTest APKs from the same green commit.
The app-context rule requires a current-chat user request before Shizuku/ADB/root
access. `Phase11EditorDeviceTest` must present real compositor text, tap the reflected
test property's increment/undo/redo controls, run `help` from the native console,
save/recreate the native workspace and survive twenty fresh-frame lifecycle cycles
with zero RHI errors. Preserve the original document/settings/layout files in the
test and restore them in `finally`.

Manual acceptance: compare the empty frame's eight menus, project name, toolbar,
mode selector, level tab, empty viewport, right panels and status bar against the
reference. Verify log category/severity/search, console completion/history, shortcut
rebind/conflict after restart, settings persistence, autosave/recovery Restore and
Discard, menu/toolbar overflow on narrow viewports and modal input isolation.
Capture a screenshot and record any gaps honestly. Physical tablet/peripheral
checks remain unavailable per the user's device inventory. Phase 10's observed
right-edge swipe issue remains a documented follow-up.
