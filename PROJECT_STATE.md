# LSG ENGINE — Project state

**Current checkpoint: Phase 11 implementation and core acceptance complete on
2026-12-12, `feature/phase-11-editor`, implementation `9ae73e3`.
Exact Host/Android CI and matching physical-phone acceptance pass, including the
short-height Details fix, property undo/redo, console, restart and twenty cycles.
PR #21 remains unmerged. Phase 12 is next and unstarted. Broader manual phone and
unavailable hardware checks are recorded separately; no extra passes are implied.
Phase 10 is accepted by the user; PR #20 is now merged into main.
Phase 9 remains accepted. Phase 10 adds a retained docking workspace, versioned
layout persistence and Android demo. Exact implementation Host/Android CI passes;
phone drag/float/restart and twenty lifecycle cycles now pass. Manual right-edge
swipe did not open Details (side-tab tapping works); retain this as a follow-up,
along with unrecorded manual checks. User acceptance does not imply those checks passed.
The user canceled the premature Phase 34 work. This cleanup branch starts at
`39c9602`, before the Phase 34 implementation, retaining accepted Phase 8/9 and
their integrated histories. PR #16 and #17 are merged. Phase 34 is deferred to
its original roadmap position; its old branch remains recoverable in Git.**
Phase 1, 2, 3 and 4 are complete. Phase 5 hardware checks remain pending.
Phase 9 scope is in the [master prompt](Docs/LSG_ENGINE_MASTER_PROMPT.md);
acceptance evidence is in [Phase 9 validation](Docs/Phase9Validation.md).
Build only on GitHub Actions.

## CONTINUE FROM

The latest checkpoint below is current. Earlier entries are historical;
their pending/stop/merge instructions are superseded by later checkpoints.

