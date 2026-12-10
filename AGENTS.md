# LSG ENGINE

Mobile-first 3D engine and editor for Android. Read `PROJECT_STATE.md` and
`LSG_PROGRESS.md` first; use `Docs/LSG_ENGINE_MASTER_PROMPT.md` for phase scope.

## Repository rules
- Build only on GitHub Actions. The phone is for editing and pushing; do not run Gradle, NDK or CMake builds locally.
- Follow `CODING_STANDARD.md`: C++20, `-fno-exceptions -fno-rtti -Wall -Wextra -Werror` for first-party code.
- Prefix reflected classes with L, structs F, enums E, interfaces I, templates T, widgets S and booleans b.
- Use PascalCase filenames and `#pragma once` in headers.
- Use RAII; no owning raw pointers. UI code runs only on the game thread.
- Use `check()`, `ensure()` and `LOG()` for errors; no exceptions.
- Keep it clean-room: never copy Unreal Engine code, assets, icons or fonts.
- Register each new test file by hand in `Engine/Source/Runtime/Core/Tests/CMakeLists.txt`. Every listed file must exist.
- Keep all virtual functions of `LObject` and its derived classes inline. An out-of-line key function breaks typeinfo linkage between the no-RTTI core and RTTI-enabled tests/tools.
- LSG_PROGRESS.md hamesha aasan rakho: chhoti Hinglish lines, 1 point = 1 line, no commit hashes, links, technical details ya duplicates.

## Each step
1. Stay within the requested phase. Update `PROJECT_STATE.md`, `CHANGELOG.md` and `LSG_PROGRESS.md`.
2. Feature branch + PR use karo, CI green hone se pehle merge nahi.
3. Check `gh run list --limit 3 --json status,conclusion,name`. Confirm both **Host tests** and **Android APK** succeeded for the pushed commit before claiming it works.
4. On failure read `gh run view <id> --log-failed | tail -n 150`.
