#ifdef _WIN32

#include "app_gui.hpp"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <sstream>

namespace sillok {

namespace {

constexpr UINT WM_APP_NFC_TAG = WM_APP + 101;
constexpr UINT WM_APP_NFC_STATUS = WM_APP + 102;

enum ControlId : int {
    IDC_BTN_QUICK_CSV = 1001,
    IDC_BTN_EXPORT_CSV,
    IDC_BTN_CHANGE_PIN,
    IDC_TAB_MAIN,
    IDC_STATUS_BAR,

    IDC_EDIT_SEARCH,
    IDC_BTN_SEARCH,
    IDC_EDIT_TEST_UID,
    IDC_CHK_SUB,
    IDC_EDIT_SUB_FOR,
    IDC_BTN_TEST_TAP,
    IDC_LIST_MEMBERS,
    IDC_LIST_ATTENDANCE,
    IDC_BTN_FIX_UNCLOSED,
    IDC_EDIT_NAME,
    IDC_EDIT_STUDENT_ID,
    IDC_EDIT_DEPT,
    IDC_EDIT_ROLE,
    IDC_EDIT_PHONE,
    IDC_EDIT_UID,
    IDC_COMBO_DUTY_DAY,
    IDC_EDIT_DUTY_START,
    IDC_EDIT_MEMO,
    IDC_BTN_ADD,
    IDC_BTN_UPDATE,
    IDC_BTN_DELETE,
    IDC_BTN_CLEAR,

    IDC_LIST_DUTY,
    IDC_BTN_REFRESH_DUTY,
    IDC_BTN_VIS_PLUS1,
    IDC_BTN_VIS_PLUS5,
    IDC_BTN_VIS_MINUS1,
    IDC_BTN_VIS_RESET,
    IDC_CHK_LIGHTS,
    IDC_CHK_KIOSK,
    IDC_CHK_SHELVES,
    IDC_CHK_OVERDUE,
    IDC_CHK_CLOSING,
    IDC_BTN_SAVE_DAILY,