- Phase 11 acceptance (2026-12-12), implementation `9ae73e326e4ade8a413053d9f74c6e34348c6079`: Host `48982445908` and Android `48982445934` succeed. Verified 1,051 host passes/one ASTC capability skip, two stress/three overlay, 179 ASan/LSan including 24 editor cases and 37 Android unit passes. Matching installed APK hashes verified. RMX3785 / Android 15 `Phase11EditorDeviceTest` passes in 33.892 s: actual edit/undo/redo, save, native workspace generation 1→2 restore, console `help` plus output/history, twenty fresh-frame lifecycle cycles, zero RHI errors and 288 native menu text pixels. Original eight editor files restored and verified. See `Docs/Phase11Validation.md`, `Docs/Evidence/Phase11-9ae73e3.txt` and `Docs/Evidence/Phase11EditorPhone.png`. Core Phase 11 done-when checks pass; wider manual phone matrix and unavailable tablet/peripherals remain follow-ups. PR #21 unmerged; Phase 12 unstarted. Documentation closure requires both pushed-head workflows before final status.
- Phase 11 phone `161fea1` (2026-12-12): both workflows pass and installed hashes match CI; instrumentation fails `Increment is arranged` before editing because the Details heading/value consume the short phone panel and clip its action row. Preserve failure evidence at `/data/user/0/ai.antigem/files/usr/tmp/opencode/phase11-161fea1-phone/`. Reserve a visible value row/action row, collapse the optional heading on short panels and add a 760×245 actual-input regression. User authorized Shizuku phone testing in this chat; permission persists for final matching APK retest. Original editor files are confirmed restored. No completion claim or merge.
- Phase 11 continuation (2026-12-12): `e606c8720f543bab0c209c01ea967ecac1cee0f4` passes Host `48979036433` and Android `48979036414`. Verified 1,050 host passes/one ASTC capability skip, two stress/three overlay and 178 sanitizer passes including 23 editor cases; editor Vulkan/GLES mean channel difference 0.000630787/255, zero bad channels. Final phone-test follow-up checks native menu pixels and console output, saves the initial frame and per-cycle evidence, and retains diagnostics on failure while restoring user files. Recheck both workflows for the changed commit, then obtain current-chat user authorization for Shizuku/ADB/root phone acceptance. PR #21 remains draft/unmerged; Phase 12 unstarted.
- Phase 11 `7a21b05`: Host `48978330885` passes; Android `48978330906` fails fetching Robolectric SDK artifacts from repo1 (HTTP 429 in XML). Use Maven Central's canonical endpoint, with all assertions retained. Embedded editor/IME visual fixes and this dependency correction need fresh exact-head Host/Android CI before phone acceptance. PR #21 remains draft/unmerged.
- Phase 11 intermediate `42ae9b6`: Host `48977914874` and Android `48977914839` succeed; 175 sanitizer cases pass. Actual editor GPU image reviewed against the numbered reference. Remove redundant standalone docking chrome only for the embedded shell, add original toolbar icons/readable titles and preserve console input/Run in IME-sized viewports. Final changed-head CI and phone acceptance remain pending.
- Phase 11 startup review: recreate panel editors after loading saved settings/shortcuts, synchronize reflected inputs after restart/undo and apply settings forms atomically on Save. Snapshot storage uses aligned unique ownership. Session workspace is now `/data/user/0/ai.antigem/files/home/projects/LSG-ENGINE-phase11`; original dirty Phase 10 worktree is untouched. Fresh exact-head CI and phone acceptance remain required.
- Phase 11 initial `e1a8077`: Android succeeds; Host compiles but one actual-input UI case fails in regular/ASan tests because the control diagnostic map resolves closed-menu Undo/Redo. Fix visible-candidate lookup, keep the input assertions, and add compact chrome, idempotent panel opening, log colors/live categories and a real Vulkan/GLES editor image comparison. Final exact-head CI and phone acceptance remain pending; draft PR #21 is open/unmerged.
- Phase 11 (2026-12-12): separate EditorFramework module adds empty editor chrome, extension points, shortcut editing/persistence, reflected transactions/history and counted GC roots, filtered log/console, scoped settings, autosave/recovery, modes and asset toolkit base. Android entry: `lsg.renderer=editor`, after DOCKING in the UI cycle. Host/ASan regressions are manually registered. Exact pushed-head Host/Android CI and phone visual/input/restart/lifecycle acceptance remain pending; see `Docs/Phase11Validation.md`. No Phase 12 work or merge authorization. Original Phase 10 worktree and its uncommitted changes are preserved.
- User confirmation (2026-12-12): accept Phase 10 as complete based on the implemented workspace, green implementation CI and passing core phone acceptance. This supersedes earlier phase-closure blockers below. Keep the observed right-edge swipe failure, remaining manual phone matrix and unavailable hardware checks as documented follow-ups; no new fix or additional test pass is claimed. Phase 11 is next but has not been requested or started. PR #20 remains draft/unmerged; completion acceptance does not authorize merging.
- Phase 10 verification (2026-12-12), implementation `3b47326677117d179248a5f6b090749227a4ad91`: user authorized phone testing in this chat. Installed debug/test APK hashes match green CI. `Phase10DockingDeviceTest` passes in 31.454 s: Outliner-bottom, Details-floating, workspace generation 1→2 restore, twenty fresh-frame lifecycle cycles, zero RHI errors and 2,285 bright header pixels. Manual floating move/resize and force-stop cold restart pass (PID 5058→7791, identical JSON). Phone/Tablet preset, left-edge swipe, right-tab tap and drawer checks pass, but manual right-edge swipe does not open Details; root cause unconfirmed. Diagnose/retest that before full closure; smaller-viewport/full manual matrix and unavailable tablet/peripheral checks are not claimed. Evidence: `Docs/Phase10Validation.md`, `Docs/Evidence/Phase10-3b47326.txt`, `/sdcard/Download/lsg-phase10-3b47326/`. PR #20 remains draft/unmerged; no Phase 11 work. This supersedes older phone-authorization/pending notes below.
- Phase 10 `3b47326677117d179248a5f6b090749227a4ad91`: exact Host `48967590436` and Android `48967590430` both succeed. Verified 1,026 host passes/one ASTC capability skip, two stress/three overlay, 155 ASan/LSan including 18 docking, 37 Android unit passes and zero Vulkan/GLES docking image differences. CI debug/test ZIP digests match GitHub and extracted APK hashes are recorded in `Docs/Phase10Validation.md`; files are staged at `/data/user/0/ai.antigem/files/usr/tmp/opencode/phase10-3b47326-apks/`. No phone pass or phase-complete claim yet. Need current-chat user authorization under the AntiGem app-context Shizuku/ADB/root rule before installing and running `Phase10DockingDeviceTest`. Tablet/peripheral checks remain unavailable per user device inventory. PR #20 stays draft/unmerged.
- Phase 10 implementation `3b47326677117d179248a5f6b090749227a4ad91`: exact Host `48967590436` succeeds. Logs confirm 1,026 passes/one host ASTC capability skip, two stress/three overlay cases, 155 ASan/LSan passes including 18 docking cases and zero docking Vulkan/GLES pixel differences. Matching Android `48967590430` and physical-phone acceptance pending. Draft PR #20 remains unmerged; no Phase 11 work.
- Phase 10 `3145efe`: Host workflow `48967170005` succeeds after the drawer/menu fix. Later GPU comparison and native restart-generation changes require final exact-head Host/Android verification. Restart instrumentation now requires a new native workspace generation, preventing stale snapshots from satisfying restore acceptance.
- Phase 10 follow-up on `feature/phase-10-docking`, draft PR #20: add actual Vulkan/GLES docking pixels and restored-geometry comparison; keep floating title movement over dock centers floating, with edge drops docking. Use weak overlay callbacks and enforce serialized output size. Exact final commit CI and matching APK phone acceptance remain required. App-context rule requires the user to request Shizuku/ADB/root access before any such device access in this chat.
- Phase 10 `0fd04c0`: Android workflow succeeds. Host and sanitizer compile/run; only drawer outside-click dismissal fails because a background tab header starts a drag before dismissal. Move dismissal ahead of background chrome. Add scrollable short-phone menus, stable visible host state (avoid per-frame visibility churn), proper side-panel/floating painter ordering and a short-menu regression. Fresh CI required.
- Phase 10 review: 16 docking host regressions now include live split/resize cancellation rollback, floating input occlusion and atomic restart persistence. Rotate collapsed side labels, show active-tab underline, enforce manager game-thread publication and forward Android mouse secondary state. Both fresh workflows for `0fd04c0` are running; the follow-up review changes need their own pushed-head verification.
- Phase 10 initial CI `8f3ff05`: Host and Android both stop at the same demo-label `const char*` → `TAttribute<std::string>` conversion. Explicit `std::string` fixes it. Add physical-device instrumentation and floating-window occlusion/resize coverage before fresh exact-head verification.
- Phase 10 (2026-12-12): tab registry, dock tree/wells, split handles, tab dragging, floating windows/move/resize, context/Window menus, nomad registration, modal focus isolation, bounded toasts, left/right edge panels, Content Drawer and phone/tablet/mode defaults are implemented in LSGSlate. Android UI demo cycles GALLERY → DOCKING → CUBE; `lsg.renderer=docking` selects it directly and app-private `EditorLayout.json` restores on native-loop startup. Host regressions are manually registered in `SlateDockingTests.cpp`. CI and physical-phone done-when evidence are pending; do not start Phase 11 or claim full completion yet. Cleanup PR is merged into main, superseding its old pending note below.
- User correction (2026-12-12): remove premature Phase 34, restore the accepted Phase 9 gallery and resume roadmap order with Phase 10 next. Replacement branch: `fix/remove-premature-phase-34`; supersede draft PR #18. No GameUI/UIDesigner modules, Android designer entry points or Phase 34 tests/evidence are included. Keep the independent official-Ubuntu CI dependency helper to avoid the observed third-party feed HTTP 403. Exact pushed-commit Host/Android verification is pending. Do not start Phase 10 as part of this cleanup. Historical checkpoints below describe earlier work and their old merge instructions are superseded.
- Phase 9 accepted for `15cb5dbbe20d3127410a57e5b503e9da8ea65156`: exact Host `48890551601` and Android `48890551520` succeed, 1,007 host passes plus one ASTC capability skip, two stress/three overlay, 137 sanitizer (37 Slate) and 37 Android unit passes. Verified installed APKs pass multilingual/twenty-surface/density/100–200% phone case in 34.364 s and twelve real tree swipes/resume in 41.495 s: mean 60.9167 FPS, minimum 60, eight reused live rows, retained offset 1445.6 and zero RHI errors. Original thresholds unchanged. See `Docs/Phase9Validation.md`, `Docs/Evidence/Phase9-15cb5db.txt`; evidence is `/sdcard/Download/lsg-phase9-15cb5db/`. Keep PR #17 and #16 unmerged; Phase 10 remains unstarted. Earlier checkpoint/pending notes below are historical and superseded by this acceptance.
- Phase 9 `afe91e7` Host/Android pass (1,007 host cases, 137 sanitizers, 37 Android unit cases). Rendering/density/scale phone case passes in 34.18 s; scrolling reaches all twelve swipes but fails at mean 58.75/min 55. Stage timings identify 9–12 ms serialized fence waits. Rotate two independently fenced renderer/command/atlas/instance slots and retest unchanged criteria. Failed reports remain under `/sdcard/Download/lsg-phase9-afe91e7/`.
- Phase 9 `5ef4f4a` passes both workflows and phone multilingual/twenty-surface/density/100–200% checks (33.351 s), but scrolling startup fails at 41 FPS/19.872 ms. Replace per-draw GLES push UBO overwrites with aligned immutable snapshots uploaded once per submission; remove the redundant pre-gallery default clear and record layout/wait/batch/submit/present timings. Retest unchanged thresholds; preserve failed evidence at `/sdcard/Download/lsg-phase9-5ef4f4a/` (old Phase 8 exports there are stale, not a new pass).
- Phase 9 final phone suite now checks actual density and 100/150/200% scale button input with screenshots and visible-tree assertions, in addition to multilingual pixels and twenty surface cycles. New exact-commit CI and phone results pending.
- Phase 9 completion: replace FreeType's ASan-failing outline-overlap SDF path with normal bitmap rasterization followed by bitmap SDF. Include pending buffer/descriptor reuse and flat quad varyings; verify both exact-commit workflows and unchanged phone acceptance before closure.
- Phase 9 intermediate UBO phone case passes in 29.26 s, but the gallery scroll case cannot initialize at 59+ FPS (last sample 51 FPS, 13.028 ms CPU). Reuse retired instance buffers/descriptors and eliminate fragment-stage UBO reads via flat varyings; keep the unchanged scrolling threshold for the final retest. Evidence remains under `/sdcard/Download/lsg-phase9-19d51c6/`.
- Phase 9 phone smoke with the UBO renderer now presents the gallery. Visual review exposed overlapping-contour SDF artifacts and Noto Sans SC's default weight 100; enable SDF overlap handling and choose normal weight 400 before shaping. Revalidate final CI/images/phone after this change.
- Phase 9 `19d51c6` Host build exposed an ambiguous `FColor` name in the new GPU test (Core byte color versus Slate float color). Qualify the Slate type; renderer code compiled. New exact-head verification is pending.
- Phase 9 phone blocker on `864d04e`: both workflows pass, but the exact CI APK cannot present the gallery on Mali-G57 because its vertex-stage SSBO limit is zero. Replace shared instance storage with 64-quad/10 KiB UBO chunks; add cross-chunk GPU pixel checks. Original phone failure is preserved at `/sdcard/Download/lsg-phase9-864d04e/Phase9RenderingDeviceTest.txt`. Rebuild and phone acceptance remain pending.
- Phase 9 completion continuation: reviewed the pending icon-atlas band fix and disjoint-cell regression. Host tests for `5064d96` succeeded; the final implementation will be pushed and both workflows checked before matching APK installation and user-authorized Shizuku phone acceptance. Reference screenshots are available locally in `Docs/UI reference image/` for visual comparison only.
- Intermediate Phase 9 `98e00c2`: Android workflow `48878640999` passed; regular Host GPU parity passed at mean channel error 0.00000190735/255 with zero bad channels. Overall Host remained red due to a wrong font-test assumption and GPU selection in the sanitizer-only environment; both are corrected in the continuation. Final pushed-head CI and physical-phone acceptance remain pending.
- Phase 9 CI review: first Host build compiled but reported popup geometry/Inter ligature/fallback space regressions; corrected tests and run segmentation. Android exposed an adapter method/member collision, now corrected. Shared GPU parity and real stencil paths are added; final exact-commit workflows and phone evidence remain pending. PR #17 is a draft stacked on #16.
- Phase 9: implement shared instanced RHI rendering, SDF glyph pages, FreeType/HarfBuzz/SheenBidi shaping and fallback, theme tokens, original vector icons and Compact/Touch density. Fonts are fetched at a pinned Google Fonts revision by CI. New tests are registered manually. See `Docs/Phase9Validation.md`; do not claim completion before matching Host/Android CI and physical-device visual acceptance.
- Progress summary cleanup: `LSG_PROGRESS.md` now leads with Phase 8 complete and verified, pending integration into main and Phase 9 unstarted; older completed-phase details remain in their completed milestones and validation records.
- Phase 8 accepted for `2b987431ee8a7ef538a249904ab8a43195de576d`: Host run `48872223761` and Android run `48872223570` succeed. Logs confirm 991 host passes with one ASTC capability skip, two stress/three overlay, 123 ASan/LSan (23 Slate), and 37 Android unit cases. All required widgets are in the gallery. Phone acceptance passes in 34.448 s: 5,000 expanded rows, 12 actual swipes at 60–61 FPS (mean 60.6667), seven reused row widgets, fresh-frame pause/resume with retained scroll and actual compositor text. ZIP/install/export hashes match. Evidence: `Docs/Phase8Validation.md`, `Docs/Evidence/Phase8-2b98743.txt`. Keep PR #16 unmerged and Phase 9 unstarted. Prior Phase 7 stop/unmerged notes below are historical; PR #15 merged before Phase 8.
- Phase 7 closure (`81fdc7ff31122591277ee4c923b6c1c2b906569a`): both exact-commit workflows pass; artifact ZIP digests and installed app/test APK hashes match CI. Host: 968 pass, one ASTC capability skip, two stress/two overlay and 100 sanitizer passes; Android unit: 33 pass. Phone: two strengthened cases pass in 17.548 s, actual red pixels, exact repair, Vulkan/GLES rotation 1→3 and automatic fallback. Three-pass 512x384 parity mean RGB is 0.000011867947048611111/255 with zero bad pixels; phone Post pixels match the CPU reference with zero maximum channel error. Full evidence and hashes: `Docs/Phase7Validation.md`, `Docs/Evidence/Phase7-81fdc7f.txt`. MeshBase is LitCube; UI is compile/reflection tested. Keep PR #15 unmerged and Phase 8 unstarted. Older pending Phase 7 notes below are historical and superseded.
- Current phone validation (`915aaa1`, 2026-12-11): matching green CI APKs installed with verified hashes; 967 host tests pass with one ASTC capability skip, two stress/two overlay cases pass, 33 Android unit cases pass. Phone suite passes two cases in 18.245 s: both backends' live edits/error banners/exact repair, 512x384 parity (mean RGB 0.0000152587890625/255, zero bad pixels), injected automatic fallback and actual Vulkan/GLES rotation 1→3. All 16 evidence files were recovered after the script's zero-byte export and source/export hashes verified; original report retained. Evidence: `/sdcard/Download/lsg-phase7-915aaa1/`; see `Docs/Phase7Validation.md`. Stop here before user-defined Step 5 (scene texture, real Fullscreen/Post passes and Vulkan/GLES image test); do not merge PR #15 or start Phase 8. Older pending runtime/device notes below are historical and superseded by this checkpoint.
- Runtime phone checkpoint (`fe68f26`, 2026-12-11): both workflows succeeded; installed APK hashes match downloaded artifacts. Phone instrumentation passed two cases in 12.302 s, including live source edits on both backends, compile failure/recovery, fixed-time 512x384 parity (mean RGB 0.000015258789/255, zero pixels above 16/255), fallback and GLES actual rotation 1→3. Screenshot capture raced compositor presentation; strengthen screenshot red-pixel assertion and add Vulkan rotation before closing acceptance. Evidence: `/sdcard/Download/lsg-phase7-runtime-fe68f26/`. PR #15 remains unmerged.
- Runtime license follow-up: add glslang C API's separate BSD-2-Clause notice to both APK variants; runtime dependencies remain permissive. Ancillary development scripts in upstream's full license bundle are not run or shipped.
- Runtime review follow-up: SPIRV-Cross push blocks must use the reflected struct name rather than instance name for GLES UBO binding; fix this and glslang program-before-shader destruction, with a push-block-name regression. First runtime Android APK workflow succeeded; final matching Host/Android verification still pending.
- Phase 7 acceptance tooling (2026-12-11, execution pending): add fixed-time phone RGBA capture, shader edit/error/repair and orientation/fallback instrumentation. First runtime Host CI failed on glslang 14.3's missing cstdint include; scoped upstream-target workaround added. No new phone pass or complete Phase 7 claim. See `Docs/Phase7Validation.md`.
- Phase 7 runtime implementation (2026-12-11, CI pending): add linked glslang/SPIRV-Cross compiler, bounded async worker, transactional cube reload, persistent driver/source/layout-keyed GLES program binaries and debug SHADER editor/red diagnostic banner. Add reflected fullscreen/UI/mesh-base/post shader programs and regressions. Runtime editing uses expanded flat shader snapshots in `files/shaders`; incompatible descriptor/push ABI edits preserve the current pipeline. Build and phone acceptance remain unverified; keep PR #15 unmerged.
- Phase 7 runtime design (2026-12-11): selected statically linked glslang C API and SPIRV-Cross C API, async CPU compilation with transactional game-thread pipeline publication, driver/source/layout-keyed GLES program binaries and reflection validation. See `Docs/Phase7RuntimeDesign.md`. Implementation and phone acceptance remain pending; PR #15 stays unmerged.
- Phase 7 testing (2026-12-11): verified the exact installed `5cacc23` CI APK on RMX3785 / Android 15 through user-authorized Shizuku. Explicit GLES 3.2 shared cube renders at 2400x1080; 35 foreground samples after startup average 60.89 FPS (59–63), all errors zero. Isolated 20 Home/resume cycles pass with the same PID, 19 GLES recreations and 42 zero-error samples. GLES/input/Vulkan/GLES switching renders all screens. Actual orientation change, automatic fallback and fixed-time phone image comparison remain pending. Current-commit evidence confirms 961 host, two stress, two overlay, 100 sanitizer and 33 Android unit tests pass; one host ASTC capability skip remains. Six shader preprocessor regressions also pass locally. Full phase completion is blocked by unimplemented runtime async compile/cache/live reload, error banner and global shader/layout work. See `Docs/Phase7Validation.md`; keep PR #15 unmerged.
- Phase 7 continuation (2026-12-11) adds `LSGRHIGLES` on a platform-owned current EGL 3.2 context, deferred graphics/transfer commands, resources, reflected shader binding names, push-constant UBO mapping, fences and a texture-backed blit/present swapchain. Android automatic fallback uses the shared cube; `lsg.renderer=gles-cube` forces it and `gles` retains input diagnostics. Implementation `f231143` passed both workflows: 961 host tests, six Vulkan/GLES image comparisons and 20 EGL surface replacements pass; one Vulkan ASTC capability skip remains. See [validation evidence](Docs/Phase7Validation.md). Phone acceptance, runtime async compilation/cache/reload and the global shader library remain open. PR #15 stays unmerged.
- Initial Phase 7 shader tooling at `60eabb7` passed [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48802416229) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48802416258), including SPIR-V/GLSL ES/reflection/permutation validation. This is the baseline for the GLES continuation, not evidence for the new backend.
- Phase 3 phone validation complete (2026-12-11): saved reports for artifact `af049e3` confirm 893 Core tests and 2 stress tests PASS, full Release benchmark exit 0 and combined `RESULT: PASS`. The complete 38-row benchmark table and evidence are in [phone verification](Docs/PhoneVerification.md). Memory allocation and async file read remain performance follow-ups. PR #14 is authorized to merge after Host tests and Android APK succeed for the new documentation commit. Engine/test/benchmark logic is unchanged; see [device Core tools](Docs/DeviceCore.md).
- Phase 6 logging follow-up on `fix/phase6-logs`: cache load/none/rejection diagnostics and selected GLES message only; host log regression added. GitHub Actions verification pending; keep the PR unmerged.
- Phone scene-switch test also fails: INPUT/CUBE taps leave a black native rendering area in inspected screenshots; investigate activity/renderer recreation before accepting Phase 6.
- Latest testing: see `Docs/TestingReport2026-12-11.md`. Fresh Host tests and Android APK passed for `17dbb9ca`. Phone Vulkan/ASTC cube and zero-error samples are observed. Full input retest: two passed, three failed (tap, Unicode snapshot, mouse scroll), one OEM gesture skip; isolated Unicode passed. Strict FPS and complete Vulkan lifecycle/pre-rotation acceptance remain open.
- Continue with the phone acceptance matrix in `Docs/Phase6Validation.md`, using the debug and device-test APKs from the same green commit. Vulkan cube, sustained 60 FPS, device validation errors, ASTC sampling, pre-rotation, warm cache restart and Android surface/lifecycle checks are pending.
- Retest the preserved Phase 5 GLES diagnostics via the debug INPUT/CUBE switch or `lsg.renderer=gles`; its six device cases have not been rerun for Phase 6. Phase 5 tablet/stylus/physical peripherals remain pending.
- Keep the follow-up PR for `feature/phase-6-rhi` open and unmerged. PR #7 was merged externally during this session; its main history is integrated, and the remaining fixes belong to the follow-up PR. Do not start Phase 7 automatically.
- Confirm Host tests and Android APK for the current pushed HEAD with `gh run list --limit 3 --json status,conclusion,name`; the code verification record below identifies the tested implementation.

