#pragma once

namespace lsg::editor {

[[nodiscard]] bool editor_module_available() noexcept;

// True only when configured with LSG_ENABLE_IMGUI and the docking framework
// sources are linked. This does not claim a Vulkan UI backend or editor panels.
[[nodiscard]] bool ui_framework_available() noexcept;

// Applies the LSG near-black/dark-grey/blue theme to the current ImGui context.
// Call only after creating an ImGui context when the optional framework is enabled.
void apply_editor_theme() noexcept;

} // namespace lsg::editor
