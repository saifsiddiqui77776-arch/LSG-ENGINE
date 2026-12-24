# Contributing

## Before starting

- Read `AGENTS.md`, `ROADMAP.md`, and the subsystem documents relevant to the change.
- Work on one ordered roadmap step at a time. Audit before editing; preserve existing code and user work.
- Use `feature/stepNN-name` branches, based on the previous step branch until the owner merges. Never merge or push to `main` without explicit permission.

## Changes

- Keep changes focused and follow `CODING_STANDARDS.md`.
- Update `PROGRESS.md` and `CHANGELOG.md` for each completed step.
- Record dependencies and licenses in `THIRD_PARTY.md` before adding them.
- Mark unfinished UI/features as disabled and “Not implemented”.
- Never include credentials, keystores, signing files, or generated secrets.

## Verification and reporting

- Run the checks available for the current step and report exact commands/results. Do not imply device testing from a compile check.
- Step completion requires a push and green GitHub Actions for APK build and existing host tests. If access or CI is blocked, report the blocker; do not claim completion or fabricate status.
- Keep changes compatible with phone-only, landscape, touch-first Android scope and the documented performance budget.