## Phase 6 implementation and verification
- RHI devices, ordered graphics/transfer/compute queues, RAII resources, descriptors, pipelines, command lists, fences, barriers, ASTC formats, GPU timestamps and debug markers are implemented. Queue types share one Vulkan graphics family; compute is exposed only when that family supports it.
- Vulkan 1.1 uses VMA, persisted cache envelopes with bounded size/checksum/device/driver/ABI/layer/UUID checks, build-time SPIR-V, debug-only Khronos validation with synchronization checks, swapchain pre-rotation, native-window retention and surface/synchronization recreation. Android selects a supported D32/D24/D16 depth target.
- The render graph schedules producer/consumer versions, culls unused passes, aliases compatible physical resources across disjoint lifetimes and inserts state/write barriers. Two frame slots retain separate cube depth targets, UBOs, graphs and timestamp queries until their fences complete.
- Code `afa9d82`: [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48616222919) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48616222903) succeeded. Host log: 954 Core/RHI tests passed; one ASTC upload case skipped because Lavapipe lacks ASTC; both object stress tests and both GLES rendering tests passed. Real Vulkan cube/readback, aliases, queue/fence reuse, cache round-trip and 20 XCB surface detach/recover cycles pass with zero validation errors. Shader SPIR-V validation, object ASan/LSan and Release benchmarks passed.
- Android XML: 33 tests, zero failures/errors/skips, including eight Unicode/Backspace cases. CI builds debug, device-test and signed release APKs, verifies validation is present only in debug, and packages upstream license notices. This does not claim a new phone test run.

