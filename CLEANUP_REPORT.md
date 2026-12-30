# Cleanup report

Files: 14498 -> 11145 | Size: 411.9 MB -> 378.1 MB | Deleted: 3355

## Deleted (full list in deleted_files.txt)

| Folder | Files | MB |
|---|---|---|
| thirdparty/sdl | 328 | 6.49 |
| tests | 239 | 3.95 |
| thirdparty/directx_headers | 27 | 2.91 |
| misc/dist | 165 | 2.67 |
| platform/linuxbsd | 90 | 2.30 |
| thirdparty/linuxbsd_headers | 143 | 2.08 |
| thirdparty/spirv-cross | 30 | 2.01 |
| thirdparty/metal-cpp | 143 | 1.66 |
| platform/windows | 66 | 1.24 |
| drivers/alsa | 5 | 1.02 |
| platform/macos | 76 | 0.92 |
| modules/*/tests | 1411 | 0.78 |
| platform/web | 66 | 0.60 |
| drivers/metal | 25 | 0.59 |
| thirdparty/d3d12ma | 6 | 0.51 |
| drivers/d3d12 | 15 | 0.46 |
| thirdparty/wayland-protocols | 52 | 0.43 |
| thirdparty/doctest | 2 | 0.36 |
| drivers/pulseaudio | 5 | 0.30 |
| (root files) | 10 | 0.29 |
| drivers/apple_embedded | 33 | 0.24 |
| thirdparty/libbacktrace | 19 | 0.21 |
| misc/extension_api_validation | 194 | 0.19 |
| platform/visionos | 34 | 0.17 |
| platform/ios | 29 | 0.16 |
| thirdparty/wayland | 2 | 0.15 |
| doc/tools | 2 | 0.13 |
| thirdparty/angle | 6 | 0.13 |
| modules/visionos_xr | 15 | 0.12 |
| doc (loose files) | 3 | 0.12 |
| .github | 26 | 0.10 |
| drivers/windows | 13 | 0.10 |
| misc/logo | 9 | 0.08 |
| misc/scripts | 19 | 0.05 |
| drivers/wasapi | 3 | 0.04 |
| thirdparty/offset_allocator | 8 | 0.04 |
| drivers/sdl | 4 | 0.03 |
| drivers/coreaudio | 3 | 0.03 |
| drivers/apple | 7 | 0.03 |
| drivers/xaudio2 | 3 | 0.01 |
| drivers/coremidi | 3 | 0.01 |
| drivers/alsamidi | 3 | 0.01 |
| drivers/winmidi | 3 | 0.01 |
| misc/msvs | 5 | 0.01 |
| misc/error_suppressions | 4 | 0.01 |
| drivers/backtrace | 1 | 0.00 |

## Changed
- `drivers/SCsub`: removed 5 lines that loaded the Windows, ALSA, PulseAudio and MIDI (ALSA, WinMM) drivers.
- `platform/{web,ios,visionos}/detect.py`: replaced with stubs so their `api/` (for example `JavaScriptBridge`) stays registered.

## Added
`.github/workflows/android.yml` (the old workflows were removed), `BUILD_ANDROID.md`, this report.

## Behaviour change
The Android editor can now export to Android only. The visionOS XR module is gone. `tests=yes` no longer works.

## Verification (stub compiler, not a real compile)
- SCons graph ran for editor arm64, template_release arm64 and arm32, template_debug x86_64 on both trees. All passed.
- Compile-command differences come from the removed drivers and exporters.
- Generated files differ only in module/exporter registration and exporter docs.
- The release editor command (arm64) also passed on the cleaned tree.
- Includes that point at deleted files are all inside TESTS_ENABLED, METAL_ENABLED or D3D12_ENABLED guards.
- `platform/android/` is unchanged from the original.

## Not verified
Real NDK compile and link, Gradle build, APK, on-device test, and the GitHub Actions workflow.

## Kept on purpose
`doc/classes`, `doc/translations` (built into the editor), `AUTHORS.md`, `DONORS.md`, `COPYRIGHT.txt`, `LICENSE.txt`
(compiled into the engine), `thirdparty/amd-fsr` (used by shaders), `modules/mono` (C# on Android),
`thirdparty/mingw-std-threads` (included by core headers).

## Duplicate files
6 groups of identical files over 10 KB remain; none were removed, since each path may be referenced.
