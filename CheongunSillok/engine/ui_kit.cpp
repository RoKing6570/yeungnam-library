#include "ui_kit.hpp"

#ifdef CHEONGUN_HAS_IMGUI
#include "imgui.h"
#endif

namespace cheongun {

namespace UiKit {

bool begin_card(const char* id, const ThemePalette& pal, float width, float height) {
#ifdef CHEONGUN_HAS_IMGUI
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(pal.bg_surface.r, pal.bg_surface.g, pal.bg_surface.b, pal.bg_surface.a));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(pal.border_subtle.r, pal.border_subtle.g, pal.border_subtle.b, pal.border_subtle.a));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 18.0f));
    return ImGui::BeginChild(id, ImVec2(width, height), ImGuiChildFlags_Borders);
#else
    (void)id; (void)pal; (void)width; (void)height;
    return true;
#endif
}

void end_card() {
#ifdef CHEONGUN_HAS_IMGUI
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
#endif
}

void draw_badge(const char* text, const Color4& bg_color, const Color4& text_color) {
#ifdef CHEONGUN_HAS_IMGUI
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(bg_color.r, bg_color.g, bg_color.b, 0.16f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(bg_color.r, bg_color.g, bg_color.b, 0.22f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(bg_color.r, bg_color.g, bg_color.b, 0.22f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(text_color.r, text_color.g, text_color.b, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 999.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 4.0f));
    ImGui::SmallButton(text);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);
#else
    (void)text; (void)bg_color; (void)text_color;
#endif
}

}  // namespace UiKit

}  // namespace cheongun