## Previous phase verification
Phase 2 shell closure (2026-12-10): the SAF bridge imports a picked document
into `files/imported`, exports editor text through `ACTION_CREATE_DOCUMENT` and
persists a document-tree grant; native and Java crash handlers write bounded
reports below `files/crash` and replay the previous one at startup; the app
starts on a splash theme and has debug, release and profile build types. CI now
builds a signed release APK. Trigger and limits are in [Android shell](Docs/AndroidShell.md).
Device validation continuation (2026-12-10): installed APK SHA-256 matches the
CI artifact for `76f8d02` (same input implementation as `f1f0e96`). Agent observed
60–61 FPS, drag end, ACTIVE 0, STALE 0 and Latin Backspace on RMX3785 / Android 15.
Add a debug-only locked native snapshot and six physical-device instrumentation
tests for gestures, Unicode/JNI, clipboard/Back/haptic requests, injected device
mapping and 20 Home/resume/landscape cycles. CI builds the test APK; execution
results are pending. Injected events do not certify tablet or physical peripherals.
Device access checkpoint (2026-12-10): user authorized Shizuku testing;
`rish -c 'id'` succeeded with `uid=2000(shell)`. Shell access is verified;
app input, FPS, IME/layout and peripheral acceptance remain pending.
Follow-up review: focused key dispatch and soft-IME DEL bypass GameActivity and
reach the real editable. Robolectric regressions on API 28/35 cover Latin/Hindi,
emoji, selection, composition and surrounding-text deletion. Native layout
reserves the header, actual editable bottom and footer; three host regressions
cover density/insets and small IME viewports. `DEVICES` was a processed-event
counter, now named `PLATFORM EVENTS`; layout control messages are excluded.
Follow-up code `f1f0e96` passed [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48506221156)
and [Android editable tests + signed APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48506221134).
Android XML confirms 8 tests, zero skipped/failures/errors across API 28/35.
No new hardware pass is claimed; actual phone Backspace/layout retest is pending.
User authorized completing all Phase 5 work on 2026-12-10. Work remains on
`feature/phase-5-input`; no merge has been requested. The old Batch A stop is
superseded. Batch B adds keyboard/mouse/gamepad/hover events, real Android IME
composition/selection, clipboard/haptic diagnostic controls, system Back,
device hotplug, memory and thermal events, and priority action/axis contexts.
Nine regressions cover mapping edges, repeat, priorities, dead zones, cancellation
and Hindi/emoji/NUL/malformed-surrogate text conversion. First Batch B commit
`ac0ed5b` passed Host tests, object ASan/LSan, benchmarks and signed Android APK;
Final code `bfb7852` passed [Host tests, object ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48503963884)
and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48503963889).
Queued system notifications wake the paused native loop; device reconfiguration
also resets mouse button history.
Build only on GitHub Actions. The phone instrumentation suite is green on the
RMX3785 device (commit `27873af`, `OK (6 tests)`): tap/double-tap/hold/drag,
pinch/rotate/two-finger swipe, Unicode editing/backspace, clipboard/Back/haptic
requests, injected mappings and 20 pause/resume plus landscape cycles at 60/61 FPS.
The OEM gesture monitor cancels three-finger streams before native recognition,
so that single hardware case is an environment skip; tablets, stylus and physical
peripherals remain open. Core startup log observed on the phone.
Batch A adds `LSGPlatform`: window/surface snapshots, density/safe areas, raw
multi-touch with pressure/tilt, all eight gesture types and a bitmap diagnostic
overlay. Platform-independent gestures/window metrics have host tests.
Phone validation is recorded in [test steps and matrix](Docs/Phase5InputValidation.md).
Batch A [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48496857103)
and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48496857286)
passed for code commit `3921fe7` (21 new platform/gesture tests). Android discards
packets predating lifecycle cancellation. Batch A is at the phone-test checkpoint;
Phase 5 remains incomplete until its phone/tablet/peripheral hardware checks pass.
Phone screenshots confirm landscape overlay, 2400x1080, DPI 480 and safe-area
border, but show 12 FPS and RAW/GESTURES 0; the user reports no visible touch
response. Root cause: GameActivity 3.0.5 current eventTime is milliseconds,
while historicalEventTimesNanos is nanoseconds. The previous adapter treated
both as nanoseconds, rejecting live touches after lifecycle cancellation.
Fixes add explicit unit conversion with three host regressions, packet/stale
counters, a release marker lasting 0.75 s and one atlas-backed GL draw for
bitmap text/shapes instead of thousands of per-pixel clears. Host CI adds two
Mesa offscreen GLES tests for actual shader/atlas rendering, safe-area clipping
and resource recreation. Fix [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48500333216)
and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48500333134)
passed for `09a490f`, including all three timestamp and two offscreen rendering
regressions. The phone retest now passes through the instrumentation suite at
60/61 FPS; gestures are device-verified except the OEM-canceled three-finger
swipe. Batch B is implemented and its clipboard/Back/haptic and Unicode paths
are covered on the phone; physical peripheral checks remain open.
**Phase 4 is complete** (`339dad6` CI/stress/sanitizers). Android foundation fix
is merged into main as `b502120`; the user confirms the app runs landscape on
the phone. Core startup log observation passed on 2026-12-10. Fixed signing secrets
are configured and NDK r29 is pinned; see [signing setup](Docs/AndroidSigning.md).

