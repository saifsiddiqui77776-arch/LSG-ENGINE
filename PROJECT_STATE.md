# PROJECT_STATE
Current phase: 3 (in progress, 3.3a done)
Completed phases: 1 (docs and tooling), 2 (Android skeleton: GameActivity, EGL/GLES3 clear + FPS), 3.1 (core types, assert, logging), 3.2 (TArray, TOptional, smart pointers), 3.3a (hashing)
Modules and public APIs: app (Kotlin shell, app/src/main/cpp/main.cpp); LSGCore (Assert, Logging, CoreTypes, Containers/Array, Containers/Optional, Templates/SmartPointers, Templates/TypeHash); tests LSGCoreTests (CoreTests, ContainerTests, HashTests)
Key decisions: build only on GitHub Actions (Termux = code + push); two workflows (Android APK, Host tests); GLES3 for now, Vulkan in Phase 6; -Wall -Wextra -Werror -fno-exceptions -fno-rtti; new test files are registered by hand in Tests/CMakeLists.txt
Known issues / tech debt: no launcher icon, no crash handler, no SAF bridge, no splash yet; stray project_state.txt in repo root; no benchmark log yet; Phase 3 needs 300+ unit tests
Build commands: git push -> GitHub Actions -> Artifacts lsg-debug-apk
Next phase prerequisites: finish Phase 3 (TSparseArray, TSet, TMap, TVariant, LString/LName, delegates, math, timers, job system, VFS, config), then Phase 4
