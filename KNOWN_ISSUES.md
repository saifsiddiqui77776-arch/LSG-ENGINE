# LSG ENGINE — Known Issues

## Open

1. **Base is Godot 4.9-dev, not 4.8-stable.** The fork's `main` is the owner's
   Android-only cleanup of 4.9-dev; no tags exist in the fork. Decision
   recorded in `Docs/Decisions/0001-baseline-branch.md`. Phase 0B must pin the
   exact upstream commit this tree corresponds to.
2. **Baseline APK not yet verified.** `lsg-android-editor.yml` has never run.
   A green CI run plus the owner's phone test are both required before Phase
   0A is done. Report "result pending" until then — never "success".
3. **No device performance baseline yet.** The performance budgets in
   MASTER_PROMPT.md section 11 must be measured on the owner's phone in
   Phase 0A before they can be tracked.
4. **Reference screenshots not committed.** The 10 UI reference screenshots are
   reference only, show another company's interface, and must not enter a
   public repository without the owner's approval (MASTER_PROMPT.md section 9).
   The owner has not yet answered whether the repo may stay public.

## Resolved

- Upstream CI (`runner.yml`) running on the fork — already stopped by the
  owner's cleanup; no action needed.
