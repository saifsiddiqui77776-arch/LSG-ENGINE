# Android-only build

## Requirements
JDK 17, Python 3 with `scons` and `zstandard`, Android SDK platform 36, build-tools 36.1.0, NDK 29.0.14206865.
Set `ANDROID_HOME`, then install Swappy once: `python misc/scripts/install_swappy_android.py`

## Editor APK (Godot editor that runs on a phone)
    scons platform=android target=editor arch=arm64 production=yes store_release=yes
    cd platform/android/java && ./gradlew generateGodotEditor
Output: `bin/android_editor_builds/`. Without `GODOT_ANDROID_SIGN_KEYSTORE`, `GODOT_ANDROID_KEYSTORE_ALIAS`
and `GODOT_ANDROID_SIGN_PASSWORD`, it is signed with the debug key.

## Export templates
    scons platform=android target=template_release arch=arm64 production=yes
    scons platform=android target=template_debug arch=arm64
    cd platform/android/java && ./gradlew generateGodotTemplates
Output: `bin/android_release.apk`, `bin/android_debug.apk`, `bin/android_source.zip`.

## GitHub Actions
`.github/workflows/android.yml` runs the steps above. Start it from the Actions tab and download the artifacts.

## Not supported after cleanup
- `tests=yes` or `dev_mode=yes` on a manual `scons` run (tests were removed; pass `tests=no` with `dev_mode=yes`).
- Building or exporting for Windows, Linux, macOS, iOS, visionOS or Web.
