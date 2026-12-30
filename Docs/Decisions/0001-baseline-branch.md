# Decision 0001 — Baseline branch: keep the existing `main`, do not rebuild from tag `4.8-stable`

**Date:** 2026-12-30
**Decision:** LSG ENGINE baseline = the existing `main` branch of this repository
(commit `15c12c7` "Android-only Godot"), not a fresh branch created from the
Godot tag `4.8-stable`.

## Context

MASTER_PROMPT.md section 2 instructs: "Create the `main` branch from tag
`4.8-stable`… If my fork lacks the tag, fetch it from `godotengine/godot`."

Verified state of this repository:

- `main` already exists and contains the owner's single commit
  `15c12c770ce671bf1d7912e13e729617b969e51b` ("Android-only Godot").
- That commit is a cleaned **Godot 4.9-dev** tree, reduced to Android-only
  (non-Android platforms, desktop drivers and test suites deleted; see
  `CLEANUP_REPORT.md`). `version.py` reports `major=4 minor=9 patch=0 status=dev`.
- The fork has **no git tags** (`git tag` returns nothing), so the
  `4.8-stable` tag is not present locally.
- The owner's cleanup already removed upstream CI (`runner.yml`,
  `android_builds.yml`) and kept a working Android workflow
  (`.github/workflows/android.yml`).

## Why

- Recreating `main` from the `4.8-stable` tag would **destroy the owner's
  cleanup work** (3355 deleted files, Android-only reduction) and replace it
  with an unmodified, cross-platform 4.8 tree — the opposite of the project's
  direction and a direct violation of rule 4 ("Never break a working build").
- The prompt's baseline facts (NDK `29.0.14206865`, minSdk 24, targetSdk 36,
  Java 17) match this tree, so the cleanup did not break the Android build
  parameters the prompt relies on.
- MASTER_PROMPT.md section 4 says to "re-check before relying on it" — the
  re-check found the base is 4.9-dev, not 4.8-stable.

## Consequences / follow-ups

- The engine base is **Godot 4.9-dev**, not 4.8-stable. Phase 0B must record the
  exact upstream commit this tree corresponds to (via file comparison against
  `godotengine/godot`), so future merges with upstream have a precise base.
- No GDScript-removal or module-upgrade decisions are affected by the version
  difference; re-verify module compatibility claims against 4.9-dev in Phase 0B.
- If the owner ever wants the base moved to `4.8-stable` specifically, that is
  a change-control decision requiring the owner's approval (MASTER_PROMPT.md
  section 17), not an agent default.
