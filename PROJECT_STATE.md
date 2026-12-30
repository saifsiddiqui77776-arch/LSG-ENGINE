# LSG ENGINE — Project State

> Memory of the project. A new session must be able to continue from this file
> alone. Update at the end of every session.

## Current phase

**Phase 0A — Baseline build** (MASTER_PROMPT.md section 12).
Goal: an unmodified Godot Android editor APK for ARM64 that installs and opens a
project on the owner's phone.

## Baseline facts (verified 2026-12-30)

- Base commit: `15c12c770ce671bf1d7912e13e729617b969e51b` — owner's commit
  "Android-only Godot": Godot **4.9-dev** tree stripped to Android-only
  (non-Android platforms, drivers and tests deleted; see `CLEANUP_REPORT.md`).
  **Deviation from MASTER_PROMPT.md:** the prompt assumes tag `4.8-stable`;
  this fork has no tags and its `main` is a cleaned 4.9-dev tree. Decision
  recorded in `Docs/Decisions/0001-baseline-branch.md` — we keep the existing
  `main` as the baseline.
- Android facts: minSdk 24, targetSdk 36, Java 17, NDK `29.0.14206865`
  (`platform/android/java/app/config.gradle`).
- Repo: public, default branch `main`, not a fork.
- Upstream CI (`runner.yml`, `android_builds.yml`) was already deleted by the
  owner's cleanup — upstream CI cannot run; no `DISABLE_GODOT_CI` action needed.

## Last green commit and CI

- **No green CI run yet.** The baseline build has not been executed.
- Session branch `arena/b1676643-lsg-engine` PR builds the baseline APK via
  `.github/workflows/lsg-android-editor.yml` — result pending as of this file.

## Done

- [x] Repository inspected; baseline facts verified (version, NDK, workflows, GitHub access).
- [x] `Docs/MASTER_PROMPT.md` saved (the full specification).
- [x] `AGENTS.md`, `PROJECT_STATE.md` created.
- [x] `.github/workflows/lsg-android-editor.yml` added (ARM64 editor APK, APK
      named with version + short commit hash, SHA-256 published, first error to
      job summary on failure, SCons/Gradle caches, cancel-in-progress, 7-day
      artifact retention).
- [x] Upstream CI: confirmed already stopped (`runner.yml` deleted).

## In progress

- [ ] Baseline APK build result (CI) — waiting on GitHub Actions.

## Blocked

- None.

## Next three tasks (in order)

1. Confirm the baseline PR CI run goes green; if red, fix the first real error.
2. Owner installs the baseline APK on the phone and reports: app opens, can
   create/open a project (Phase 0A exit criterion).
3. Phase 0B: source audit and architecture (module map, GDScript dependency
   report, risks, plan).

## Waiting on owner

- Phone model, Android version, RAM, chipset (asked 2026-12-30, no answer yet).
- Confirmation that the repo may stay public (it currently is public; the
  reference screenshots must **not** be committed to a public repo without
  approval).
- Phone test report for the baseline APK (Phase 0A).
