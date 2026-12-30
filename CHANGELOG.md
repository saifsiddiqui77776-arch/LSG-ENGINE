# LSG ENGINE — Changelog

## 2026-12-30 — Session: Phase 0A baseline (first session)

- **Added** `Docs/MASTER_PROMPT.md` — the full specification, saved verbatim.
- **Added** `AGENTS.md`, `PROJECT_STATE.md` — agent guide and project memory.
- **Added** `Docs/Decisions/0001-baseline-branch.md` — keep the existing
  Android-only `main` (Godot 4.9-dev) as the baseline instead of recreating
  `main` from tag `4.8-stable`.
- **Added** `.github/workflows/lsg-android-editor.yml` — builds the unmodified
  Godot Android editor for ARM64 on PRs to `main`, pushes to `main` and manual
  runs; uploads the APK named `LSG-Editor-<version>-<short-sha>.apk` with a
  SHA-256 file; SCons/Gradle caches; cancel-in-progress; 7-day retention;
  first real error written to the job summary on failure.
- **Verified** upstream CI is already stopped (`runner.yml` deleted by the
  owner's "Android-only Godot" cleanup); no `DISABLE_GODOT_CI` action needed.
- **No engine code changed.** This is the baseline build only.

## Baseline

- Base commit `15c12c7` — owner's "Android-only Godot" cleanup (Godot 4.9-dev,
  Android-only). See `CLEANUP_REPORT.md`.
- Baseline APK build result: pending.
- **PR:** https://github.com/saifsiddiqui77776-arch/LSG-ENGINE/pull/1 (run
  52814064260, job `Editor ARM64`). Evidence the base tree builds: owner's
  `android.yml` succeeded on `main` (run 52699325432).
