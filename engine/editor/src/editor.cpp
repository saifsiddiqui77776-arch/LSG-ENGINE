#include "lsg/editor/editor.hpp"

#if defined(LSG_HAS_IMGUI)
#include <imgui.h>
#endif

namespace lsg::editor {

bool editor_module_available() noexcept {
    return ui_framework_available();
}

bool ui_framework_available() noexcept {
#if defined(LSG_HAS_IMGUI)
    return true;
#else
    return false;
#endif
}

void apply_editor_theme() noexcept {
#if defined(LSG_HAS_IMGUI)
    if (!ImGui::GetCurrentContext()) return;
    auto& style = ImGui::GetStyle();
    style.WindowRounding = 2.0F;
    style.FrameRounding = 2.0F;
    style.ScrollbarRounding = 2.0F;
    style.ItemSpacing = ImVec2(6.0F, 4.0F);
    style.FramePadding = ImVec2(6.0F, 4.0F);
    auto& colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.06F, 0.07F, 0.09F, 1.0F);
    colors[ImGuiCol_Header] = ImVec4(0.16F, 0.18F, 0.22F, 1.0F);
    colors[ImGuiCol_Button] = ImVec4(0.14F, 0.16F, 0.20F, 1.0F);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.20F, 0.24F, 0.30F, 1.0F);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.23F, 0.45F, 0.85F, 1.0F);
    colors[ImGuiCol_NavHighlight] = ImVec4(0.23F, 0.45F, 0.85F, 1.0F);
#endif
}

} // namespace lsg::editor
