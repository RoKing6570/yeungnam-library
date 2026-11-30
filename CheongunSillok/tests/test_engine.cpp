#include "engine/app.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace cheongun {

class FaultyTestModule final : public IModule {
public:
    const char* id() const override { return "faulty_test"; }
    const char* title() const override { return "예외테스트"; }
    int sort_order() const override { return 999; }

    void on_init(AppContext&) override {
        throw std::runtime_error("의도된 초기화 오류 테스트");
    }
    void on_render(AppContext&) override {}
};

CHEONGUN_REGISTER_MODULE(FaultyTestModule)

}  // namespace cheongun

int main() {
    const std::string tmp_dir = "tmp_engine_test";
    std::error_code ec;
    fs::remove_all(tmp_dir, ec);
    fs::create_directories(tmp_dir, ec);

    const std::string cfg = tmp_dir + "/config.ini";
    const std::string logs = tmp_dir + "/logs";

    cheongun::App app;
    assert(app.init(cfg, logs));
    assert(app.modules().size() >= 3);

    bool found_faulty = false;
    bool found_home_ok = false;
    for (const auto& m : app.modules()) {
        if (std::string(m.instance->id()) == "faulty_test") {
            assert(m.faulted);
            found_faulty = true;
        }
        if (std::string(m.instance->id()) == "home") {
            assert(!m.faulted);
            found_home_ok = true;
        }
    }
    assert(found_faulty && found_home_ok);

    assert(!app.theme().is_dark());
    app.theme().toggle();
    assert(app.theme().is_dark());
    app.theme().save_config(cfg);

    cheongun::ThemeManager reloaded_theme;
    assert(reloaded_theme.load_config(cfg));
    assert(reloaded_theme.is_dark());

    int received = 0;
    app.events().subscribe("test.ping", [&](const std::string&, const std::any& p) {
        received = std::any_cast<int>(p);
    });
    app.events().publish("test.ping", 42);
    assert(received == 42);

    assert(!cheongun::Logger::instance().recent_entries().empty());

    app.shutdown();
    fs::remove_all(tmp_dir, ec);
    std::cout << "[PASS] 청운실록 v3.0 코어 엔진 단위 테스트 모두 통과!\n";
    return 0;
}
