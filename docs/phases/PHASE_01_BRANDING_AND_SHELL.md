# Phase 01 — Android branding and editor shell

## Scope and prerequisites

The [Phase 00 audit](PHASE_00_AUDIT.md) documents the baseline build blocker. This phase uses the approved assets in `branding/lsg-assets-pack` and the existing Android editor, menus, layout manager and About dialog. Level Editor rearrangement belongs to Phase 02.

## Implementation

- The standard Android flavor uses `com.lsg.engine`, LSG ENGINE labels, adaptive and legacy icons, a landscape launch preference and a branded splash. Existing variant suffixes remain. Separate package storage means settings from the upstream app do not migrate automatically.
- The native editor uses the launcher image for the default boot splash, Project Manager, About and header. The logo opens About. Godot credits and third-party notices remain available.
- LSG Dark defaults to `#25262B` with `#0A84FF` and a 16-point main font. The existing hamburger menu shows a shortened project name at 1100 scaled pixels and wider.
- Below 900 scaled pixels, new workspaces start with docks hidden. The distraction-free button toggles them. The project’s `editor_layout.cfg` stores the choice, including independent scene and script states when enabled. Resizing preserves the user’s choice.

## Local checks on 2026-12-15

`git diff --check` passed. XML parsing and all ten launcher PNG dimensions passed. AAPT2 compiled the icon pack and Android flavor resources. An isolated launcher manifest linked with the available API 37 framework and target 36. The real Gradle manifest merge remains untested.

SCons 4.11.1 generated headers with a Linux ARM64 editor configuration. This syntax check passed on the six changed translation units using Android defines and host headers.

```sh
clang++ -std=c++17 -fsyntax-only -I. -Iplatform/android -DANDROID_ENABLED -DTOOLS_ENABLED -DDEBUG_ENABLED -DNO_EDITOR_SPLASH -DUNIX_ENABLED -DPTHREAD_ENABLED -ferror-limit=4 editor/editor_node.cpp editor/gui/editor_about.cpp editor/project_manager/project_manager.cpp editor/settings/editor_settings.cpp editor/themes/editor_theme_manager.cpp main/main.cpp
```

`PYTHONPATH="$TMPDIR/lsg-scons" python -m SCons platform=android target=editor arch=arm64` rejected the Android platform because no SDK was configured. The separate Ubuntu SDK lacks `platforms/android-36/android.jar` and has NDK 28.2.13676358 instead of 29.0.14206865. In `platform/android/java`, `./gradlew :editor:assembleAndroidDebug --no-daemon` failed resolving Maven dependencies during `:app` configuration.

## Verification gate

1. Build the standard ARM64 editor using the [build guide](../ANDROID_BUILD.md). Check the merged launcher, `com.lsg.engine.debug` and native library in the actual APK.
2. Cold launch on a phone. Check icon, splash, Project Manager, landscape editor and About licenses.
3. Open a project, navigate menus, save, undo and reopen. Resize around both thresholds and check for clipped controls and accessible dock toggles.
4. Toggle docks and restart. Repeat with separate scene and script preferences, then switch projects and check isolation. Run a game and check that its own splash still appears.

Record revision, APK, device and results before marking the phase verified.
