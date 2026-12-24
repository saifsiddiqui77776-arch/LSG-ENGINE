# Agent and contributor instructions

These rules are mandatory for work in LSG ENGINE. The project owner works from an Android phone with AntiGem/Termux and does not have a PC workflow.

## Project identity and scope
- Project: LSG ENGINE; package `com.lsg.engine`; repository `saifsiddiqui77776-arch/LSG-ENGINE`.
- Never modify the separate `LSG_ENGINE` Godot rebrand repository.
- Target Android phones in landscape, touch-first. Do not add tablet, desktop, or iOS work.
- Build a smaller-scope engine/editor with an Unreal-style layout and workflow. Use only LSG's own code, logo, and icons. Never copy Epic source, assets, icons, or logos.
- Engine/renderer: C++20, Android NDK, Vulkan, SPIR-V. Kotlin is only a thin Android shell. In-app scripting is LSG Blueprint with its own VM.
- Gameplay C++ modules are built by GitHub Actions, never on the phone. APKs are built only by GitHub Actions.

## Ordered workflow
1. Follow `ROADMAP.md` strictly, one step at a time. After each step, report briefly in simple Hinglish and wait for the owner's “next”.
2. Audit before writing. Preserve working code and extend it; do not rewrite without permission.
3. Implement features before device testing and bug fixing; device testing belongs to Phase H.
4. At the end of each step, compile-check (not device-test), push the feature branch, and require green GitHub Actions for APK build and existing host tests. Fix build breaks only at this stage; record other bugs in `BUGS.md`.
5. Use feature branches named `feature/stepNN-name`. Each starts from the previous step's branch until the owner merges. Never merge or push to `main` without explicit permission.
6. Never present an unfinished feature as working: disable it, label it “Not implemented”, and record it in `PROGRESS.md`.
7. Never ask for tokens, keys, or passwords. Never commit secrets.
8. Use only permissively licensed dependencies, pin versions, and record them in `THIRD_PARTY.md`.
9. Update `PROGRESS.md` and `CHANGELOG.md` after every step.
10. If a requested feature is impractical on a phone, explain why and propose the closest lite version.
11. During user testing, give at most two small actions at a time; wait for a screenshot.

## Performance and UI
- Target 60 FPS and less than 1.5 GB app memory on the test phone. Plan for thermal throttling, dynamic resolution, frame caps, and Low/Medium/High scalability.
- Follow `UI_SPEC.md`: near-black panels, dark grey headers, blue selection, compact labeled controls, touch-safe 48dp targets, safe areas, gestures, collapsible drawers, and scalable UI.

## Change discipline
- Do not claim a build, test, push, or CI result unless it actually ran and succeeded. State blockers plainly.
- Do not change package ID without asking first; a new ID installs as a separate app.
- Keep dependencies and their licenses/version pins documented. Do not add proprietary or copyleft dependencies without explicit approval.
- Keep docs accurate and mark planned work as planned. Do not fabricate implementation details or test evidence.
- Respect user data and existing uncommitted work. Inspect before overwriting or deleting.

## Step completion report
State what changed, which files changed, actual build/test/CI status, and any blockers in concise Hinglish. Then wait for “next”.
