#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>

#include "app_gui.hpp"
#include "storage.hpp"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/,
                    PWSTR /*pCmdLine*/, int nCmdShow) {
    INITCOMMONCONTROLSEX icex{};
    icex.dwSize = sizeof(icex);
    icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    sillok::DataStore store("data");
    store.load();

    sillok::AppWindow app(hInstance, store);
    if (!app.create(nCmdShow)) {
        MessageBoxW(nullptr, L"청운실록 창을 초기화하지 못했습니다.", L"청운실록 - 오류", MB_ICONERROR | MB_OK);
        return 1;
    }

    return app.run_message_loop();
}

#else

#include <iostream>

int main() {
    std::cout << "청운실록 v2.0 (CheongunSillok)은 Windows x86_64 네이티브 GUI 프로그램입니다.\n"
              << "Debian ARM64 환경에서 ./build.sh 또는 CMake로 크로스 컴파일해 주세요.\n";
    return 0;
}

#endif

#include "app_gui.hpp"
#include "storage.hpp"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/,
                    PWSTR /*pCmdLine*/, int nCmdShow) {
    INITCOMMONCONTROLSEX icex{};
    icex.dwSize = sizeof(icex);
    icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    sillok::DataStore store("data");
    store.load();

    sillok::AppWindow app(hInstance, store);
    if (!app.create(nCmdShow)) {
        MessageBoxW(nullptr, L"청운실록 창을 초기화하지 못했습니다.", L"청운실록 - 오류", MB_ICONERROR | MB_OK);
        return 1;
    }

    return app.run_message_loop();
}

#else

#include <iostream>

int main() {
    std::cout << "청운실록 (CheongunSillok)은 Windows x86_64 네이티브 GUI 프로그램입니다.\n"
              << "Debian ARM64 환경에서 ./build.sh 또는 CMake로 크로스 컴파일해 주세요.\n";
    return 0;
}

#endif