    IDC_EDIT_HANDOVER,
    IDC_BTN_SAVE_HANDOVER,
    IDC_COMBO_DESK_CAT,
    IDC_EDIT_DESK_TITLE,
    IDC_EDIT_DESK_REQ,
    IDC_BTN_DESK_ADD,
    IDC_BTN_DESK_TOGGLE,
    IDC_BTN_DESK_DEL,
    IDC_LIST_DESK
};

void add_lv_column(HWND lv, int idx, const wchar_t* title, int width) {
    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.cx = width;
    col.pszText = const_cast<LPWSTR>(title);
    col.iSubItem = idx;
    ListView_InsertColumn(lv, idx, &col);
}

struct ModalPromptState {
    HWND edit = nullptr;
    bool accepted = false;
    bool done = false;
    std::wstring result;
};

LRESULT CALLBACK ModalPromptProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<ModalPromptState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return TRUE;
        }
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK && st) {
                int len = GetWindowTextLengthW(st->edit);
                std::wstring buf(static_cast<std::size_t>(len + 1), L'\0');
                if (len > 0) {
                    GetWindowTextW(st->edit, &buf[0], len + 1);
                    buf.resize(static_cast<std::size_t>(len));
                } else {
                    buf.clear();
                }
                st->result = buf;
                st->accepted = true;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (LOWORD(wParam) == IDCANCEL && st) {
                st->accepted = false;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_CLOSE:
            if (st) {
                st->accepted = false;
                st->done = true;
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

AppWindow::AppWindow(HINSTANCE hInstance, DataStore& store)
    : hInstance_(hInstance), store_(store) {}

AppWindow::~AppWindow() {
    nfc_reader_.stop();
    if (ui_font_) DeleteObject(ui_font_);
    if (banner_font_) DeleteObject(banner_font_);
    if (big_num_font_) DeleteObject(big_num_font_);
}

std::wstring AppWindow::to_wide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (len <= 1) return L"";
    std::wstring out(static_cast<std::size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &out[0], len);
    return out;
}

std::string AppWindow::to_utf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return "";
    std::string out(static_cast<std::size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &out[0], len, nullptr, nullptr);
    return out;
}

std::string AppWindow::get_window_text_utf8(HWND ctrl) {
    int len = GetWindowTextLengthW(ctrl);
    if (len <= 0) return "";
    std::wstring buf(static_cast<std::size_t>(len + 1), L'\0');
    GetWindowTextW(ctrl, &buf[0], len + 1);
    buf.resize(static_cast<std::size_t>(len));
    return to_utf8(buf);
}

void AppWindow::set_window_text_utf8(HWND ctrl, const std::string& utf8) {
    SetWindowTextW(ctrl, to_wide(utf8).c_str());
}

bool AppWindow::prompt_text_dialog(const std::wstring& title,
                                   const std::wstring& prompt,
                                   std::string& out_value,
                                   bool password_mode) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ModalPromptProc;
        wc.hInstance = hInstance_;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"CheongunModalPrompt";
        RegisterClassExW(&wc);
        registered = true;
    }

    ModalPromptState st;
    RECT rc{};
    GetWindowRect(hwnd_, &rc);
    int w = 380;
    int h = 170;
    int x = rc.left + ((rc.right - rc.left) - w) / 2;
    int y = rc.top + ((rc.bottom - rc.top) - h) / 2;

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"CheongunModalPrompt", title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, w, h, hwnd_, nullptr, hInstance_, &st);
    if (!dlg) return false;

    HWND lbl = CreateWindowExW(0, L"STATIC", prompt.c_str(),
                               WS_CHILD | WS_VISIBLE, 16, 14, 340, 36, dlg, nullptr, hInstance_, nullptr);
    DWORD edit_style = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | (password_mode ? ES_PASSWORD : 0);
    st.edit = CreateWindowExW(0, L"EDIT", to_wide(out_value).c_str(),
                              edit_style, 16, 56, 336, 26, dlg, nullptr, hInstance_, nullptr);
    HWND ok_btn = CreateWindowExW(0, L"BUTTON", L"확인",
                                  WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                  182, 96, 80, 30, dlg, reinterpret_cast<HMENU>(IDOK), hInstance_, nullptr);
    HWND cancel_btn = CreateWindowExW(0, L"BUTTON", L"취소",
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                      272, 96, 80, 30, dlg, reinterpret_cast<HMENU>(IDCANCEL), hInstance_, nullptr);

    SendMessageW(lbl, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(st.edit, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(ok_btn, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(cancel_btn, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);

    EnableWindow(hwnd_, FALSE);
    SetFocus(st.edit);

    MSG msg{};
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(dlg, WM_COMMAND, IDOK, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            SendMessageW(dlg, WM_COMMAND, IDCANCEL, 0);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(hwnd_, TRUE);
    SetForegroundWindow(hwnd_);

    if (st.accepted) {
        out_value = to_utf8(st.result);
        return true;
    }
    return false;
}

bool AppWindow::verify_admin_pin_modal() {
    std::string input;
    if (!prompt_text_dialog(L"청운실록 - 관리자 PIN 확인",
                            L"관리자 비밀번호(PIN)를 입력해 주세요. (기본값: 1234)",
                            input, true)) {
        return false;
    }
    if (!store_.verify_admin_pin(input)) {
        MessageBoxW(hwnd_, L"관리자 PIN이 일치하지 않습니다.", L"청운실록 - 인증 실패", MB_ICONWARNING | MB_OK);
        return false;
    }
    return true;
}

bool AppWindow::create(int nCmdShow) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = AppWindow::WndProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"CheongunSillokMainWindow";

    if (!RegisterClassExW(&wc)) {
        return false;
    }

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName,
        L"청운실록 v2.0 (靑雲實錄) - 도서관 청운마루 종합 관리 프로그램",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1200, 780,
        nullptr, nullptr, hInstance_, this);

    if (!hwnd_) return false;

    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
    check_unclosed_on_startup();
    return true;
}

int AppWindow::run_message_loop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK AppWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<AppWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        return self->handle_message(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void AppWindow::create_controls() {
    ui_font_ = CreateFontW(
        -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        HANGUL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Malgun Gothic");

    banner_font_ = CreateFontW(
        -18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        HANGUL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Malgun Gothic");

    big_num_font_ = CreateFontW(
        -36, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        HANGUL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Malgun Gothic");

    auto make_ctrl = [this](std::vector<HWND>* bucket, const wchar_t* cls, const wchar_t* text,
                            DWORD style, int x, int y, int w, int h, int id = 0, DWORD ex = 0) -> HWND {
        HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 x, y, w, h, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 hInstance_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
        if (bucket) bucket->push_back(c);
        return c;
    };

    lbl_banner_ = make_ctrl(nullptr, L"STATIC", L"청운마루 출결 대기 중 — NFC 카드를 리더기에 대어 주세요.",
                            SS_LEFT | SS_CENTERIMAGE, 14, 10, 740, 34, 0, WS_EX_STATICEDGE);
    SendMessageW(lbl_banner_, WM_SETFONT, reinterpret_cast<WPARAM>(banner_font_), TRUE);

    btn_quick_csv_ = make_ctrl(nullptr, L"BUTTON", L"빠른 CSV 저장", BS_PUSHBUTTON,
                               766, 11, 125, 32, IDC_BTN_QUICK_CSV);
    btn_export_csv_ = make_ctrl(nullptr, L"BUTTON", L"다른 이름으로 CSV", BS_PUSHBUTTON,
                                898, 11, 140, 32, IDC_BTN_EXPORT_CSV);
    btn_change_pin_ = make_ctrl(nullptr, L"BUTTON", L"관리자 PIN 변경", BS_PUSHBUTTON,
                                1045, 11, 125, 32, IDC_BTN_CHANGE_PIN);

    tab_main_ = make_ctrl(nullptr, WC_TABCONTROLW, L"", TCS_TABS, 14, 52, 1156, 30, IDC_TAB_MAIN);
    auto add_tab = [this](int idx, const wchar_t* title) {
        TCITEMW tie{};
        tie.mask = TCIF_TEXT;
        tie.pszText = const_cast<LPWSTR>(title);
        TabCtrl_InsertItem(tab_main_, idx, &tie);
    };
    add_tab(0, L"1. 출결 · 청운지기 관리");
    add_tab(1, L"2. 오늘 당번 · 도서관 일일운영");
    add_tab(2, L"3. 인수인계 · 도서관 데스크 요청");

    make_ctrl(&tab0_ctrls_, L"STATIC", L"검색:", SS_LEFT | SS_CENTERIMAGE, 16, 92, 38, 24);
    edit_search_ = make_ctrl(&tab0_ctrls_, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER,
                             58, 92, 175, 24, IDC_EDIT_SEARCH);
    btn_search_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"조회", BS_PUSHBUTTON,
                            238, 92, 56, 24, IDC_BTN_SEARCH);

    make_ctrl(&tab0_ctrls_, L"STATIC", L"테스트 UID:", SS_LEFT | SS_CENTERIMAGE, 308, 92, 76, 24);
    edit_test_uid_ = make_ctrl(&tab0_ctrls_, L"EDIT", L"04:A2:3B:1C", ES_AUTOHSCROLL | WS_BORDER,
                               388, 92, 120, 24, IDC_EDIT_TEST_UID);
    chk_substitute_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"대타:", BS_AUTOCHECKBOX,
                                516, 92, 54, 24, IDC_CHK_SUB);
    edit_sub_for_ = make_ctrl(&tab0_ctrls_, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER,
                              572, 92, 90, 24, IDC_EDIT_SUB_FOR);
    btn_test_tap_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"태깅", BS_PUSHBUTTON,
                              668, 92, 74, 24, IDC_BTN_TEST_TAP);

    list_members_ = make_ctrl(&tab0_ctrls_, WC_LISTVIEWW, L"",
                              LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
                              16, 124, 728, 272, IDC_LIST_MEMBERS);
    ListView_SetExtendedListViewStyle(list_members_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    add_lv_column(list_members_, 0, L"ID", 40);
    add_lv_column(list_members_, 1, L"이름", 80);
    add_lv_column(list_members_, 2, L"학번/기수", 84);
    add_lv_column(list_members_, 3, L"직책", 68);
    add_lv_column(list_members_, 4, L"당번", 88);
    add_lv_column(list_members_, 5, L"상태", 64);
    add_lv_column(list_members_, 6, L"누적 시간", 86);
    add_lv_column(list_members_, 7, L"지각/대타", 72);
    add_lv_column(list_members_, 8, L"NFC UID", 125);

    make_ctrl(&tab0_ctrls_, L"STATIC", L"최근 출결 및 근무 시간 기록 (미퇴근 항목 선택 후 보정 가능)",
              SS_LEFT | SS_CENTERIMAGE, 16, 404, 520, 24);
    btn_fix_unclosed_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"미퇴근 수동 보정 (PIN)", BS_PUSHBUTTON,
                                  574, 402, 170, 26, IDC_BTN_FIX_UNCLOSED);

    list_attendance_ = make_ctrl(&tab0_ctrls_, WC_LISTVIEWW, L"",
                                 LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
                                 16, 434, 728, 266, IDC_LIST_ATTENDANCE);
    ListView_SetExtendedListViewStyle(list_attendance_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    add_lv_column(list_attendance_, 0, L"ID", 40);
    add_lv_column(list_attendance_, 1, L"날짜", 88);
    add_lv_column(list_attendance_, 2, L"이름", 80);
    add_lv_column(list_attendance_, 3, L"출근", 76);
    add_lv_column(list_attendance_, 4, L"퇴근", 84);
    add_lv_column(list_attendance_, 5, L"근무 시간", 86);
    add_lv_column(list_attendance_, 6, L"지각/대타", 110);
    add_lv_column(list_attendance_, 7, L"비고", 145);

    const int fx = 766;
    const int lw = 90;
    const int ew = 304;
    int fy = 124;
    const int step = 34;

    make_ctrl(&tab0_ctrls_, L"STATIC", L"청운지기 정보 관리 (추가 / 수정 / 삭제)", SS_LEFT, fx, 94, 340, 22);

    auto add_field = [&](const wchar_t* label, int id, const wchar_t* def_val = L"") -> HWND {
        make_ctrl(&tab0_ctrls_, L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, fx, fy, lw, 24);
        HWND e = make_ctrl(&tab0_ctrls_, L"EDIT", def_val, ES_AUTOHSCROLL | WS_BORDER,
                           fx + lw + 6, fy, ew, 24, id);
        fy += step;
        return e;
    };

    edit_name_ = add_field(L"이름 *", IDC_EDIT_NAME);
    edit_student_id_ = add_field(L"학번/기수", IDC_EDIT_STUDENT_ID);
    edit_dept_ = add_field(L"학년·반/소속", IDC_EDIT_DEPT);
    edit_role_ = add_field(L"직책", IDC_EDIT_ROLE, L"청운지기");
    edit_phone_ = add_field(L"연락처", IDC_EDIT_PHONE);
    edit_uid_ = add_field(L"NFC UID", IDC_EDIT_UID);

    make_ctrl(&tab0_ctrls_, L"STATIC", L"당번 요일", SS_LEFT | SS_CENTERIMAGE, fx, fy, lw, 24);
    combo_duty_day_ = make_ctrl(&tab0_ctrls_, L"COMBOBOX", L"",
                                CBS_DROPDOWNLIST | WS_VSCROLL, fx + lw + 6, fy, 110, 180, IDC_COMBO_DUTY_DAY);
    for (const wchar_t* d : {L"자율", L"월", L"화", L"수", L"목", L"금", L"토", L"일", L"매일"}) {
        SendMessageW(combo_duty_day_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(d));
    }
    SendMessageW(combo_duty_day_, CB_SETCURSEL, 0, 0);

    make_ctrl(&tab0_ctrls_, L"STATIC", L"시각(HH:MM):", SS_LEFT | SS_CENTERIMAGE, fx + lw + 124, fy, 92, 24);
    edit_duty_start_ = make_ctrl(&tab0_ctrls_, L"EDIT", L"13:00", ES_AUTOHSCROLL | WS_BORDER,
                                 fx + lw + 220, fy, 90, 24, IDC_EDIT_DUTY_START);
    fy += step;

    edit_memo_ = add_field(L"비고", IDC_EDIT_MEMO);

    btn_add_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"추가", BS_PUSHBUTTON, fx, fy + 8, 94, 34, IDC_BTN_ADD);
    btn_update_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"수정", BS_PUSHBUTTON, fx + 102, fy + 8, 94, 34, IDC_BTN_UPDATE);
    btn_delete_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"삭제(PIN)", BS_PUSHBUTTON, fx + 204, fy + 8, 94, 34, IDC_BTN_DELETE);
    btn_clear_ = make_ctrl(&tab0_ctrls_, L"BUTTON", L"초기화", BS_PUSHBUTTON, fx + 306, fy + 8, 94, 34, IDC_BTN_CLEAR);

    make_ctrl(&tab0_ctrls_, L"STATIC",
              L"팁: 대타 근무 시 '대타' 체크 후 원담당자 이름을 입력한 상태에서 카드를 태깅하세요.\r\n"
              L"당번 요일과 시각을 설정하면 5분 유예 후 지각이 자동 판별되며, 2번 탭에서 오늘 미출근자를 확인할 수 있습니다.",
              SS_LEFT, fx, fy + 62, 400, 90, 0, WS_EX_STATICEDGE);

    lbl_duty_title_ = make_ctrl(&tab1_ctrls_, L"STATIC", L"오늘 요일 당번 현황",
                                SS_LEFT | SS_CENTERIMAGE, 16, 94, 540, 26);
    btn_refresh_duty_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"당번 현황 새로고침", BS_PUSHBUTTON,
                                  590, 92, 150, 28, IDC_BTN_REFRESH_DUTY);

    list_duty_ = make_ctrl(&tab1_ctrls_, WC_LISTVIEWW, L"",
                           LVS_REPORT | LVS_SINGLESEL | WS_BORDER,
                           16, 128, 724, 570, IDC_LIST_DUTY);
    ListView_SetExtendedListViewStyle(list_duty_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    add_lv_column(list_duty_, 0, L"이름", 110);
    add_lv_column(list_duty_, 1, L"소속", 120);
    add_lv_column(list_duty_, 2, L"직책", 90);
    add_lv_column(list_duty_, 3, L"예정 시각", 100);
    add_lv_column(list_duty_, 4, L"출근 시각", 110);
    add_lv_column(list_duty_, 5, L"당번 상태", 170);

    const int rx = 766;
    make_ctrl(&tab1_ctrls_, L"STATIC", L"청운마루 오늘 열람객(방문자) 카운터", SS_LEFT, rx, 94, 380, 24);
    lbl_visitor_count_ = make_ctrl(&tab1_ctrls_, L"STATIC", L"0 명",
                                   SS_CENTER | SS_CENTERIMAGE, rx, 128, 396, 72, 0, WS_EX_STATICEDGE);
    SendMessageW(lbl_visitor_count_, WM_SETFONT, reinterpret_cast<WPARAM>(big_num_font_), TRUE);

    btn_vis_plus1_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"+1 명", BS_PUSHBUTTON, rx, 210, 94, 38, IDC_BTN_VIS_PLUS1);
    btn_vis_plus5_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"+5 명", BS_PUSHBUTTON, rx + 100, 210, 94, 38, IDC_BTN_VIS_PLUS5);
    btn_vis_minus1_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"-1 명", BS_PUSHBUTTON, rx + 200, 210, 94, 38, IDC_BTN_VIS_MINUS1);
    btn_vis_reset_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"초기화", BS_PUSHBUTTON, rx + 300, 210, 96, 38, IDC_BTN_VIS_RESET);

    make_ctrl(&tab1_ctrls_, L"STATIC", L"청운마루 개관 · 마감 운영 체크리스트", SS_LEFT, rx, 274, 380, 24);
    chk_lights_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"[개관] 도서관 조명 · 냉난방 및 환기 점검",
                            BS_AUTOCHECKBOX, rx, 310, 396, 28, IDC_CHK_LIGHTS);
    chk_kiosk_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"[개관] 대출·반납기 및 데스크 PC 정상 작동 확인",
                           BS_AUTOCHECKBOX, rx, 346, 396, 28, IDC_CHK_KIOSK);
    chk_shelves_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"[운영] 서가 정리 및 신착·반납 도서 배가 완료",
                             BS_AUTOCHECKBOX, rx, 382, 396, 28, IDC_CHK_SHELVES);
    chk_overdue_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"[운영] 연체 도서 및 예약 도서 안내 확인",
                             BS_AUTOCHECKBOX, rx, 418, 396, 28, IDC_CHK_OVERDUE);
    chk_closing_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"[마감] 전체 소등 · 전자기기 전원 차단 · 문단속",
                             BS_AUTOCHECKBOX, rx, 454, 396, 28, IDC_CHK_CLOSING);
    btn_save_daily_ = make_ctrl(&tab1_ctrls_, L"BUTTON", L"오늘 일일 운영 기록 저장",
                                BS_PUSHBUTTON, rx, 500, 396, 38, IDC_BTN_SAVE_DAILY);

    make_ctrl(&tab2_ctrls_, L"STATIC", L"청운지기 교대 인수인계 메모", SS_LEFT, 16, 94, 360, 24);
    edit_handover_ = make_ctrl(&tab2_ctrls_, L"EDIT", L"",
                               ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_BORDER,
                               16, 126, 440, 520, IDC_EDIT_HANDOVER);
    btn_save_handover_ = make_ctrl(&tab2_ctrls_, L"BUTTON", L"인수인계 메모 저장",
                                   BS_PUSHBUTTON, 16, 656, 440, 38, IDC_BTN_SAVE_HANDOVER);

    const int dx = 480;
    make_ctrl(&tab2_ctrls_, L"STATIC", L"도서관 데스크 요청 관리 (희망도서 · 분실물 · 비품/수선)",
              SS_LEFT, dx, 94, 500, 24);
    combo_desk_cat_ = make_ctrl(&tab2_ctrls_, L"COMBOBOX", L"",
                                CBS_DROPDOWNLIST | WS_VSCROLL, dx, 126, 110, 150, IDC_COMBO_DESK_CAT);
    for (const wchar_t* c : {L"희망도서", L"분실물", L"비품/수선", L"기타"}) {
        SendMessageW(combo_desk_cat_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(c));
    }
    SendMessageW(combo_desk_cat_, CB_SETCURSEL, 0, 0);

    edit_desk_title_ = make_ctrl(&tab2_ctrls_, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER,
                                 dx + 118, 126, 300, 24, IDC_EDIT_DESK_TITLE);
    edit_desk_req_ = make_ctrl(&tab2_ctrls_, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER,
                               dx + 426, 126, 140, 24, IDC_EDIT_DESK_REQ);
    btn_desk_add_ = make_ctrl(&tab2_ctrls_, L"BUTTON", L"등록", BS_PUSHBUTTON,
                              dx + 574, 125, 110, 26, IDC_BTN_DESK_ADD);

    make_ctrl(&tab2_ctrls_, L"STATIC", L"분류 / 내용(도서명·분실물 등) / 신청자·발견자 입력 후 등록",
              SS_LEFT, dx, 156, 460, 20);
    btn_desk_toggle_ = make_ctrl(&tab2_ctrls_, L"BUTTON", L"완료/미완료 전환", BS_PUSHBUTTON,
                                 dx + 440, 154, 130, 26, IDC_BTN_DESK_TOGGLE);
    btn_desk_del_ = make_ctrl(&tab2_ctrls_, L"BUTTON", L"선택 삭제", BS_PUSHBUTTON,
                              dx + 578, 154, 106, 26, IDC_BTN_DESK_DEL);

    list_desk_ = make_ctrl(&tab2_ctrls_, WC_LISTVIEWW, L"",
                           LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
                           dx, 188, 684, 506, IDC_LIST_DESK);
    ListView_SetExtendedListViewStyle(list_desk_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    add_lv_column(list_desk_, 0, L"ID", 44);
    add_lv_column(list_desk_, 1, L"상태", 70);
    add_lv_column(list_desk_, 2, L"분류", 90);
    add_lv_column(list_desk_, 3, L"내용", 260);
    add_lv_column(list_desk_, 4, L"신청/발견자", 110);
    add_lv_column(list_desk_, 5, L"등록일", 96);

    status_bar_ = CreateWindowExW(
        0, STATUSCLASSNAMEW, L"준비 완료",
        WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_STATUS_BAR)),
        hInstance_, nullptr);

    set_window_text_utf8(edit_handover_, store_.get_handover_note());
    daily_log_ = store_.get_daily_log();
    switch_tab(0);
    refresh_all();

    nfc_reader_.start(
        [this](const std::string& uid) {
            auto* payload = new std::string(uid);
            PostMessageW(hwnd_, WM_APP_NFC_TAG, 0, reinterpret_cast<LPARAM>(payload));
        },
        [this](const std::string& status_msg) {
            auto* payload = new std::string(status_msg);
            PostMessageW(hwnd_, WM_APP_NFC_STATUS, 0, reinterpret_cast<LPARAM>(payload));
        });
}

