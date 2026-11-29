# 청운실록 (靑雲實錄) v3.0 — 엔진 아키텍처 설계서 (`ARCHITECTURE.md`)

> 후배 개발자가 **10분 안에 전체 구조를 파악하고 새 기능을 안전하게 추가**할 수 있도록 설계한 청운 엔진의 청사진입니다.

## 1. 핵심 설계 철학
1. **엔진과 기능의 완전한 분리**: `engine/`은 화면 틀, 테마, 라우팅, 로그만 담당하고, 도서관 기능은 모두 `modules/` 아래 독립 모듈로 분리합니다.
2. **파일 1~2개로 기능 추가**: 새 모듈은 `IModule`을 상속받아 `App::register_module()`에 한 줄만 등록하면 사이드바 메뉴와 화면이 자동으로 붙습니다.
3. **Winlator & 구형 PC 동시 호환**: OpenGL2 + Win32 백엔드를 사용하고, 하드웨어 DLL은 런타임 동적 로딩(`LoadLibraryW`)으로 처리합니다.
4. **장애 격리 & 상세 로깅**: 모든 저장·NFC·UI 이벤트는 `logs/cheongun_YYYYMMDD.log`에 기록되며, 앱 내부 진단 콘솔에서 실시간 확인할 수 있습니다.

## 2. 목표 폴더 구조 (v3.0)
```text
CheongunSillok/
├── CMakeLists.txt
├── toolchain-mingw64.cmake
├── build.sh
├── docs/ (SPEC.md, ROADMAP.md, ARCHITECTURE.md, DESIGN_SYSTEM.md)
├── third_party/ (imgui/, sqlite3/)
├── engine/ (app, module, event_bus, theme, ui_kit, icons, logger)
├── infra/ (database, nfc_manager, tray_host, display_window, auth)
└── modules/ (_template, home, members, attendance, duty_stats, student_display)
```

## 3. 모듈 인터페이스 (`IModule`) 규약
```cpp
namespace cheongun {

struct AppContext {
    ThemeManager& theme;
    Logger& logger;
    EventBus& events;
};

class IModule {
public:
    virtual ~IModule() = default;
    virtual const char* id() const = 0;
    virtual const char* title() const = 0;
    virtual const char* icon_key() const = 0;
    virtual void on_init(AppContext& ctx) {}
    virtual void on_render(AppContext& ctx) = 0;
    virtual void on_shutdown() {}
};

}  // namespace cheongun
```
