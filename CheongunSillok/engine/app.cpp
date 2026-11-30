#include "app.hpp"
#include "icons.hpp"
#include "ui_kit.hpp"

#ifdef CHEONGUN_HAS_IMGUI
#include "imgui.h"
#endif

#include <exception>

namespace cheongun {

bool App::init(const std::string& config_path, const std::string& log_dir) {
    config_path_ = config_path;
    Logger::instance().init(log_dir, 30);
    CG_LOG_INFO("엔진", "청운실록 v3.0 엔진 초기화를 시작합니다.");

    theme_.load_config(config_path_);
    modules_ = ModuleRegistry::instance().instantiate_all();
    CG_LOG_INFO("엔진", "자동 등록된 모듈 수: " + std::to_string(modules_.size()) + "개");

    init_modules_safely();
    return true;
}

void App::set_fullscreen_callback(std::function<void()> cb, bool* fullscreen_state_ptr) {
    toggle_fullscreen_cb_ = std::move(cb);
    fullscreen_ptr_ = fullscreen_state_ptr;
}

void App::init_modules_safely() {
    AppContext ctx{
        theme_,
        Logger::instance(),
        events_,
        fullscreen_ptr_ ? *fullscreen_ptr_ : false,
        toggle_fullscreen_cb_};

    for (auto& entry : modules_) {
        try {
            entry.instance->on_init(ctx);
            CG_LOG_INFO(entry.instance->title(), "모듈 초기화 완료 (ID: " + std::string(entry.instance->id()) + ")");
        } catch (const std::exception& e) {
            entry.faulted = true;
            entry.last_error = e.what();
            CG_LOG_ERROR(entry.instance->title(),
                         std::string("모듈 초기화 중 예외가 발생해 격리되었습니다: ") + e.what());
        } catch (...) {
            entry.faulted = true;
            entry.last_error = "알 수 없는 내부 예외";
            CG_LOG_ERROR(entry.instance->title(), "모듈 초기화 중 알 수 없는 예외가 발생해 격리되었습니다.");
        }
    }
}

void App::select_module(std::size_t idx) {
    if (idx < modules_.size()) active_idx_ = idx;
}

void App::render_frame() {
#ifdef CHEONGUN_HAS_IMGUI
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);

    ImGuiWindowFlags root_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                  ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##CheongunRoot", nullptr, root_flags);
    ImGui::PopStyleVar();

    const float sidebar_w = theme_.sidebar_collapsed() ? 68.0f : 224.0f;
    const float total_h = vp->WorkSize.y;
    const float content_w = vp->WorkSize.x - sidebar_w;

    render_sidebar(total_h);
    ImGui::SameLine(0.0f, 0.0f);
    render_active_module(content_w, total_h);

    ImGui::End();
#endif
}