void AppWindow::switch_tab(int tab_idx) {
    current_tab_ = tab_idx;
    auto set_vis = [](const std::vector<HWND>& vec, bool show) {
        for (HWND h : vec) {
            ShowWindow(h, show ? SW_SHOW : SW_HIDE);
        }
    };
    set_vis(tab0_ctrls_, tab_idx == 0);
    set_vis(tab1_ctrls_, tab_idx == 1);
    set_vis(tab2_ctrls_, tab_idx == 2);
    if (tab_idx == 1) {
        refresh_duty_list();
        refresh_daily_log_ui();
    } else if (tab_idx == 2) {
        refresh_desk_list();
    }
}

void AppWindow::refresh_all() {
    refresh_member_list();
    refresh_attendance_list();
    refresh_duty_list();
    refresh_daily_log_ui();
    refresh_desk_list();
}

void AppWindow::check_unclosed_on_startup() {
    const std::string today = DataStore::format_time(std::time(nullptr), "%Y-%m-%d");
    const auto unclosed = store_.list_unclosed_records(today);
    if (!unclosed.empty()) {
        std::ostringstream oss;
        oss << "이전 날짜에 퇴근 태그가 누락된 기록이 " << unclosed.size() << "건 있습니다.\n\n";
        for (std::size_t i = 0; i < unclosed.size() && i < 5; ++i) {
            oss << "- " << unclosed[i].date_str << " / " << unclosed[i].member_name
                << " (출근 " << DataStore::format_time(unclosed[i].check_in, "%H:%M") << ")\n";
        }
        oss << "\n출결 목록에서 해당 기록을 선택해 [미퇴근 수동 보정] 버튼으로 보정할 수 있습니다.";
        MessageBoxW(hwnd_, to_wide(oss.str()).c_str(), L"청운실록 - 미퇴근 자동 알림",
                    MB_ICONINFORMATION | MB_OK);
    }
}

