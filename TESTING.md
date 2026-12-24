# Testing

## Current state

There is no source code, test harness, or CI workflow yet. No tests have run. Do not report a green build until actual CI evidence exists.

## Planned verification

- **Per-step compile checks:** Android APK build and existing host tests in GitHub Actions; fix build breaks at this stage. Record unrelated bugs in `BUGS.md`.
- **Host tests:** core utilities, serialization, world/runtime behavior, Blueprint compiler/VM, and regression cases as those systems arrive.
- **Static checks (Phase H):** warnings, clang-tidy, and host tests.
- **Device/UI (Phase H):** panel reachability, touch hit targets and gestures, viewport navigation, safe areas, and actual device behavior on the realme 11x 5G.
- **Pending checks:** IME Unicode, clipboard, multi-finger gestures, lifecycle, rotation, INPUT/CUBE switch black screen, Vulkan validation.
- **Feature testing:** one editor at a time from roadmap Step 21 onward.
- **Performance:** memory, FPS, thermals, and load time against the stated targets.

Compile success is not a substitute for device testing. During owner testing, give at most two small actions at once and wait for a screenshot.
