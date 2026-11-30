#include "theme.hpp"
#include "logger.hpp"

#ifdef CHEONGUN_HAS_IMGUI
#include "imgui.h"
#endif

#include <fstream>
#include <string>

namespace cheongun {

namespace {

constexpr Color4 hex_color(unsigned int rgb, float alpha = 1.0f) {
    return Color4{
        static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
        static_cast<float>(rgb & 0xFF) / 255.0f,
        alpha};
}

#ifdef CHEONGUN_HAS_IMGUI
ImVec4 to_imvec4(const Color4& c) { return ImVec4(c.r, c.g, c.b, c.a); }
#endif

}  // namespace

ThemePalette ThemeManager::make_light_palette() {
    ThemePalette p;
    p.bg_canvas         = hex_color(0xF7F5F0);
    p.bg_sidebar        = hex_color(0x1E3A5F);
    p.bg_sidebar_hover  = hex_color(0x284B78);
    p.bg_sidebar_active = hex_color(0x325C91);
    p.bg_surface        = hex_color(0xFFFFFF);
    p.bg_surface_alt    = hex_color(0xEFECE4);
    p.border_subtle     = hex_color(0xE4DFD3);
    p.text_primary      = hex_color(0x1F242B);
    p.text_muted        = hex_color(0x6B7280);
    p.text_on_sidebar   = hex_color(0xF5F7FA);
    p.accent_primary    = hex_color(0x1E3A5F);
    p.accent_warm       = hex_color(0xB87D4B);
    p.status_ok         = hex_color(0x2E7D5B);
    p.status_warn       = hex_color(0xC87D20);
    p.status_danger     = hex_color(0xC44536);
    return p;
}

ThemePalette ThemeManager::make_dark_palette() {
    ThemePalette p;
    p.bg_canvas         = hex_color(0x16191F);
    p.bg_sidebar        = hex_color(0x101824);
    p.bg_sidebar_hover  = hex_color(0x1A273A);
    p.bg_sidebar_active = hex_color(0x243652);
    p.bg_surface        = hex_color(0x1F242D);
    p.bg_surface_alt    = hex_color(0x262C36);
    p.border_subtle     = hex_color(0x2E3542);
    p.text_primary      = hex_color(0xECEEF2);
    p.text_muted        = hex_color(0x9CA3AF);
    p.text_on_sidebar   = hex_color(0xE5E9F0);
    p.accent_primary    = hex_color(0x5B8DEF);
    p.accent_warm       = hex_color(0xD49A6A);
    p.status_ok         = hex_color(0x4ADE80);
    p.status_warn       = hex_color(0xFBBF24);
    p.status_danger     = hex_color(0xF87171);
    return p;
}

void ThemeManager::set_mode(ThemeMode mode) {
    mode_ = mode;
    palette_ = (mode_ == ThemeMode::Dark) ? make_dark_palette() : make_light_palette();
    apply_imgui_style();
}

void ThemeManager::toggle() {
    set_mode(mode_ == ThemeMode::Light ? ThemeMode::Dark : ThemeMode::Light);
    save_config();
    CG_LOG_INFO("테마", std::string("화면 테마를 '") + (is_dark() ? "깊은 서재(다크)" : "따뜻한 서재(라이트)") + "' 모드로 변경했습니다.");
}

void ThemeManager::set_sidebar_collapsed(bool collapsed) {
    sidebar_collapsed_ = collapsed;
    save_config();
}

void ThemeManager::apply_imgui_style() const {
#ifdef CHEONGUN_HAS_IMGUI
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(18.0f, 18.0f);
    style.FramePadding = ImVec2(12.0f, 7.0f);
    style.ItemSpacing = ImVec2(10.0f, 10.0f);
    style.WindowRounding = 0.0f;
    style.ChildRounding = 12.0f;
    style.FrameRounding = 8.0f;
    style.PopupRounding = 10.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 8.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg]         = to_imvec4(palette_.bg_canvas);
    c[ImGuiCol_ChildBg]          = to_imvec4(palette_.bg_surface);
    c[ImGuiCol_PopupBg]          = to_imvec4(palette_.bg_surface);
    c[ImGuiCol_Border]           = to_imvec4(palette_.border_subtle);
    c[ImGuiCol_Text]             = to_imvec4(palette_.text_primary);
    c[ImGuiCol_TextDisabled]     = to_imvec4(palette_.text_muted);
    c[ImGuiCol_FrameBg]          = to_imvec4(palette_.bg_surface_alt);
    c[ImGuiCol_FrameBgHovered]   = to_imvec4(palette_.border_subtle);
    c[ImGuiCol_FrameBgActive]    = to_imvec4(palette_.bg_surface);
    c[ImGuiCol_Button]           = to_imvec4(palette_.accent_primary);
    c[ImGuiCol_ButtonHovered]    = to_imvec4(palette_.bg_sidebar_hover);
    c[ImGuiCol_ButtonActive]     = to_imvec4(palette_.bg_sidebar_active);
    c[ImGuiCol_Header]           = to_imvec4(palette_.bg_surface_alt);
    c[ImGuiCol_HeaderHovered]    = to_imvec4(palette_.border_subtle);
    c[ImGuiCol_HeaderActive]     = to_imvec4(palette_.accent_primary);
    c[ImGuiCol_TableHeaderBg]    = to_imvec4(palette_.bg_surface_alt);
    c[ImGuiCol_TableBorderLight] = to_imvec4(palette_.border_subtle);
    c[ImGuiCol_TableBorderStrong]= to_imvec4(palette_.border_subtle);
#endif
}

bool ThemeManager::load_config(const std::string& config_path) {
    std::ifstream ifs(config_path);
    if (!ifs) {
        set_mode(ThemeMode::Light);
        return false;
    }
    std::string line;
    ThemeMode loaded_mode = ThemeMode::Light;
    bool loaded_collapsed = false;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string k = line.substr(0, pos);
        std::string v = line.substr(pos + 1);
        if (k == "theme" && v == "dark") loaded_mode = ThemeMode::Dark;
        else if (k == "sidebar_collapsed" && v == "1") loaded_collapsed = true;
    }
    sidebar_collapsed_ = loaded_collapsed;
    set_mode(loaded_mode);
    return true;
}

bool ThemeManager::save_config(const std::string& config_path) const {
    std::ofstream ofs(config_path, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs << "theme=" << (is_dark() ? "dark" : "light") << "\n";
    ofs << "sidebar_collapsed=" << (sidebar_collapsed_ ? "1" : "0") << "\n";
    return true;
}

}  // namespace cheongun
