# Android baseline

The original package checks below apply to Phase 00. From Phase 01 the standard Android flavor uses `com.lsg.engine` with `com.lsg.engine.debug` for debug and `com.lsg.engine.benchmark` for benchmarks. Local release builds without production signing keep the `.release` suffix. The new package has independent app storage.

`platform/android/java/app/config.gradle` specifies Java 17, AGP 8.13.2, SDK 36, minimum API 24, Build Tools 36.1.0 and NDK 29.0.14206865. The wrapper selects Gradle 8.14.5.

## Observed checks

- `gh run view 49435046176 --log-failed` showed that [initial CI](https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/actions/runs/49435046176) failed during `prek` file collection. `git diff --raw HEAD~1..HEAD` reproduced the missing parent on the root commit. Android was skipped. A subsequent commit provides a parent.
- `scons platform=android target=editor arch=arm64` failed locally with `scons: not found`. `ANDROID_HOME` was unset.
- In `platform/android/java`, `./gradlew --version` initially failed with permission denied. After mode restoration it passed with Gradle 8.14.5 and Java 17.0.21. This checks wrapper startup only.

## Next build from the phone

After publishing the restored tree, use the existing dispatchable workflow on that revision. Check the run SHA before using its artifacts.

```sh
gh workflow run android_builds.yml --ref main
gh run list --workflow android_builds.yml --limit 3
```

The editor matrix uses `target=editor arch=arm64 production=yes` with development flags. `./gradlew generateGodotEditor` packages the standard editor. `generateGodotTemplates` serves game export builds separately. Review the editor job independently of XR packaging and cloud device tests.

For a downloaded standard debug APK, run `aapt dump badging "$APK"` and `unzip -l "$APK"`. Confirm `org.godotengine.editor.v4.debug` and `lib/arm64-v8a/libgodot_android.so`. Check the signing identity before installing alongside an existing editor. Record launch, create/save/reopen, undo, pause/resume and renderer results. Native `--headless --test` and Android instrumentation remain unrun.
