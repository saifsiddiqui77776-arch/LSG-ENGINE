#include "lsg/editor/editor.hpp"

#include <algorithm>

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

void apply_editor_theme(float ui_scale) noexcept {
#if defined(LSG_HAS_IMGUI)
    if (!ImGui::GetCurrentContext()) return;
    if (!(ui_scale > 0.0F)) ui_scale = 1.0F;
    ui_scale = std::clamp(ui_scale, 0.5F, 4.0F);
    const float s = ui_scale;
    auto& style = ImGui::GetStyle();

    style.WindowPadding = ImVec2(12.0F * s, 12.0F * s);
    style.WindowRounding = 4.0F * s;
    style.WindowBorderSize = 1.0F * s;
    style.WindowMinSize = ImVec2(120.0F * s, 64.0F * s);
    style.WindowTitleAlign = ImVec2(0.0F, 0.5F);
    style.ChildRounding = 4.0F * s;
    style.ChildBorderSize = 1.0F * s;
    style.PopupRounding = 4.0F * s;
    style.PopupBorderSize = 1.0F * s;
    style.FramePadding = ImVec2(10.0F * s, 17.0F * s);
    style.FrameRounding = 4.0F * s;
    style.FrameBorderSize = 0.0F;
    style.ItemSpacing = ImVec2(8.0F * s, 8.0F * s);
    style.ItemInnerSpacing = ImVec2(6.0F * s, 6.0F * s);
    style.CellPadding = ImVec2(6.0F * s, 4.0F * s);
    style.TouchExtraPadding = ImVec2(4.0F * s, 4.0F * s);
    style.IndentSpacing = 20.0F * s;
    style.ScrollbarSize = 18.0F * s;
    style.ScrollbarRounding = 8.0F * s;
    style.GrabMinSize = 24.0F * s;
    style.GrabRounding = 4.0F * s;
    style.TabRounding = 4.0F * s;
    style.TabBorderSize = 0.0F;
    style.DockingSeparatorSize = 4.0F * s;
    style.SeparatorTextBorderSize = 1.0F * s;
    style.SeparatorTextPadding = ImVec2(10.0F * s, 4.0F * s);
    style.DisplaySafeAreaPadding = ImVec2(4.0F * s, 4.0F * s);

    auto& colors = style.Colors;
    auto set_color = [&colors](ImGuiCol index, float r, float g, float b, float a = 1.0F) {
        colors[index] = ImVec4(r, g, b, a);
    };
    set_color(ImGuiCol_Text, 0.89F, 0.92F, 0.97F);
    set_color(ImGuiCol_TextDisabled, 0.48F, 0.53F, 0.61F);
    set_color(ImGuiCol_WindowBg, 0.055F, 0.063F, 0.078F);
    set_color(ImGuiCol_ChildBg, 0.070F, 0.080F, 0.098F);
    set_color(ImGuiCol_PopupBg, 0.075F, 0.085F, 0.105F, 0.98F);
    set_color(ImGuiCol_Border, 0.18F, 0.21F, 0.27F);
    set_color(ImGuiCol_BorderShadow, 0.0F, 0.0F, 0.0F, 0.0F);
    set_color(ImGuiCol_FrameBg, 0.11F, 0.13F, 0.17F);
    set_color(ImGuiCol_FrameBgHovered, 0.16F, 0.20F, 0.27F);
    set_color(ImGuiCol_FrameBgActive, 0.19F, 0.27F, 0.41F);
    set_color(ImGuiCol_TitleBg, 0.095F, 0.108F, 0.135F);
    set_color(ImGuiCol_TitleBgActive, 0.125F, 0.155F, 0.205F);
    set_color(ImGuiCol_TitleBgCollapsed, 0.080F, 0.092F, 0.115F);
    set_color(ImGuiCol_MenuBarBg, 0.080F, 0.092F, 0.115F);
    set_color(ImGuiCol_ScrollbarBg, 0.045F, 0.052F, 0.066F);
    set_color(ImGuiCol_ScrollbarGrab, 0.22F, 0.27F, 0.36F);
    set_color(ImGuiCol_ScrollbarGrabHovered, 0.28F, 0.38F, 0.55F);
    set_color(ImGuiCol_ScrollbarGrabActive, 0.23F, 0.45F, 0.85F);
    set_color(ImGuiCol_CheckMark, 0.36F, 0.64F, 1.0F);
    set_color(ImGuiCol_SliderGrab, 0.28F, 0.54F, 0.95F);
    set_color(ImGuiCol_SliderGrabActive, 0.40F, 0.68F, 1.0F);
    set_color(ImGuiCol_Button, 0.13F, 0.16F, 0.21F);
    set_color(ImGuiCol_ButtonHovered, 0.18F, 0.28F, 0.45F);
    set_color(ImGuiCol_ButtonActive, 0.20F, 0.38F, 0.70F);
    set_color(ImGuiCol_Header, 0.16F, 0.32F, 0.58F);
    set_color(ImGuiCol_HeaderHovered, 0.21F, 0.40F, 0.70F);
    set_color(ImGuiCol_HeaderActive, 0.23F, 0.45F, 0.85F);
    set_color(ImGuiCol_Separator, 0.18F, 0.21F, 0.27F);
    set_color(ImGuiCol_SeparatorHovered, 0.25F, 0.45F, 0.75F);
    set_color(ImGuiCol_SeparatorActive, 0.30F, 0.55F, 0.95F);
    set_color(ImGuiCol_ResizeGrip, 0.20F, 0.30F, 0.48F);
    set_color(ImGuiCol_ResizeGripHovered, 0.25F, 0.45F, 0.75F);
    set_color(ImGuiCol_ResizeGripActive, 0.25F, 0.50F, 0.90F);
    set_color(ImGuiCol_Tab, 0.095F, 0.11F, 0.14F);
    set_color(ImGuiCol_TabHovered, 0.22F, 0.38F, 0.62F);
    set_color(ImGuiCol_TabSelected, 0.15F, 0.26F, 0.44F);
    set_color(ImGuiCol_TabSelectedOverline, 0.30F, 0.56F, 0.98F);
    set_color(ImGuiCol_TabDimmed, 0.075F, 0.085F, 0.105F);
    set_color(ImGuiCol_TabDimmedSelected, 0.11F, 0.17F, 0.27F);
    set_color(ImGuiCol_TabDimmedSelectedOverline, 0.20F, 0.36F, 0.62F);
    set_color(ImGuiCol_DockingPreview, 0.23F, 0.45F, 0.85F, 0.70F);
    set_color(ImGuiCol_DockingEmptyBg, 0.045F, 0.052F, 0.066F);
    set_color(ImGuiCol_PlotLines, 0.40F, 0.68F, 1.0F);
    set_color(ImGuiCol_PlotLinesHovered, 0.60F, 0.82F, 1.0F);
    set_color(ImGuiCol_PlotHistogram, 0.28F, 0.54F, 0.95F);
    set_color(ImGuiCol_PlotHistogramHovered, 0.40F, 0.68F, 1.0F);
    set_color(ImGuiCol_TableHeaderBg, 0.10F, 0.12F, 0.16F);
    set_color(ImGuiCol_TableBorderStrong, 0.20F, 0.24F, 0.31F);
    set_color(ImGuiCol_TableBorderLight, 0.14F, 0.17F, 0.22F);
    set_color(ImGuiCol_TableRowBg, 0.055F, 0.063F, 0.078F);
    set_color(ImGuiCol_TableRowBgAlt, 0.065F, 0.075F, 0.095F);
    set_color(ImGuiCol_TextLink, 0.32F, 0.60F, 0.98F);
    set_color(ImGuiCol_TextSelectedBg, 0.23F, 0.45F, 0.85F, 0.45F);
    set_color(ImGuiCol_DragDropTarget, 0.36F, 0.64F, 1.0F, 0.90F);
    set_color(ImGuiCol_NavCursor, 0.23F, 0.45F, 0.85F);
    set_color(ImGuiCol_NavWindowingHighlight, 0.35F, 0.60F, 0.98F);
    set_color(ImGuiCol_NavWindowingDimBg, 0.02F, 0.025F, 0.035F, 0.55F);
    set_color(ImGuiCol_ModalWindowDimBg, 0.02F, 0.025F, 0.035F, 0.65F);
#endif
}

} // namespace lsg::editor
