# LSG ENGINE — Agent Guide

Short reference for agents working in this repository. The full specification is
**[Docs/MASTER_PROMPT.md](Docs/MASTER_PROMPT.md)** — read it first. Memory of the
project lives in **[PROJECT_STATE.md](PROJECT_STATE.md)**, not in chat.

## Rules (summary — full text in MASTER_PROMPT.md)

- **Evidence over claims.** Never report a feature as working without proof
  (CI run, test output, or the owner's device report).
- **No fake features.** No dead buttons, no decorative node graphs. Unfinished
  features are hidden or clearly labelled "Not available yet".
- **Inspect before editing.** Open the real files; prompt paths are starting points.
- **Never break a working build.** `main` must always produce an installable APK.
- **Stay mergeable with upstream.** New code goes in `modules/lsg_*` and
  `editor/lsg/`. Upstream edits marked with `// LSG:` and logged in
  `Docs/Architecture/UPSTREAM_CHANGES.md`. Never mass-rename internal Godot classes.
- **Keep legal notices.** `LICENSE.txt`, `COPYRIGHT.txt`, third-party notices and
  an in-app "Open Source Licenses" screen. No Godot branding visible to the user,
  but attribution is mandatory.
- **No secrets** (keystore, passwords, tokens) in the repository.
- **Ask only when truly blocked.** Otherwise pick a sensible default, record it in
  `Docs/Decisions/`, and continue.

## One session = one batch = one branch = one PR

1. Read `AGENTS.md`, then `PROJECT_STATE.md`, then the documents for the current phase.
2. Check the last CI result. A red `main` is always the first job.
3. Plan: goal, files, risks, verification.
4. Commit in small logical checkpoints on the session branch.
5. Push the session branch and open the PR into `main`.
6. Run tests / check Actions. Update `PROJECT_STATE.md`, `FEATURE_STATUS.md`,
   `CHANGELOG.md`, `KNOWN_ISSUES.md`.
7. Report in the section-18 format. If CI is still running, say **"result pending"**.

Status labels: NOT STARTED / PLANNED / IN PROGRESS / IMPLEMENTED / TESTING /
VERIFIED / BLOCKED (meanings in MASTER_PROMPT.md section 3). Only the owner's
device report can move a user-facing feature to VERIFIED.

## Build commands

Android editor (host machine, full Godot build):

```sh
# core engine
scons platform=android target=editor arch=arm64
# editor APK (from platform/android/java)
cd platform/android/java && chmod +x gradlew && ./gradlew generateGodotEditor
# APK output: bin/android_editor_builds/
```

GitHub Actions is the primary build path (the owner has no PC). See
`.github/workflows/lsg-android-editor.yml` and `BUILD_ANDROID.md`.

## Repository map

| Area | Location |
|---|---|
| Engine core | `core/`, `scene/`, `servers/`, `drivers/` |
| Editor shell | `editor/` (docks in `editor/docks/`, 3D viewport in `editor/scene/3d/`) |
| Modules | `modules/` (new LSG code: `modules/lsg_*`) |
| Android port | `platform/android/` (Java app in `platform/android/java/`) |
| Workflows | `.github/workflows/` |
| Documentation | `Docs/` (MASTER_PROMPT.md, Architecture/, Decisions/, …) |

## Key documents

- `Docs/MASTER_PROMPT.md` — the full specification.
- `PROJECT_STATE.md` — current phase, green commit/CI link, next tasks.
- `ROADMAP.md`, `ARCHITECTURE.md`, `TECH_STACK.md`, `BUILD_GUIDE.md` — phase docs.
- `FEATURE_STATUS.md` — status of every feature.
- `ANDROID_COMPATIBILITY.md` — renderer/effect capability list.
