# Bugs and known gaps

## Known repository gaps (initial audit)

- Fresh repository: no implementation, build system, tests, or CI workflow.
- No signing configuration/keystore was found in the repository. Protected signing setup must be established by the owner in GitHub; never commit secrets.
- `gh` is not authenticated in the current development environment, so pushing branches or triggering/inspecting private Actions operations may be blocked.

These are setup gaps, not verified runtime defects.

## Confirmed device defects (Phase H testing)

- **Step 18 Android UI window launched blank (near-black) with no visible UI** — observed on Realme RMX3785, Android 15/API 35, landscape, build `c3a0ade`. Pixel check matched the SurfaceView background `#0E1014` rather than the Vulkan clear color, so no Vulkan frame was presented. Mitigations in build `b35950c`: wait/retry for non-zero surface extent during startup instead of exiting the render thread, retry Vulkan initialization with visible status, treat swapchain-acquire timeout as non-fatal, recreate after out-of-date frames, add detailed RHI error strings, Android logcat sink (`LSG` tag), and a temporary on-screen `LSG ENGINE UI diagnostics` overlay polling native status until it reports `READY`. Root cause not yet confirmed; pending device retest.

## Device checks pending (Phase H)

- Step 18 retest of build `b35950c` (or newer) for blank-screen defect: verify UI appears, or capture on-screen diagnostics status
- Step 18 ImGui/Vulkan UI host window rendering, theme readability, font sharpness at phone density, touch drag scrolling vs tap selection, pause/resume, surface destroy/rotation recreation, and stability across ABIs
- IME Unicode input
- Copy/paste
- Multi-finger input
- Lifecycle and rotation
- INPUT/CUBE switch black screen
- Vulkan validation

## Reporting

Add confirmed defects with reproduction steps, expected/actual behavior, device/build details, and severity. Do not list speculative issues as confirmed bugs. Build breaks found during implementation are fixed in the active step; other issues are recorded here for Phase H.