void AppWindow::refresh_member_list() {
    ListView_DeleteAllItems(list_members_);
    const std::string kw = get_window_text_utf8(edit_search_);
    const auto list = store_.list_member_summaries(kw);

    for (std::size_t i = 0; i < list.size(); ++i) {
        const auto& s = list[i];
        std::wstring id_w = std::to_wstring(s.member.id);
        std::wstring name_w = to_wide(s.member.name);
        std::wstring sid_w = to_wide(s.member.student_id);
        std::wstring role_w = to_wide(s.member.role);
        std::string duty_disp = s.member.duty_day;
        if (!s.member.duty_start.empty() && s.member.duty_day != "자율") {
            duty_disp += " " + s.member.duty_start;
        }
        std::wstring duty_w = to_wide(duty_disp);
        std::wstring status_w = s.is_working ? L"근무중" : L"대기";
        std::wstring dur_w = to_wide(DataStore::format_duration(s.total_minutes));
        std::wstring stat_w = to_wide(std::to_string(s.late_count) + "/" + std::to_string(s.substitute_count));
        std::wstring uid_w = to_wide(s.member.nfc_uid);

        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<LPWSTR>(id_w.c_str());
        item.lParam = static_cast<LPARAM>(s.member.id);
        int row = ListView_InsertItem(list_members_, &item);

        ListView_SetItemText(list_members_, row, 1, const_cast<LPWSTR>(name_w.c_str()));
        ListView_SetItemText(list_members_, row, 2, const_cast<LPWSTR>(sid_w.c_str()));
        ListView_SetItemText(list_members_, row, 3, const_cast<LPWSTR>(role_w.c_str()));
        ListView_SetItemText(list_members_, row, 4, const_cast<LPWSTR>(duty_w.c_str()));
        ListView_SetItemText(list_members_, row, 5, const_cast<LPWSTR>(status_w.c_str()));
        ListView_SetItemText(list_members_, row, 6, const_cast<LPWSTR>(dur_w.c_str()));
        ListView_SetItemText(list_members_, row, 7, const_cast<LPWSTR>(stat_w.c_str()));
        ListView_SetItemText(list_members_, row, 8, const_cast<LPWSTR>(uid_w.c_str()));
    }
}

