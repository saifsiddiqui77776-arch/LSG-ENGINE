# Testing report — 2026-12-11

Tested implementation: `17dbb9ca2a223a4e4b240efe0f262c02a37f9b03`,
branch `feature/phase-6-rhi`. Builds ran exclusively on GitHub Actions.
Phone testing used user-authorized Shizuku on RMX3785 / Android 15,
Mali-G57 MC2, 2400×1080 logical render extent, DPI 480.

## Fresh automated runs

- [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48756545026): success. Core/RHI: 955 cases, 954 passed, one ASTC upload capability skip on Lavapipe. Separate object stress: two passed. Offscreen GLES: two passed. HeaderTool: three passed. SPIR-V validation and Release benchmarks succeeded.
- Object ASan/LSan XML: 100 tests, zero failures/errors; no sanitizer failure.
- [Android APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48756545191): success. XML: 33 tests, zero failures/errors/skips (eight editable, 16 storage bridge, four crash handler, five storage names). Debug, device-test and signed release APKs built; validation layer/license packaging check passed.

## Installed artifacts

Device APKs came from the earlier green Android run
[48617223551](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48617223551)
for the same exact commit. App and test APK were installed together.
The installed app SHA-256 matches the downloaded artifact:

```text
debug: 2502cb5e5c2948e22de48994b7180e7a162bfd279ee1fb80f637198441b3b629
tests: e86bf00511b40e4ee712f5e66ab4788a21b4422836f15071cc10a550e7cfc352
```

## Phone observations

- Vulkan startup reports `Mali-G57 MC2`, `validation=1`, `ASTC=1`, `timestamps=1`. Screenshot confirms the lit checkerboard cube. Logical extent is 2400×1080 and pixel extent 1080×2400 with `preRot=1`.
- Initial steady samples were 59–61 FPS, with finite GPU timestamps around 2.3–2.8 ms and `validationErrors=0`.
- A mixed startup/resume capture contains 120 samples above 10 FPS: average 60.37, range 31–77 FPS, GPU 1.071–3.345 ms, maximum validation error count zero. A second intended 65-second foreground capture contains only 24 samples, including startup; app focus was interrupted. These do not establish uninterrupted sustained 60 FPS acceptance.
- Twenty shell Home/resume/rotation requests completed, with the same PID at every checkpoint and a rendered cube screenshot after the final cycle. Physical rotation and surface recreation were not asserted per cycle; the final ring-buffer dump retains only one recovery and transform 1. Full Vulkan lifecycle/pre-rotation acceptance remains open.
- Private pipeline cache is 5,137 bytes before/after the loop and after cold restart; cube renders after cold restart. No cache rejection appears in the retained restart logs. Successful cache import has no explicit log marker, so persistence/restart is observed but cache acceptance is not directly proven.
- Initial six-case input instrumentation run had one failure in `unicodeSelectionCompositionAndBackspaceCrossJni`: Java editable deletion succeeded, but the native UTF-8/selection snapshot timed out with zero text state and paused rendering. Isolated repeat passed in 4.215 seconds. This is an intermittent device-test failure; do not report the initial suite as green.
- Full raw-output retest took 132.498 seconds: two passed, three failed, one assumption skip. Clipboard/Back/haptic request and twenty GLES pause/resume/landscape cycles passed. Tap recognition, Unicode native snapshot and injected mouse scroll failed. The combined multi-touch case was skipped when the OEM gesture monitor canceled its three-finger stream. These results establish an unstable device suite; the cause has not been isolated to engine behavior, test synchronization or foreground/system interference.
- Scene-switch check: after a fresh Vulkan launch, four INPUT/CUBE button taps were captured two seconds apart. Inspected captures after taps one and four show a black native render area with the Android scene button still visible (CUBE and INPUT respectively). Scene-switch acceptance fails; the renderer/activity recreation path needs investigation.

## Remaining scope

Strict sustained FPS, complete Android lifecycle/pre-rotation evidence and explicit warm-cache acceptance remain open. INPUT/CUBE switching failed the screenshot check. Phase 3 arm64 Core tests/benchmarks are not packaged in the current APK/workflows and were not executed. Tablet/foldable, stylus, physical keyboard/mouse/gamepad and haptic sensation require hardware observations. No Phase 7 work or merge is part of this test run.
