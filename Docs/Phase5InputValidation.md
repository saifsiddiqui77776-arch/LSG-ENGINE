# Phase 5 input validation

## Batch A checkpoint

Branch: `feature/phase-5-input`, based on merged main `b502120`.
Build only on GitHub Actions. Never merge this branch without the user's request.
User authorized full Phase 5 continuation on 2026-12-10. Batch B is implemented;
code `bfb7852` passed Host tests and signed APK CI. The hardware matrix below
must pass before declaring Phase 5 done.

### Phone procedure

1. Download `lsg-debug-apk` from the **Android APK** run for this branch's latest
   commit. Install `app-debug.apk` over the existing signed app and launch it.
2. Landscape screen should show FPS, DPI, dimensions, a green safe-area border,
   raw event count and gesture history. Text must avoid the cutout/nav area.
   Rotate to the other landscape side; dimensions/insets should refresh.
3. Tap once: `PACKETS` and `RAW` must increase, a yellow release marker should
   remain for 0.75 s, and history should show `TAP END`. `STALE` must not increase
   for normal new touches. Tap twice nearby within 0.3 s: `DOUBLE TAP END`.
   Hold still for over 0.5 s: `LONG PRESS BEGIN`, then `END` on release.
4. Drag one finger beyond 12 dp: `DRAG BEGIN/UPDATE/END`. Cross follows the
   finger, with a stable ID. A moved finger returning to its start must not tap.
5. Place two fingers, spread/close them: `PINCH` with scale above/below 1.
   Twist: `ROTATE` with signed radians. Both may appear together.
6. Move two fingers together at least 40 dp: `2 FINGER SWIPE`. Repeat with three
   fingers: `3 FINGER SWIPE`. An OEM's three-finger screenshot gesture can
   intercept this; temporarily disable that shortcut in system settings if needed.
7. Lift fingers in different orders, add a finger mid-drag, cross fingers, then
   start again. IDs must remain stable and no false tap/hold should follow multi-touch.
   Touch contacts and `ACTIVE` count must return to zero on release.
8. While holding/dragging, go Home and return, lock/unlock, open/close transient
   system bars, then repeat background/foreground and landscape-side changes
   for 20 cycles. No stuck touch/hold, crash or drawing with a destroyed surface.
   Surface generation increments only when the native surface is recreated.
9. If supported, use a pressure/tilt stylus: `P`, `T`, `O` and `TOOL` rows should
   match contact changes. Unsupported tilt can stay zero; pressure may be fixed
   on ordinary capacitive fingers. Stylus hover belongs to Batch B.
10. Optional startup-log observation remains pending until the actual
    `LSGCore successfully linked with Android application` line is seen.

On 2026-12-10, the user authorized Shizuku testing. The agent ran
`rish -c 'id'` and received `uid=2000(shell)`, confirming shell access.
This connectivity check does not validate app input, rendering or peripherals.

## Validation status

| Check | Status |
| --- | --- |
| Shizuku shell connectivity | Verified by agent on 2026-12-10: `rish -c 'id'` returned `uid=2000(shell)`; app acceptance tests still pending |
| Phase 4 foundation landscape launch | User confirmed; fix merged to main `b502120` |
| Core startup log observation | Pending |
| User's first Batch A phone feedback | Landscape bitmap overlay/DPI/safe border visible; 12 FPS, RAW/GESTURES 0 and no apparent touch response. Gesture validation failed/pending fix retest |
| Motion time fix and atlas batch | Code `09a490f`: [Host tests](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48500333216) and [APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48500333134) passed, including 3 timestamp and 2 offscreen GLES regressions, ASan/LSan and benchmarks. Phone touch response and FPS retest pending |
| Batch A Host tests and signed Android APK | Passed code commit `3921fe7`: [Host](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48496857103), [APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48496857286); 21 new platform/gesture tests; ASan/LSan and benchmarks also passed |
| Android buffered-packet lifecycle guard | Included in `3921fe7`; CI passed, device validation pending |
| Batch A phone gestures, DPI/safe areas, lifecycle | Pending user phone test |
| Tablet / foldable / split-screen | Pending hardware test |
| Stylus pressure / tilt | Pending compatible hardware test |
| OTG/Bluetooth keyboard and mouse | Implemented and CI green; hardware test pending |
| Gamepad / stylus hover | Implemented and CI green; hardware test pending |
| Batch B services, input mapping, memory/thermal callbacks | Code `bfb7852`: [Host](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48503963884) and [APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48503963889) passed; hardware checks pending |

