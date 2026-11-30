#pragma once

#include <string>

namespace cheongun {

enum class ThemeMode {
    Light = 0,
    Dark = 1
};

struct Color4 {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

struct ThemePalette {
    Color4 bg_canvas;
    Color4 bg_sidebar;
    Color4 bg_sidebar_hover;
    Color4 bg_sidebar_active;
    Color4 bg_surface;
    Color4 bg_surface_alt;
    Color4 border_subtle;
    Color4 text_primary;
    Color4 text_muted;
    Color4 text_on_sidebar;
    Color4 accent_primary;
    Color4 accent_warm;
    Color4 status_ok;
    Color4 status_warn;
    Color4 status_danger;
};

class ThemeManager {
public:
    void set_mode(ThemeMode mode);
    ThemeMode mode() const { return mode_; }
    bool is_dark() const { return mode_ == ThemeMode::Dark; }
    void toggle();

    const ThemePalette& palette() const { return palette_; }
    void apply_imgui_style() const;

    bool load_config(const std::string& config_path = "config.ini");
    bool save_config(const std::string& config_path = "config.ini") const;

    bool sidebar_collapsed() const { return sidebar_collapsed_; }
    void set_sidebar_collapsed(bool collapsed);

    static ThemePalette make_light_palette();
    static ThemePalette make_dark_palette();

private:
    ThemeMode mode_ = ThemeMode::Light;
    bool sidebar_collapsed_ = false;
    ThemePalette palette_ = make_light_palette();
};

}  // namespace cheongun
