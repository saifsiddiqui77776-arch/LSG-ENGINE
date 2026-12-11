# Phone Verification Log
Device: realme RMX3785, Android 15, Mali-G57 MC2, 2400x1080

## Passed (11 Dec 2026)
| Check | Result | Ref |
|---|---|---|
| Vulkan render | 57-61 FPS, validationErrors=0 | Phase 6 |
| Resume cycles | PASS | Phase 6 |
| Pre-rotation 180 | PASS, preTransform 1<->3, cube correct | Phase 6 |
| Recreate focus fix (INPUT/CUBE) | 34 FPS lines in 40s logcat, focus 0->1 on every recreate, Vulkan + GLES both render | PR #10, cc396db |
| Unicode test | 10/10 with 500ms wait after setText | PR #9 |
| Phase5DeviceTest suite | 6 tests OK on 6ae3eb4 (clipboard failed once, then 3/3) | Phase 5 |
| CI | Host tests #107, Android APK #112 green | PR #10 |

## Pending
- Pipeline cache "loaded/rejected" log missing
- "Vulkan unavailable" logged even when GLES chosen on purpose
- Docs/DesignNotes.md tech-debt line outdated
- Phase 5 hardware: tablet, stylus, OTG/Bluetooth
