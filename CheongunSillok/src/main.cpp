#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <gl/GL.h>
#include <shellapi.h>

#include "imgui.h"
#include "imgui_impl_opengl2.h"
#include "imgui_impl_win32.h"

#include "engine/app.hpp"
#include "engine/logger.hpp"

#include <string>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

constexpr UINT WM_TRAYICON = WM_APP + 50;
constexpr UINT ID_TRAY_SHOW = 2001;
constexpr UINT ID_TRAY_EXIT = 2002;
constexpr int IDR_EMBEDDED_FONT = 101;

HDC g_hdc = nullptr;
HGLRC g_hrc = nullptr;
int g_width = 1280;
int g_height = 760;
bool g_is_fullscreen = false;
bool g_really_quit = false;
WINDOWPLACEMENT g_prev_placement{sizeof(WINDOWPLACEMENT)};
NOTIFYICONDATAW g_nid{};

void toggle_fullscreen(HWND hwnd) {
    DWORD style = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE));
    if (!g_is_fullscreen) {
        MONITORINFO mi{sizeof(MONITORINFO)};
        if (GetWindowPlacement(hwnd, &g_prev_placement) &&
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_is_fullscreen = true;
        }
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &g_prev_placement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_is_fullscreen = false;
    }
}

void init_tray_icon(HWND hwnd) {
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd = hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    lstrcpynW(g_nid.szTip, L"청운실록 (靑雲實錄) - 백그라운드 실행 중", ARRAYSIZE(g_nid.szTip));
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void remove_tray_icon() { Shell_NotifyIconW(NIM_DELETE, &g_nid); }

void show_tray_menu(HWND hwnd) {
    POINT pt{};
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, L"청운실록 열기");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"프로그램 완전 종료");
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
}

bool create_opengl_context(HWND hwnd) {
    g_hdc = GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(g_hdc, &pfd);
    if (pf == 0 || !SetPixelFormat(g_hdc, pf, &pfd)) return false;
    g_hrc = wglCreateContext(g_hdc);
    if (!g_hrc || !wglMakeCurrent(g_hdc, g_hrc)) return false;
    return true;
}

void load_korean_font(HINSTANCE hInstance) {
    ImGuiIO& io = ImGui::GetIO();
    const ImWchar* kr_ranges = io.Fonts->GetGlyphRangesKorean();

    HRSRC res = FindResourceW(hInstance, MAKEINTRESOURCEW(IDR_EMBEDDED_FONT), RT_RCDATA);
    if (res) {
        HGLOBAL hdata = LoadResource(hInstance, res);
        DWORD sz = SizeofResource(hInstance, res);
        void* ptr = hdata ? LockResource(hdata) : nullptr;
        if (ptr && sz > 0) {
            ImFontConfig cfg;
            cfg.FontDataOwnedByAtlas = false;
            if (io.Fonts->AddFontFromMemoryTTF(ptr, static_cast<int>(sz), 17.5f, &cfg, kr_ranges)) {
                CG_LOG_INFO("폰트", "실행 파일 내장 한글 폰트를 성공적으로 불러왔습니다.");
                return;
            }
        }
    }

    const char* fallbacks[] = {
        "assets/fonts/font.ttf",
        "C:\\Windows\\Fonts\\malgun.ttf",
        "C:\\Windows\\Fonts\\gulim.ttc"
    };
    for (const char* path : fallbacks) {
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            if (io.Fonts->AddFontFromFileTTF(path, 17.5f, nullptr, kr_ranges)) {
                CG_LOG_INFO("폰트", std::string("시스템 한글 폰트 폴백 로드 완료: ") + path);
                return;
            }
        }
    }
    CG_LOG_WARN("폰트", "한글 폰트를 찾지 못해 기본 내장 영문 폰트로 실행됩니다.");
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return TRUE;

    switch (msg) {
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                g_width = LOWORD(lParam);
                g_height = HIWORD(lParam);
            }
            return 0;

        case WM_KEYDOWN:
            if (wParam == VK_F11) {
                toggle_fullscreen(hwnd);
                return 0;
            }
            break;

        case WM_TRAYICON:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
                ShowWindow(hwnd, SW_SHOW);
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            } else if (lParam == WM_RBUTTONUP) {
                show_tray_menu(hwnd);
            }
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == ID_TRAY_SHOW) {
                ShowWindow(hwnd, SW_SHOW);
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
                return 0;
            }
            if (LOWORD(wParam) == ID_TRAY_EXIT) {
                g_really_quit = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            if (!g_really_quit) {
                ShowWindow(hwnd, SW_HIDE);
                CG_LOG_INFO("창관리", "창을 닫아 시스템 트레이(백그라운드) 모드로 전환했습니다.");
                return 0;
            }
            break;

        case WM_DESTROY:
            remove_tray_icon();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"CheongunSillokEngineV3";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName,
        L"청운실록 (靑雲實錄) v3.0 — 청운마루 관리 엔진",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, g_width, g_height,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd || !create_opengl_context(hwnd)) {
        MessageBoxW(nullptr, L"OpenGL2 그래픽 컨텍스트 초기화에 실패했습니다.", L"청운실록 오류", MB_ICONERROR | MB_OK);
        return 1;
    }

    init_tray_icon(hwnd);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    ImGui_ImplWin32_InitForOpenGL(hwnd);
    ImGui_ImplOpenGL2_Init();

    cheongun::App app;
    app.set_fullscreen_callback([hwnd]() { toggle_fullscreen(hwnd); }, &g_is_fullscreen);
    app.init("config.ini", "logs");
    load_korean_font(hInstance);
    app.theme().apply_imgui_style();

    bool done = false;
    while (!done) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) {
            Sleep(120);
            continue;
        }

        ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        app.render_frame();

        ImGui::Render();
        glViewport(0, 0, g_width, g_height);
        const auto& bg = app.theme().palette().bg_canvas;
        glClearColor(bg.r, bg.g, bg.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
        SwapBuffers(g_hdc);
        Sleep(16);
    }

    app.shutdown();
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(g_hrc);
    ReleaseDC(hwnd, g_hdc);
    return 0;
}

#else

#include <iostream>
int main() {
    std::cout << "청운실록 v3.0 엔진은 Windows x86_64 크로스 컴파일용입니다.\n";
    return 0;
}

#endif
