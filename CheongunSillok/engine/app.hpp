#pragma once

#include "module.hpp"

#include <string>
#include <vector>

namespace cheongun {

class App {
public:
    App() = default;

    bool init(const std::string& config_path = "config.ini",
              const std::string& log_dir = "logs");
    void render_frame();
    void shutdown();

    const std::vector<RegisteredModule>& modules() const { return modules_; }
    std::size_t active_index() const { return active_idx_; }
    void select_module(std::size_t idx);

    ThemeManager& theme() { return theme_; }
    EventBus& events() { return events_; }

    void set_fullscreen_callback(std::function<void()> cb, bool* fullscreen_state_ptr);

private:
    void init_modules_safely();
    void render_sidebar(float height);
    void render_active_module(float width, float height);

    ThemeManager theme_;
    EventBus events_;
    std::vector<RegisteredModule> modules_;
    std::size_t active_idx_ = 0;
    std::string config_path_ = "config.ini";
    bool* fullscreen_ptr_ = nullptr;
    std::function<void()> toggle_fullscreen_cb_;
};

}  // namespace cheongun