void App::render_sidebar(float height) {
#ifdef CHEONGUN_HAS_IMGUI
    const auto& pal = theme_.palette();
    const bool collapsed = theme_.sidebar_collapsed();
    const float width = collapsed ? 68.0f : 224.0f;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(pal.bg_sidebar.r, pal.bg_sidebar.g, pal.bg_sidebar.b, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 16.0f));
    ImGui::BeginChild("##Sidebar", ImVec2(width, height), 0);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 icon_col = IM_COL32(
        static_cast<int>(pal.text_on_sidebar.r * 255),
        static_cast<int>(pal.text_on_sidebar.g * 255),
        static_cast<int>(pal.text_on_sidebar.b * 255), 255);

    if (!collapsed) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(pal.text_on_sidebar.r, pal.text_on_sidebar.g, pal.text_on_sidebar.b, 1.0f));
        ImGui::TextUnformatted("청운실록");
        ImGui::PopStyleColor();
        ImGui::SameLine(width - 42.0f);
    }
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(pal.bg_sidebar_hover.r, pal.bg_sidebar_hover.g, pal.bg_sidebar_hover.b, 0.6f));
    if (ImGui::Button("##ToggleSidebar", ImVec2(30.0f, 28.0f))) {
        theme_.set_sidebar_collapsed(!collapsed);
    }
    ImVec2 bmin = ImGui::GetItemRectMin();
    ImVec2 bmax = ImGui::GetItemRectMax();
    draw_vector_icon(dl, collapsed ? IconType::Expand : IconType::Collapse,
                     ImVec2((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f), 16.0f, icon_col);
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(0.0f, 12.0f));

    auto draw_nav_group = [&](SidebarGroup target_group) {
        for (std::size_t i = 0; i < modules_.size(); ++i) {
            const auto& entry = modules_[i];
            if (entry.instance->group() != target_group) continue;
            const bool active = (i == active_idx_);
            ImVec4 btn_col = active
                ? ImVec4(pal.bg_sidebar_active.r, pal.bg_sidebar_active.g, pal.bg_sidebar_active.b, 1.0f)
                : ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, btn_col);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(pal.bg_sidebar_hover.r, pal.bg_sidebar_hover.g, pal.bg_sidebar_hover.b, 0.85f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));

            std::string btn_id = std::string("##nav_") + entry.instance->id();
            if (ImGui::Button(btn_id.c_str(), ImVec2(width - 24.0f, 38.0f))) {
                active_idx_ = i;
            }
            ImVec2 rmin = ImGui::GetItemRectMin();
            ImVec2 rmax = ImGui::GetItemRectMax();

            const float icon_cx = collapsed ? (rmin.x + rmax.x) * 0.5f : (rmin.x + 20.0f);
            const float icon_cy = (rmin.y + rmax.y) * 0.5f;
            draw_vector_icon(dl, parse_icon_key(entry.instance->icon_key()),
                             ImVec2(icon_cx, icon_cy), 18.0f, icon_col);

            if (!collapsed) {
                dl->AddText(ImVec2(rmin.x + 40.0f, icon_cy - 7.5f), icon_col, entry.instance->title());
            }
            ImGui::PopStyleColor(3);
        }
    };

    draw_nav_group(SidebarGroup::Main);

    const float footer_y = height - 120.0f;
    if (ImGui::GetCursorPosY() < footer_y) ImGui::SetCursorPosY(footer_y);
    draw_nav_group(SidebarGroup::System);

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(pal.bg_sidebar_hover.r, pal.bg_sidebar_hover.g, pal.bg_sidebar_hover.b, 0.65f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    if (ImGui::Button("##ThemeToggle", ImVec2(width - 24.0f, 36.0f))) {
        theme_.toggle();
    }
    ImVec2 tmin = ImGui::GetItemRectMin();
    ImVec2 tmax = ImGui::GetItemRectMax();
    const float t_cx = collapsed ? (tmin.x + tmax.x) * 0.5f : (tmin.x + 20.0f);
    const float t_cy = (tmin.y + tmax.y) * 0.5f;
    draw_vector_icon(dl, IconType::Theme, ImVec2(t_cx, t_cy), 17.0f, icon_col);
    if (!collapsed) {
        dl->AddText(ImVec2(tmin.x + 40.0f, t_cy - 7.5f), icon_col,
                    theme_.is_dark() ? "라이트 서재로" : "다크 서재로");
    }
    ImGui::PopStyleColor(2);

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
#else
    (void)height;
#endif
}

void App::render_active_module(float width, float height) {
#ifdef CHEONGUN_HAS_IMGUI
    const auto& pal = theme_.palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(pal.bg_canvas.r, pal.bg_canvas.g, pal.bg_canvas.b, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 22.0f));
    ImGui::BeginChild("##MainCanvas", ImVec2(width, height), 0);

    if (active_idx_ < modules_.size()) {
        auto& entry = modules_[active_idx_];
        AppContext ctx{
            theme_,
            Logger::instance(),
            events_,
            fullscreen_ptr_ ? *fullscreen_ptr_ : false,
            toggle_fullscreen_cb_};

        if (entry.faulted) {
            UiKit::begin_card("##FaultCard", pal, 0.0f, 180.0f);
            UiKit::draw_badge("모듈 오류 격리됨", pal.status_danger, pal.status_danger);
            ImGui::Dummy(ImVec2(0.0f, 8.0f));
            ImGui::TextWrapped("'%s' 모듈에서 오류가 발생해 엔진이 안전하게 격리했습니다.",
                               entry.instance->title());
            ImGui::TextWrapped("상세 원인: %s", entry.last_error.c_str());
            if (ImGui::Button("모듈 다시 시도")) {
                entry.faulted = false;
                entry.last_error.clear();
            }
            UiKit::end_card();
        } else {
            try {
                entry.instance->on_render(ctx);
            } catch (const std::exception& e) {
                entry.faulted = true;
                entry.last_error = e.what();
                CG_LOG_ERROR(entry.instance->title(),
                             std::string("화면 렌더링 중 예외가 발생해 격리되었습니다: ") + e.what());
            } catch (...) {
                entry.faulted = true;
                entry.last_error = "알 수 없는 렌더링 예외";
                CG_LOG_ERROR(entry.instance->title(), "화면 렌더링 중 알 수 없는 예외가 발생해 격리되었습니다.");
            }
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
#else
    (void)width; (void)height;
#endif
}

void App::shutdown() {
    for (auto& entry : modules_) {
        if (!entry.faulted) {
            try { entry.instance->on_shutdown(); } catch (...) {}
        }
    }
    theme_.save_config(config_path_);
    CG_LOG_INFO("엔진", "청운실록 v3.0 엔진을 안전하게 종료했습니다.");
    Logger::instance().shutdown();
}

}  // namespace cheongun
