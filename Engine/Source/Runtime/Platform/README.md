# LSGPlatform — Phase 5

Platform-independent window metrics, touch recognition and input mapping.
Window metrics and touch recognition are allocation-free; mapping owns contexts
and per-device held state.
Android glue lives in `app/src/main/cpp/AndroidInput.*`; no dependency on Slate or
future RHI modules. Both host tests and the Android app link `LSGPlatform`.

- `FPlatformWindow`: borrowed surface handle, generation, size, density, safe
  insets and focus/resume state. Destroying a surface invalidates the handle;
  a recreated surface increments its generation. Metrics use physical pixels.
- `FTouchFrame`: complete snapshot (up includes the lifted point), stable pointer
  IDs, monotonic seconds, raw pressure, tilt and orientation in radians, tool.
  Capacity is 16 contacts in the independent API; the prebuilt GameActivity 3.0.5
  Android adapter supplies at most 8 (its ABI default). Android replays historical
  move samples before current samples. Missing pressure/tilt axes read as zero;
  no synthetic sensor values.
  `FAndroidMotionTime` encodes the pinned GameActivity 3.0.5 ABI distinction:
  current event time is milliseconds, historical time is nanoseconds. Both are
  converted to uptime seconds before comparing with lifecycle cancellation.
- `FGestureRecognizer`: accepts coordinates in dp; `Process`, `Tick`, `Cancel`
  return a bounded buffer valid until the next call. Consume it immediately.
  All APIs and diagnostic drawing run on the native game thread.

`FGestureSettings` exposes dp/time thresholds. Tap emits immediately; a nearby
second tap emits DoubleTap in addition to the first Tap. LongPress begins after
0.5 seconds without needing a move event and ends on lift. Drag begins after
12 dp. Pinch and Rotate may coexist. Swipes require every finger to move at
least 40 dp in a coherent direction; they can coexist with pinch/rotate.
Changing the finger cohort ends continuous gestures and resets their anchors.
A contact left after a multi-touch sequence cannot become a single-finger
tap/drag/hold until all contacts lift. Cancel clears tap history and all holds.
Drag/swipe displacement, scale and rotation in Begin/Update are cumulative from
the current cohort anchor; End/Cancel are lifecycle notifications.

Android supplies density from `AConfiguration` and combines cutout, system-bar,
mandatory-navigation-gesture, waterfall and IME insets by per-edge maximum. Touch
coordinates remain surface-relative even inside an inset. Safe areas affect
diagnostic layout only. Resize/density changes, focus loss, pause and surface
loss cancel recognition; input received while inactive is discarded. EGL
swap failures invalidate the surface until Android provides a new window.

The original 5x7 bitmap alphabet and shapes are temporary diagnostics, drawn
through one GL vertex batch and a 256x8 bitmap atlas (no UI toolkit). GL resources
are released while the context is current, before surface teardown.
The overlay shows surface generation, DPI, safe-area border, FPS, active touch
markers/IDs, last raw packet with pressure/tilt/orientation/tool, event counts
and the eight most recent gesture events. Packet/stale counters distinguish
delivery from rejection. A yellow release marker persists for 0.75 s so quick
taps are visible. History is bounded and can roll over during continuous motion;
sensor values remain visible after lift. FPS improvement needs phone retesting.

Host coverage lives in `Core/Tests/PlatformInputTests.cpp`, manually registered.
See [phone validation](../../../../Docs/Phase5InputValidation.md).

## Device input and mapping

`DeviceInput.h` exposes game-thread device events and `FInputMapper`. Contexts
are sorted by descending priority; consuming contexts stop lower matching
bindings. Values sum per action and clamp to [-1,1]; digital changes report
pressed/released edges, repeats do not retrigger. Axes rescale their dead zone.
Call `Cancel(device)` on disconnect and `Cancel()` on focus loss or before
replacing contexts to deliver release edges. Bindings use Android key/axis
codes in the Android adapter, with device IDs separating held state.

The Android shell forwards events through a bounded mutex-protected JNI queue;
overflow resets held state. The native loop processes diagnostics and mappings.
IME text is standard UTF-8, selections/composing ranges use Android UTF-16
offsets. The temporary Android editable supplies the actual InputConnection;
its visual replacement belongs to the later LSlate text phases. Clipboard and
haptics are explicit user actions in the native diagnostic footer. API 29+
thermal notifications and all-API memory warnings reach the same event stream.