Phase 5 is not device-validated or complete at the Batch A checkpoint.

## Batch B procedure

Follow-up acceptance (pending hardware): open IME, enter Latin, Hindi and emoji;
press Backspace and verify actual editable text and selection change without
surrogate fragments. Select mixed text and delete; test composed Hindi and
repeated Backspace. API 28/35 Robolectric tests cover the Android editable paths,
not a physical keyboard/IME pass. Header must remain above the text box, and
diagnostic rows must stop before the footer, including IME resize and floating
keyboards. `PLATFORM EVENTS` counts processed key/button/axis/pointer/hover/text/
Back/memory/thermal/device events, not connected devices; multiple text snapshots
per edit are expected. Raw touch samples have their separate RAW counter.

Follow-up code `f1f0e96` verification: [Host](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48506221156)
and [Android tests/APK](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/48506221134)
passed. Android artifact XML reports 8 cases on API 28/35, no skipped tests,
failures or errors. This is framework test evidence, not physical IME validation.

1. Attach OTG/Bluetooth keyboard and mouse. Press A/D together and separately:
   MOVE should show -1/0/+1 and return to zero on release. Enter maps to ACCEPT.
   Repeats must not create new pressed edges. Mouse movement, buttons, wheel and
   horizontal scroll show device events. Right click must report button 2.
2. Attach a gamepad: left-stick X maps to MOVE with a rescaled 0.15 dead zone;
   A maps to ACCEPT. Disconnect while holding input, then reconnect; no stuck values.
3. Hover a stylus without touching: HOVER events show position/tool/pressure/tilt;
   contact still goes through the raw touch/gesture stream.
4. Tap IME in the footer (or F2). Type Latin, Hindi and emoji, compose a word,
   select text, replace it, backspace and finish composition. The actual editable
   displays Unicode. Native TEXT diagnostics show UTF-8 byte count and UTF-16
   selection/composition ranges; the bitmap diagnostic font itself is ASCII only.
5. Back first dismisses the editor/keyboard. Back again reports BACK in native
   diagnostics. Test both Android button navigation and gesture navigation.
6. COPY copies editor text (or a diagnostic string); PASTE imports clipboard
   text into the editable. HAPTIC requests system-respecting feedback and reports
   availability. No clipboard reads happen in the background.
7. Background/foreground with keys/buttons held: mappings reset. Unplug devices
   and change device settings: DEVICE notifications report add/change/remove.
8. Observe thermal status on API 29+ (older versions show -1 = unavailable).
   Observe memory warnings when Android sends them. Do not heat the device
   deliberately. Queue overflow resets held inputs instead of retaining them.

Hardware steps remain pending until observed on phone, tablet and peripherals.

## First phone feedback: touch and performance correction

The pinned GameActivity 3.0.5 Java `processMotionEvent` forwards
`MotionEvent.getEventTime()` (milliseconds) unchanged into native `eventTime`.
Its historical array explicitly supplies nanoseconds. Treating current time as
nanoseconds placed live touches before the monotonic lifecycle cutoff, so the
adapter dropped them and RAW stayed at zero. `FAndroidMotionTime` now encodes
both conversions explicitly, with three host regressions exercising tap, drag,
hold and pre-cancellation rejection on a realistic uptime timeline.

The original font renderer issued a scissored GL clear for every lit bitmap
pixel, causing thousands of GL operations per frame even when idle. It now uses
one 256x8 R8 atlas, a bounded vertex buffer and one GL draw for all diagnostic
text/shapes. Two host Mesa offscreen tests compile/link the real shaders, read
back glyph/shape pixels, verify safe-right clipping and recreate GL resources.
Actual device FPS improvement is pending observation. Bigger active
markers and a release marker make short taps visible even between render frames.