void AppWindow::refresh_attendance_list() {
    ListView_DeleteAllItems(list_attendance_);
    const auto records = store_.list_attendance();

    for (std::size_t i = 0; i < records.size(); ++i) {
        const auto& r = records[i];
        std::wstring rid_w = std::to_wstring(r.record_id);
        std::wstring date_w = to_wide(r.date_str);
        std::wstring name_w = to_wide(r.member_name);
        std::wstring in_w = to_wide(DataStore::format_time(r.check_in, "%H:%M:%S"));
        std::wstring out_w = (r.check_out == 0)
                                 ? L"미퇴근/근무중"
                                 : to_wide(DataStore::format_time(r.check_out, "%H:%M:%S"));
        std::wstring dur_w = (r.check_out == 0)
                                 ? L"-"
                                 : to_wide(DataStore::format_duration(r.duration_minutes));
        std::string tag = "정상";
        if (!r.substitute_for.empty()) {
            tag = "대타(" + r.substitute_for + ")";
        } else if (r.is_late) {
            tag = "지각(+" + std::to_string(r.late_minutes) + "분)";
        }
        std::wstring tag_w = to_wide(tag);
        std::wstring note_w = to_wide(r.note);

        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<LPWSTR>(rid_w.c_str());
        item.lParam = static_cast<LPARAM>(r.record_id);
        int row = ListView_InsertItem(list_attendance_, &item);

        ListView_SetItemText(list_attendance_, row, 1, const_cast<LPWSTR>(date_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 2, const_cast<LPWSTR>(name_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 3, const_cast<LPWSTR>(in_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 4, const_cast<LPWSTR>(out_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 5, const_cast<LPWSTR>(dur_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 6, const_cast<LPWSTR>(tag_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 7, const_cast<LPWSTR>(note_w.c_str()));
    }
}

void AppWindow::refresh_duty_list() {
    const std::time_t now = std::time(nullptr);
    const std::string title = "오늘 당번 현황 (" + DataStore::format_time(now, "%Y-%m-%d") +
                              " / " + DataStore::weekday_korean(now) + "요일)";
    set_window_text_utf8(lbl_duty_title_, title);

    ListView_DeleteAllItems(list_duty_);
    const auto items = store_.get_duty_status_for_date(now);
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& d = items[i];
        std::wstring name_w = to_wide(d.member.name);
        std::wstring dept_w = to_wide(d.member.department);
        std::wstring role_w = to_wide(d.member.role);
        std::wstring start_w = to_wide(d.member.duty_start.empty() ? "-" : d.member.duty_start);
        std::wstring in_w = to_wide(d.check_in_str);
        std::wstring status_w = to_wide(d.status);

        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<LPWSTR>(name_w.c_str());
        int row = ListView_InsertItem(list_duty_, &item);

        ListView_SetItemText(list_duty_, row, 1, const_cast<LPWSTR>(dept_w.c_str()));
        ListView_SetItemText(list_duty_, row, 2, const_cast<LPWSTR>(role_w.c_str()));
        ListView_SetItemText(list_duty_, row, 3, const_cast<LPWSTR>(start_w.c_str()));
        ListView_SetItemText(list_duty_, row, 4, const_cast<LPWSTR>(in_w.c_str()));
        ListView_SetItemText(list_duty_, row, 5, const_cast<LPWSTR>(status_w.c_str()));
    }
}

void AppWindow::refresh_daily_log_ui() {
    set_window_text_utf8(lbl_visitor_count_, std::to_string(daily_log_.visitor_count) + " 명");
    SendMessageW(chk_lights_, BM_SETCHECK, daily_log_.chk_lights_hvac ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_kiosk_, BM_SETCHECK, daily_log_.chk_kiosk_pc ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_shelves_, BM_SETCHECK, daily_log_.chk_shelves ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_overdue_, BM_SETCHECK, daily_log_.chk_overdue ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_closing_, BM_SETCHECK, daily_log_.chk_closing ? BST_CHECKED : BST_UNCHECKED, 0);
}

void AppWindow::refresh_desk_list() {
    ListView_DeleteAllItems(list_desk_);
    const auto items = store_.list_desk_items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& x = items[i];
        std::wstring id_w = std::to_wstring(x.id);
        std::wstring st_w = x.completed ? L"완료" : L"진행중";
        std::wstring cat_w = to_wide(x.category);
        std::wstring title_w = to_wide(x.title);
        std::wstring req_w = to_wide(x.requester);
        std::wstring date_w = to_wide(x.date_str);

        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<LPWSTR>(id_w.c_str());
        item.lParam = static_cast<LPARAM>(x.id);
        int row = ListView_InsertItem(list_desk_, &item);

        ListView_SetItemText(list_desk_, row, 1, const_cast<LPWSTR>(st_w.c_str()));
        ListView_SetItemText(list_desk_, row, 2, const_cast<LPWSTR>(cat_w.c_str()));
        ListView_SetItemText(list_desk_, row, 3, const_cast<LPWSTR>(title_w.c_str()));
        ListView_SetItemText(list_desk_, row, 4, const_cast<LPWSTR>(req_w.c_str()));
        ListView_SetItemText(list_desk_, row, 5, const_cast<LPWSTR>(date_w.c_str()));
    }
}

void AppWindow::populate_form_from_selected() {
    int idx = ListView_GetNextItem(list_members_, -1, LVNI_SELECTED);
    if (idx < 0) return;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = idx;
    if (!ListView_GetItem(list_members_, &item)) return;

    selected_member_id_ = static_cast<int>(item.lParam);
    auto m_opt = store_.get_member(selected_member_id_);
    if (!m_opt.has_value()) return;
    const Member& m = m_opt.value();

    set_window_text_utf8(edit_name_, m.name);
    set_window_text_utf8(edit_student_id_, m.student_id);
    set_window_text_utf8(edit_dept_, m.department);
    set_window_text_utf8(edit_role_, m.role);
    set_window_text_utf8(edit_phone_, m.phone);
    set_window_text_utf8(edit_uid_, m.nfc_uid);
    set_window_text_utf8(edit_duty_start_, m.duty_start);
    set_window_text_utf8(edit_memo_, m.memo);

    LRESULT found = SendMessageW(combo_duty_day_, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1),
                                 reinterpret_cast<LPARAM>(to_wide(m.duty_day).c_str()));
    SendMessageW(combo_duty_day_, CB_SETCURSEL, (found != CB_ERR) ? found : 0, 0);
}

void AppWindow::clear_form() {
    selected_member_id_ = 0;
    set_window_text_utf8(edit_name_, "");
    set_window_text_utf8(edit_student_id_, "");
    set_window_text_utf8(edit_dept_, "");
    set_window_text_utf8(edit_role_, "청운지기");
    set_window_text_utf8(edit_phone_, "");
    set_window_text_utf8(edit_uid_, "");
    set_window_text_utf8(edit_duty_start_, "13:00");
    set_window_text_utf8(edit_memo_, "");
    SendMessageW(combo_duty_day_, CB_SETCURSEL, 0, 0);
}

void AppWindow::update_status_bar(const std::string& text) {
    if (status_bar_) {
        SendMessageW(status_bar_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(to_wide(text).c_str()));
    }
}

void AppWindow::set_banner(const std::string& text) {
    set_window_text_utf8(lbl_banner_, text);
}

void AppWindow::on_add_member() {
    Member m;
    m.name = get_window_text_utf8(edit_name_);
    if (m.name.empty()) {
        MessageBoxW(hwnd_, L"이름을 입력해 주세요.", L"청운실록", MB_ICONWARNING | MB_OK);
        return;
    }
    m.student_id = get_window_text_utf8(edit_student_id_);
    m.department = get_window_text_utf8(edit_dept_);
    m.role = get_window_text_utf8(edit_role_);
    m.phone = get_window_text_utf8(edit_phone_);
    m.nfc_uid = get_window_text_utf8(edit_uid_);
    m.duty_day = get_window_text_utf8(combo_duty_day_);
    m.duty_start = get_window_text_utf8(edit_duty_start_);
    m.memo = get_window_text_utf8(edit_memo_);

    if (!m.nfc_uid.empty() && store_.find_by_uid(m.nfc_uid).has_value()) {
        MessageBoxW(hwnd_, L"이미 다른 청운지기에게 등록된 NFC UID입니다.", L"청운실록", MB_ICONWARNING | MB_OK);
        return;
    }

    store_.add_member(m);
    refresh_all();
    set_banner("새 청운지기 '" + m.name + "' 님이 등록되었습니다.");
    clear_form();
}

void AppWindow::on_update_member() {
    if (selected_member_id_ <= 0) {
        MessageBoxW(hwnd_, L"수정할 청운지기를 목록에서 먼저 선택해 주세요.", L"청운실록", MB_ICONINFORMATION | MB_OK);
        return;
    }
    Member m;
    m.id = selected_member_id_;
    m.name = get_window_text_utf8(edit_name_);
    if (m.name.empty()) {
        MessageBoxW(hwnd_, L"이름을 입력해 주세요.", L"청운실록", MB_ICONWARNING | MB_OK);
        return;
    }
    m.student_id = get_window_text_utf8(edit_student_id_);
    m.department = get_window_text_utf8(edit_dept_);
    m.role = get_window_text_utf8(edit_role_);
    m.phone = get_window_text_utf8(edit_phone_);
    m.nfc_uid = get_window_text_utf8(edit_uid_);
    m.duty_day = get_window_text_utf8(combo_duty_day_);
    m.duty_start = get_window_text_utf8(edit_duty_start_);
    m.memo = get_window_text_utf8(edit_memo_);

    if (store_.update_member(m)) {
        refresh_all();
        set_banner("'" + m.name + "' 님의 정보가 수정되었습니다.");
    }
}

void AppWindow::on_delete_member() {
    if (selected_member_id_ <= 0) {
        MessageBoxW(hwnd_, L"삭제할 청운지기를 목록에서 먼저 선택해 주세요.", L"청운실록", MB_ICONINFORMATION | MB_OK);
        return;
    }
    if (!verify_admin_pin_modal()) {
        return;
    }
    int ans = MessageBoxW(hwnd_, L"선택한 청운지기를 명단에서 삭제할까요?\n(기존 출결 기록 파일은 보존됩니다.)",
                          L"청운실록 - 삭제 확인", MB_ICONQUESTION | MB_YESNO);
    if (ans != IDYES) return;

    if (store_.delete_member(selected_member_id_)) {
        clear_form();
        refresh_all();
        set_banner("선택한 청운지기가 삭제되었습니다.");
    }
}

void AppWindow::on_manual_tap() {
    std::string uid = get_window_text_utf8(edit_test_uid_);
    if (uid.empty()) {
        MessageBoxW(hwnd_, L"테스트할 NFC UID를 입력해 주세요.", L"청운실록", MB_ICONINFORMATION | MB_OK);
        return;
    }
    on_nfc_tag_received(uid);
}

void AppWindow::on_nfc_tag_received(const std::string& uid) {
    std::string sub_for;
    if (SendMessageW(chk_substitute_, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        sub_for = get_window_text_utf8(edit_sub_for_);
        if (sub_for.empty()) {
            sub_for = "미지정";
        }
    }

    TapResult res = store_.handle_nfc_tap(uid, 0, sub_for);
    set_banner(res.message);

    if (res.action == TapAction::CheckedIn || res.action == TapAction::CheckedOut) {
        MessageBeep(MB_OK);
        if (res.action == TapAction::CheckedIn && !sub_for.empty()) {
            SendMessageW(chk_substitute_, BM_SETCHECK, BST_UNCHECKED, 0);
            set_window_text_utf8(edit_sub_for_, "");
        }
        refresh_all();
    } else if (res.action == TapAction::Debounced) {
        MessageBeep(MB_ICONEXCLAMATION);
    } else if (res.action == TapAction::UnregisteredCard) {
        MessageBeep(MB_ICONASTERISK);
        set_window_text_utf8(edit_uid_, res.nfc_uid);
        int ans = MessageBoxW(
            hwnd_,
            to_wide("미등록 NFC 카드(" + res.nfc_uid + ")가 감지되었습니다.\n우측 입력란에 UID를 채웠습니다. 바로 새 청운지기를 등록하시겠습니까?").c_str(),
            L"청운실록 - 미등록 카드", MB_ICONINFORMATION | MB_YESNO);
        if (ans == IDYES) {
            TabCtrl_SetCurSel(tab_main_, 0);
            switch_tab(0);
            SetFocus(edit_name_);
        }
    }
}

void AppWindow::on_fix_unclosed() {
    int idx = ListView_GetNextItem(list_attendance_, -1, LVNI_SELECTED);
    if (idx < 0) {
        MessageBoxW(hwnd_, L"보정할 미퇴근 기록을 하단 출결 목록에서 먼저 선택해 주세요.",
                    L"청운실록", MB_ICONINFORMATION | MB_OK);
        return;
    }
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = idx;
    if (!ListView_GetItem(list_attendance_, &item)) return;
    int record_id = static_cast<int>(item.lParam);

    if (!verify_admin_pin_modal()) return;

    std::string mins_str = "60";
    if (!prompt_text_dialog(L"미퇴근 수동 보정",
                            L"보정할 실제 근무 시간(분 단위 숫자)을 입력해 주세요. (예: 90)",
                            mins_str, false)) {
        return;
    }
    int mins = 0;
    try {
        mins = std::stoi(mins_str);
    } catch (...) {
        MessageBoxW(hwnd_, L"올바른 숫자(분)를 입력해 주세요.", L"청운실록", MB_ICONWARNING | MB_OK);
        return;
    }
    if (store_.fix_unclosed_record(record_id, mins, "퇴근 태그 누락 보정")) {
        refresh_all();
        set_banner("기록 #" + std::to_string(record_id) + " 미퇴근 보정 완료 (" + DataStore::format_duration(mins) + ")");
    } else {
        MessageBoxW(hwnd_, L"이미 퇴근 처리된 기록이거나 보정할 수 없습니다.", L"청운실록", MB_ICONINFORMATION | MB_OK);
    }
}

void AppWindow::on_quick_export_csv() {
    std::string dir = store_.quick_export_csv_bundle();
    if (!dir.empty()) {
        MessageBoxW(hwnd_,
                    to_wide("출결 기록과 누적 요약 CSV가 자동 저장되었습니다.\n저장 폴더: " + dir).c_str(),
                    L"청운실록 - 빠른 CSV 저장 완료", MB_ICONINFORMATION | MB_OK);
    } else {
        MessageBoxW(hwnd_, L"CSV 파일 저장에 실패했습니다.", L"청운실록 - 오류", MB_ICONERROR | MB_OK);
    }
}

void AppWindow::on_export_csv() {
    wchar_t file_buf[MAX_PATH] = L"청운실록_출결기록.csv";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"CSV 파일 (*.csv)\0*.csv\0모든 파일 (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    if (GetSaveFileNameW(&ofn)) {
        std::string path = to_utf8(file_buf);
        if (store_.export_attendance_csv(path)) {
            std::string summary_path = path;
            auto dot = summary_path.rfind('.');
            if (dot != std::string::npos) {
                summary_path.insert(dot, "_누적요약");
            } else {
                summary_path += "_누적요약.csv";
            }
            store_.export_summary_csv(summary_path);
            MessageBoxW(hwnd_, L"출결 기록과 누적 요약 CSV가 저장되었습니다.",
                        L"청운실록 - 내보내기 완료", MB_ICONINFORMATION | MB_OK);
        }
    }
}

void AppWindow::on_change_pin() {
    if (!verify_admin_pin_modal()) return;
    std::string new_pin;
    if (prompt_text_dialog(L"새 관리자 PIN 설정",
                           L"새로 사용할 관리자 비밀번호(PIN)를 입력해 주세요.",
                           new_pin, true) && !new_pin.empty()) {
        store_.set_admin_pin(new_pin);
        MessageBoxW(hwnd_, L"관리자 PIN이 변경되었습니다.", L"청운실록", MB_ICONINFORMATION | MB_OK);
    }
}

void AppWindow::on_visitor_delta(int delta) {
    if (delta == 0) {
        daily_log_.visitor_count = 0;
    } else {
        daily_log_.visitor_count = std::max(0, daily_log_.visitor_count + delta);
    }
    store_.save_daily_log(daily_log_);
    refresh_daily_log_ui();
}

void AppWindow::on_save_daily_log() {
    daily_log_.chk_lights_hvac = (SendMessageW(chk_lights_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    daily_log_.chk_kiosk_pc = (SendMessageW(chk_kiosk_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    daily_log_.chk_shelves = (SendMessageW(chk_shelves_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    daily_log_.chk_overdue = (SendMessageW(chk_overdue_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    daily_log_.chk_closing = (SendMessageW(chk_closing_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (store_.save_daily_log(daily_log_)) {
        update_status_bar("오늘 청운마루 일일 운영 기록이 저장되었습니다.");
    }
}

void AppWindow::on_save_handover() {
    std::string note = get_window_text_utf8(edit_handover_);
    if (store_.save_handover_note(note)) {
        update_status_bar("인수인계 메모가 저장되었습니다.");
    }
}

void AppWindow::on_add_desk_item() {
    LibraryDeskItem item;
    item.category = get_window_text_utf8(combo_desk_cat_);
    item.title = get_window_text_utf8(edit_desk_title_);
    item.requester = get_window_text_utf8(edit_desk_req_);
    if (item.title.empty()) {
        MessageBoxW(hwnd_, L"요청 내용(희망도서명, 분실물, 수선 내용 등)을 입력해 주세요.",
                    L"청운실록", MB_ICONWARNING | MB_OK);
        return;
    }
    store_.add_desk_item(item);
    set_window_text_utf8(edit_desk_title_, "");
    set_window_text_utf8(edit_desk_req_, "");
    refresh_desk_list();
    update_status_bar("도서관 데스크 요청이 등록되었습니다.");
}

void AppWindow::on_toggle_desk_item() {
    int idx = ListView_GetNextItem(list_desk_, -1, LVNI_SELECTED);
    if (idx < 0) return;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = idx;
    if (ListView_GetItem(list_desk_, &item)) {
        store_.toggle_desk_item(static_cast<int>(item.lParam));
        refresh_desk_list();
    }
}

void AppWindow::on_delete_desk_item() {
    int idx = ListView_GetNextItem(list_desk_, -1, LVNI_SELECTED);
    if (idx < 0) return;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = idx;
    if (ListView_GetItem(list_desk_, &item)) {
        store_.delete_desk_item(static_cast<int>(item.lParam));
        refresh_desk_list();
    }
}

LRESULT AppWindow::handle_message(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            create_controls();
            return 0;

        case WM_SIZE:
            if (status_bar_) {
                SendMessageW(status_bar_, WM_SIZE, 0, 0);
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_BTN_QUICK_CSV: on_quick_export_csv(); return 0;
                case IDC_BTN_EXPORT_CSV: on_export_csv(); return 0;
                case IDC_BTN_CHANGE_PIN: on_change_pin(); return 0;
                case IDC_BTN_SEARCH: refresh_member_list(); return 0;
                case IDC_BTN_ADD: on_add_member(); return 0;
                case IDC_BTN_UPDATE: on_update_member(); return 0;
                case IDC_BTN_DELETE: on_delete_member(); return 0;
                case IDC_BTN_CLEAR: clear_form(); return 0;
                case IDC_BTN_TEST_TAP: on_manual_tap(); return 0;
                case IDC_BTN_FIX_UNCLOSED: on_fix_unclosed(); return 0;
                case IDC_BTN_REFRESH_DUTY: refresh_duty_list(); return 0;
                case IDC_BTN_VIS_PLUS1: on_visitor_delta(1); return 0;
                case IDC_BTN_VIS_PLUS5: on_visitor_delta(5); return 0;
                case IDC_BTN_VIS_MINUS1: on_visitor_delta(-1); return 0;
                case IDC_BTN_VIS_RESET: on_visitor_delta(0); return 0;
                case IDC_BTN_SAVE_DAILY: on_save_daily_log(); return 0;
                case IDC_BTN_SAVE_HANDOVER: on_save_handover(); return 0;
                case IDC_BTN_DESK_ADD: on_add_desk_item(); return 0;
                case IDC_BTN_DESK_TOGGLE: on_toggle_desk_item(); return 0;
                case IDC_BTN_DESK_DEL: on_delete_desk_item(); return 0;
            }
            break;

        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lParam);
            if (!hdr) break;
            if (hdr->idFrom == IDC_TAB_MAIN && hdr->code == TCN_SELCHANGE) {
                switch_tab(TabCtrl_GetCurSel(tab_main_));
                return 0;
            }
            if (hdr->idFrom == IDC_LIST_MEMBERS && hdr->code == LVN_ITEMCHANGED) {
                populate_form_from_selected();
                return 0;
            }
            break;
        }

        case WM_APP_NFC_TAG: {
            auto* uid_ptr = reinterpret_cast<std::string*>(lParam);
            if (uid_ptr) {
                on_nfc_tag_received(*uid_ptr);
                delete uid_ptr;
            }
            return 0;
        }

        case WM_APP_NFC_STATUS: {
            auto* status_ptr = reinterpret_cast<std::string*>(lParam);
            if (status_ptr) {
                update_status_bar(*status_ptr);
                delete status_ptr;
            }
            return 0;
        }

        case WM_DESTROY:
            nfc_reader_.stop();
            store_.save();
            store_.save_daily_log(daily_log_);
            store_.create_backup();
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace sillok

#endif