## Completed milestones
- 11: editor shell/framework, extensible chrome, shortcuts, reflected transactions/history, log/console, settings/recovery, modes/toolkit base; exact implementation CI and core phone acceptance pass. See `Docs/Phase11Validation.md` for scope and follow-ups.
- 10: docking, tabs, floating windows and saved layouts; exact implementation CI and core phone acceptance pass. User accepts the phase as complete with documented swipe/manual-matrix follow-ups. See `Docs/Phase10Validation.md`.
- 9: instanced mobile-compatible Vulkan/GLES UI, brushes/clipping, SDF shaping/bidi/fallback, dark theme/original icons and density/scale; exact CI plus physical-phone visual/lifecycle/60 FPS acceptance complete. See `Docs/Phase9Validation.md`.
- 1: repository, tooling and docs, including the risk register and optional clang-tidy config.
- 2: Android skeleton (GameActivity, EGL/GLES3 clear screen and FPS); platform follow-ups: SAF document bridge, crash handlers, splash and release/profile builds implemented on `feature/phase-2-shell` and CI-green; minification and packaging remain Phase 36.
- 3.1–3.5: core types, assertions/logging, containers, hashing, strings, names and delegates.
- 3.6–3.8: math, GUIDs, clocks, timers, stat counters and allocators.
- 3.9–3.12: jobs, file systems, async I/O, config, console and command line. Host benchmarks recorded.
- 4.1: object identity, names, containment, packages and owning registry; CI green.
- 4.2: enum, struct, class and property descriptions; CI green (Host tests #33, Android APK #38).
- 4.3a: native class registration and property deduction, plus reflection markers for later code generation.
- 4.3b: HeaderTool generates explicit per-module registration from annotated headers; both workflows passed for `4487ece`.
- 4.4: class default objects and weak/soft references; both workflows passed for `804b810`.
- 4.5: reflected reference traversal and registry-local incremental mark-and-sweep, with child-before-outer destruction and 12 GC regression tests.
- 4.6: bounded little-endian readers/writers, tagged versioned object graphs, schema compatibility, staged load and atomic disk save; 21 regression tests added. Host tests and Android APK passed for `52ac495`.
- 4.7: `FJsonObjectArchive` adds deterministic readable JSON, strict bounded parsing, exact numeric conversion, Unicode escaping, binary-backed staged import and atomic file wrappers; 11 regression tests added, including truncated files and separate reflected-array/structural JSON limits. Host tests and Android APK passed for `843ee64`.

- 4.8: metadata annotation generation/accessors and a thread-local RAII modification handler; 8 C++ and 3 Python regression tests. Host tests and Android APK passed for `32f343a`.
- 4.9: 1M-object incremental GC stress and cross-API integration tests, separate stress CTest process, host log artifact and instrumented object-model CI job. Host CTest, 100 ASan/LSan tests, Release benchmarks and Android APK passed for `339dad6`; [validation scope and timings](Docs/ObjectModelValidation.md).

## Modules
- `LSGEditorFramework`: Phase 11 editor frame, extensible commands/chrome, transaction history, log/console, settings/recovery, modes and asset toolkit base. Depends on Core/Slate; runtime has no Editor dependency. API: `Engine/Source/Editor/EditorFramework/README.md`.
- `LSGSlate`: retained game-thread widgets, layout/cache/input/focus, popups, virtual views, commands and animation; shared instanced RHI brushes/clipping, SDF shaping/bidi/fallback, dark style/original icons and density/scale. Android's gallery uses two fenced GLES renderer slots; Vulkan/GLES GPU parity and phone acceptance pass. API: `Engine/Source/Runtime/Slate/README.md`.
- `app`: Kotlin Android shell; `app/src/main/cpp/main.cpp` provides the native entry point. Storage, crash and splash details are in [Android shell](Docs/AndroidShell.md).
- `LSGCore`: core runtime, jobs, I/O, config and console; `Objects` and `Reflection` implement Phase 4.
- `LSGPlatform`: platform-independent surface metrics and touch gestures; Android adapter/debug drawing in `app/src/main/cpp/AndroidInput.*`.
- `LSGRHI`: resources/queues/commands, render graph and the lit textured cube verification scene; `LSGShaders` embeds GLSL compiled to Vulkan 1.1 SPIR-V during the build.
- `LSGRHIVulkan`: Vulkan loader, VMA resources, pipelines/cache, validation, timestamps and Android/XCB swapchains. `app/src/main/cpp/VulkanCubeRenderer.*` owns the Android Vulkan scene and recovery loop.
- `LSGCoreTests`: host unit tests. Register sources by hand in `Engine/Source/Runtime/Core/Tests/CMakeLists.txt`.
- `LSGObjectModelStress`: separate CTest invocation of the stress/integration suite from `LSGCoreTests`.
- `LSGCoreBench`: Release benchmark executable; [benchmark log](Docs/BenchmarkLog.md).
- Android Core tools: [build, artifact and one-command device runner](Docs/DeviceCore.md); `LSG_BUILD_CORE_ONLY=ON` omits non-Core modules while retaining the existing Core/object test sources and CTest filters.

## Build and verification
Build only on GitHub Actions. Pushes to any branch trigger both workflows;
Phase 10 is user-accepted and PR #20 merged; Phase 11 is on `feature/phase-11-editor`.
Both workflows must succeed for the final pushed commit before any authorized merge.
Commands below describe the runners; do not run them on the phone.

- [Android APK](.github/workflows/android.yml): `gradle testDebugUnitTest assembleDebug assembleDebugAndroidTest assembleRelease` → `lsg-debug-apk`, `lsg-release-apk`, `lsg-input-device-tests-apk` and unit-test XML.
- [Host tests](.github/workflows/host-tests.yml):
  ```sh
   cmake -S Engine -B build -DCMAKE_BUILD_TYPE=Debug -DLSG_BUILD_INPUT_OVERLAY_TESTS=ON
  cmake --build build -j
   xvfb-run -a ctest --test-dir build --output-on-failure --timeout 300
  cmake -S Engine -B build-rel -DCMAKE_BUILD_TYPE=Release -DLSG_BUILD_TESTS=OFF
  cmake --build build-rel --target LSGCoreBench -j
  build-rel/Source/Runtime/Core/Benchmarks/LSGCoreBench --out=benchmark-log.md
  ```
  The Release benchmark log is uploaded as `benchmark-log-host`.
- Host tests also runs `object-sanitizers`: host Debug with `-DLSG_ENABLE_ASAN=ON -DLSG_BUILD_BENCHMARKS=OFF`, then selected object-model tests including 1M GC with AddressSanitizer/LeakSanitizer. Artifacts: `host-test-log`, `object-sanitizers`.
- Phase 4.6 verification (`52ac495`): [Host tests, including Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48483018447) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48483018405) succeeded. Real-device Core validation remains open below.
- Phase 4.7 verification (`843ee64`): [Host tests, including Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48485027846) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48485027896) succeeded.
- Phase 4.8 verification (`32f343a`): [Host tests, scanner tests and Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48486008990) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48486008957) succeeded.
- Check: `gh run list --limit 3 --json status,conclusion,name`.
- Phase 4.9 verification (`339dad6`): [Host tests, stress test, ASan/LSan and Release benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48487456234) and [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48487456362) succeeded. Sanitizers ran 100 tests from 12 suites with no memory errors or leaks reported.
- Android foundation verification (`c1ee7fc`, merged into main as `b502120`): [Host tests, ASan/LSan and benchmarks](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48492583094) and [signed Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48492583177) succeeded. Main `b502120` also passed both workflows. User confirms landscape launch on the phone; the startup log line was observed on 2026-12-10.
- Failure log: `gh run view <id> --log-failed | tail -n 150`.

