#include "engine/module.hpp"
#include "engine/ui_kit.hpp"

#ifdef CHEONGUN_HAS_IMGUI
#include "imgui.h"
#endif

namespace cheongun {

class HomeModule final : public IModule {
public:
    const char* id() const override { return "home"; }
    const char* title() const override { return "홈 대시보드"; }
    const char* icon_key() const override { return "home"; }
    SidebarGroup group() const override { return SidebarGroup::Main; }
    int sort_order() const override { return 1; }

    void on_init(AppContext& ctx) override {
        ctx.logger.log(LogLevel::Info, title(), __func__, "Phase 1 엔진 프리뷰 홈 화면이 준비되었습니다.");
    }

    void on_render(AppContext& ctx) override {
#ifdef CHEONGUN_HAS_IMGUI
        const auto& pal = ctx.theme.palette();

        ImGui::Text("청운실록 (靑雲實錄) — 청운마루 관리 엔진 v3.0");
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 140.0f);
        if (ImGui::Button(ctx.is_fullscreen ? "창 모드로 (F11)" : "전체화면 (F11)")) {
            if (ctx.toggle_fullscreen) ctx.toggle_fullscreen();
        }
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        UiKit::draw_badge("Phase 1 · 코어 엔진 & 디자인 시스템 가동중", pal.accent_warm, pal.accent_warm);
        ImGui::Dummy(ImVec2(0.0f, 14.0f));

        const float card_w = (ImGui::GetContentRegionAvail().x - 16.0f) * 0.5f;
        UiKit::begin_card("##CardEngineStatus", pal, card_w, 175.0f);
        ImGui::Text("엔진 상태");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::TextWrapped("렌더링: Dear ImGui + Win32 + OpenGL2 (Winlator 호환)");
        ImGui::TextWrapped("현재 테마: %s (config.ini 자동 기억)",
                           ctx.theme.is_dark() ? "깊은 서재 (다크)" : "따뜻한 서재 (라이트)");
        ImGui::TextWrapped("사이드바 상태: %s",
                           ctx.theme.sidebar_collapsed() ? "접힘 (아이콘)" : "펼침");
        UiKit::end_card();

        ImGui::SameLine(0.0f, 16.0f);

        UiKit::begin_card("##CardNextPhase", pal, card_w, 175.0f);
        ImGui::Text("다음 적층 단계 (Phase 2 ~ 3)");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::BulletText("Phase 2: 암호화 SQLite DB · NFC 동적 로더 · 트레이 · 듀얼모니터");
        ImGui::BulletText("Phase 3: 청운지기 CRUD · NFC 출결/맞교대 · 당번/통계 · 추천도서");
        ImGui::BulletText("후배 확장: modules/ 폴더에 파일 1개 추가 시 자동 인식");
        UiKit::end_card();
#else
        (void)ctx;
#endif
    }
};

CHEONGUN_REGISTER_MODULE(HomeModule)

}  // namespace cheongun
