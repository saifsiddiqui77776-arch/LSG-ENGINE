# PROJECT_STATE
Current phase: 2 (done)
Completed phases: 2 (Android skeleton: GameActivity, EGL/GLES3 clear + FPS)
Modules and public APIs: app (Kotlin shell), app/src/main/cpp/main.cpp
Key decisions: build only on GitHub Actions (Termux = code + push), GLES3 for now, Vulkan in Phase 6
Known issues / tech debt: no launcher icon, no crash handler, no SAF bridge, no splash yet
Build commands: git push -> GitHub Actions -> Artifacts lsg-debug-apk
Next phase prerequisites: Phase 1 files (README, CODING_STANDARD, THIRD_PARTY_LICENSES), then Phase 3 LCore
