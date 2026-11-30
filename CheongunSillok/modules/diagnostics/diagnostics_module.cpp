#include "engine/module.hpp"
#include "engine/ui_kit.hpp"

#ifdef CHEONGUN_HAS_IMGUI
#include "imgui.h"
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <cstring>
#include <string>

namespace cheongun {

class DiagnosticsModule final : public IModule {
public:
    const char* id() const override { return "diagnostics"; }
    const char* title() const override { return "진단 콘솔"; }
    const char* icon_key() const override { return "console"; }
    SidebarGroup group() const override { return SidebarGroup::System; }
    int sort_order() const override { return 900; }

    void on_render(AppContext& ctx) override {
#ifdef CHEONGUN_HAS_IMGUI
        const auto& pal = ctx.theme.palette();

        ImGui::Text("엔진 진단 콘솔 · 한국어 상세 로그");
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::TextDisabled("로그 파일: %s (30일 자동 보관)", ctx.logger.current_log_path().c_str());
        ImGui::Dummy(ImVec2(0.0f, 10.0f));

        ImGui::SetNextItemWidth(260.0f);
        ImGui::InputTextWithHint("##LogFilter", "모듈명 또는 메시지 검색...", filter_buf_, sizeof(filter_buf_));
        ImGui::SameLine();

        const char* levels[] = {"전체", "상세+", "정보+", "주의+", "오류만"};
        ImGui::SetNextItemWidth(110.0f);
        ImGui::Combo("##MinLevel", &level_filter_, levels, 5);
        ImGui::SameLine();

        if (ImGui::Button("화면 지우기")) ctx.logger.clear_memory_buffer();
        ImGui::SameLine();
        if (ImGui::Button("로그 폴더 열기")) {
#ifdef _WIN32
            ShellExecuteA(nullptr, "open", ctx.logger.log_directory().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
        }
        ImGui::SameLine();
        if (ImGui::Button("테스트 로그 기록")) {
            CG_LOG_INFO("진단 콘솔", "사용자가 수동 테스트 로그를 기록했습니다.");
        }

        ImGui::Dummy(ImVec2(0.0f, 10.0f));

        UiKit::begin_card("##LogStreamCard", pal, 0.0f, 0.0f);
        const auto entries = ctx.logger.recent_entries(400);
        const std::string kw(filter_buf_);

        for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
            const auto& e = *it;
            if (level_filter_ > 0 && static_cast<int>(e.level) < (level_filter_ - 1)) continue;
            if (!kw.empty()) {
                std::string hay = e.source_module + " " + e.function_name + " " + e.message;
                if (hay.find(kw) == std::string::npos) continue;
            }

            Color4 c = pal.text_primary;
            if (e.level == LogLevel::Warn) c = pal.status_warn;
            else if (e.level == LogLevel::Error) c = pal.status_danger;
            else if (e.level == LogLevel::Debug) c = pal.text_muted;

            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(c.r, c.g, c.b, 1.0f));
            ImGui::TextWrapped("[%s] [%s] [%s::%s] %s",
                               e.timestamp.c_str(),
                               Logger::level_korean(e.level),
                               e.source_module.c_str(),
                               e.function_name.c_str(),
                               e.message.c_str());
            ImGui::PopStyleColor();
        }
        UiKit::end_card();
#else
        (void)ctx;
#endif
    }

private:
    char filter_buf_[128]{};
    int level_filter_ = 0;
};

CHEONGUN_REGISTER_MODULE(DiagnosticsModule)

}  // namespace cheongun
