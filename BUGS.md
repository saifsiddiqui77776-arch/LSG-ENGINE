# Bugs and known gaps

## Known repository gaps (initial audit)

- Fresh repository: no implementation, build system, tests, or CI workflow.
- No signing configuration/keystore was found in the repository. Protected signing setup must be established by the owner in GitHub; never commit secrets.
- `gh` is not authenticated in the current development environment, so pushing branches or triggering/inspecting private Actions operations may be blocked.

These are setup gaps, not verified runtime defects.

## Device checks pending (Phase H)

- Step 18 ImGui/Vulkan UI host window rendering, theme readability, font sharpness at phone density, touch drag scrolling vs tap selection, pause/resume, surface destroy/rotation recreation, and stability across ABIs
- IME Unicode input
- Copy/paste
- Multi-finger input
- Lifecycle and rotation
- INPUT/CUBE switch black screen
- Vulkan validation

## Reporting

Add confirmed defects with reproduction steps, expected/actual behavior, device/build details, and severity. Do not list speculative issues as confirmed bugs. Build breaks found during implementation are fixed in the active step; other issues are recorded here for Phase H.