## Known issues
- Phase 10: manual right-edge swipe did not open Details on the phone; side-tab tapping works. Root cause is unconfirmed. Smaller-viewport and full manual tab/menu/modal phone checks remain unrecorded; tablet/peripheral hardware is unavailable. These remain follow-ups after user acceptance, not passing test results.
- Phase 6 phone acceptance is open; XCB/Lavapipe proves the shared recovery path, while Android compositor/driver behavior and 60 FPS require device evidence. ASTC integration is a host capability skip and must be exercised on supporting hardware.
- RHI access and queue submissions use the game thread. Keep GPU resources and graphs alive until their submission fence signals; graph memory statistics estimate texel payload, excluding driver allocation padding.
- SAF triggers are debug-shell shortcuts; the editor does not call the bridge yet. Imports copy into app-private storage instead of exposing provider descriptors. Tree grants are persisted but no engine asset path uses them yet.
- Release builds are signed but not minified; packaging, AAB and R8 keep rules remain Phase 36. `profile` is not built in CI.
- Native crash frames are raw program counters (no symbols in the APK). Java crash reporting is not opt-in yet; the Phase 36 crash reporter will add consent.
- Phase 3 device validation is complete: 893 Core tests plus 2 stress tests passed on arm64; full Release benchmark results are recorded in `Docs/PhoneVerification.md`. Memory allocation and async file read need later profiling/optimization.
- Registry-owned object pointers expire on destruction; lifetime and path reads assume the game thread.
- Native pointer properties resolve classes lazily. Call the generated module registration function to retain static archive registrations.
- Weak references track lifetime on the game thread; soft references resolve a stored path in a supplied registry without loading assets or following renames.
- GC runs at game-thread safe points. Cancel before changing roots/links; registry mutations cancel automatically. External owners must root local targets. Budgets count objects, not elapsed time; there is no write barrier or automatic frame scheduling yet.
- Destructors run under the registry lock and must not reenter it or dereference other garbage. Local children are destroyed before their outers during sweep, subtree removal, clear and registry destruction.
- Binary snapshots include persistent objects from one registry. External/omitted strong references fail; maps and weak/soft properties are not reflected yet. Runtime flags are excluded: root loaded objects before GC. Load adds objects and rejects path/GUID conflicts. Register native classes before loading; use game-thread safe points. See [binary format and API](Docs/BinarySerialization.md).
- JSON shares binary graph limits and lifetime rules. Strings require valid UTF-8; integer-aware editors must preserve 64-bit tokens. Parsing and binary staging have separate allocation budgets. See [JSON format and API](Docs/JsonSerialization.md).
- The scanner handles directly declared members and function names only. Function invocation remains pending.
- Property hints do not enforce assignment/clamps. `Modify()` forwards pre-edit capture to a scoped handler; EditorFramework now supplies reflected snapshots/dirty state/history and counted external GC roots. Registry and schemas must outlive its history. Creation/deletion and identity changes are outside property transactions. See `Engine/Source/Editor/EditorFramework/README.md`.
- Keep `LObject`-derived virtuals inline: the core uses `-fno-rtti` but tests and tools use RTTI. First-party warnings are errors.

## References and next step
- [Design notes](Docs/DesignNotes.md): original decisions, full API inventory, historical validation and phase-specific limits.
- [Risk register](Docs/RiskRegister.md): roadmap risks and outstanding technical issues.
- [Master prompt](Docs/LSG_ENGINE_MASTER_PROMPT.md) and [simple progress](LSG_PROGRESS.md).
- [HeaderTool usage and supported grammar](Engine/Source/Programs/HeaderTool/README.md).
