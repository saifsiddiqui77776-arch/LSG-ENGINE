#pragma once

#include <cstdint>

struct ANativeWindow;

namespace lsg::editor {

[[nodiscard]] bool editor_module_available() noexcept;

// True only when configured with LSG_ENABLE_IMGUI and the docking framework
// sources are linked. The bundled Android/Vulkan backends and theme window are
// still a framework shell: editor panels and docking layout arrive in later steps.
[[nodiscard]] bool ui_framework_available() noexcept;

// Applies the LSG near-black/dark-grey/blue theme to the current ImGui context.
// Call only after creating an ImGui context when the optional framework is enabled.
// ui_scale follows Android display density (1.0 = baseline density).
void apply_editor_theme(float ui_scale = 1.0F) noexcept;

#if defined(__ANDROID__)
// Native Android UI host. Attaches/detaches the render thread synchronously so
// the ANativeWindow is never used after surfaceDestroyed returns.
void android_ui_attach_surface(ANativeWindow* window) noexcept;
void android_ui_detach_surface() noexcept;
// 0 = resumed, 1 = paused, 2 = stopped (matches lsg::platform::LifecycleState).
void android_ui_set_lifecycle(std::int32_t state) noexcept;
// Latest native UI host status/error for diagnostics and fallback display.
// Starts with "READY" once a frame has been presented successfully.
[[nodiscard]] const char* android_ui_status() noexcept;
#endif

} // namespace lsg::editor
