#ifdef _WIN32

#include "app_gui.hpp"

#include <commctrl.h>
#include <commdlg.h>

#include <sstream>
#include <vector>

namespace sillok {

namespace {

constexpr UINT WM_APP_NFC_TAG = WM_APP + 101;
constexpr UINT WM_APP_NFC_STATUS = WM_APP + 102;

enum ControlId : int {
    IDC_EDIT_SEARCH = 1001,
    IDC_BTN_SEARCH,
    IDC_LIST_MEMBERS,
    IDC_LIST_ATTENDANCE,
    IDC_EDIT_NAME,
    IDC_EDIT_STUDENT_ID,
    IDC_EDIT_DEPT,
    IDC_EDIT_ROLE,
    IDC_EDIT_PHONE,
    IDC_EDIT_UID,
    IDC_EDIT_MEMO,
    IDC_BTN_ADD,
    IDC_BTN_UPDATE,
    IDC_BTN_DELETE,
    IDC_BTN_CLEAR,
    IDC_EDIT_TEST_UID,
    IDC_BTN_TEST_TAP,
    IDC_BTN_EXPORT_CSV,
    IDC_EDIT_HANDOVER,
    IDC_BTN_SAVE_HANDOVER,
    IDC_STATUS_BAR
};

void add_lv_column(HWND lv, int idx, const wchar_t* title, int width) {
    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.cx = width;
    col.pszText = const_cast<LPWSTR>(title);
    col.iSubItem = idx;
    ListView_InsertColumn(lv, idx, &col);
}

}  // namespace

AppWindow::AppWindow(HINSTANCE hInstance, DataStore& store)
    : hInstance_(hInstance), store_(store) {}

AppWindow::~AppWindow() {
    nfc_reader_.stop();
    if (ui_font_) {
        DeleteObject(ui_font_);
    }
    if (banner_font_) {
        DeleteObject(banner_font_);
    }
}

std::wstring AppWindow::to_wide(const std::string& utf8) {
    if (utf8.empty()) {
        return L"";
    }
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (len <= 1) {
        return L"";
    }
    std::wstring out(static_cast<std::size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &out[0], len);
    return out;
}

std::string AppWindow::to_utf8(const std::wstring& wide) {
    if (wide.empty()) {
        return "";
    }
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) {
        return "";
    }
    std::string out(static_cast<std::size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &out[0], len, nullptr, nullptr);
    return out;
}

std::string AppWindow::get_window_text_utf8(HWND ctrl) {
    int len = GetWindowTextLengthW(ctrl);
    if (len <= 0) {
        return "";
    }
    std::wstring buf(static_cast<std::size_t>(len + 1), L'\0');
    GetWindowTextW(ctrl, &buf[0], len + 1);
    buf.resize(static_cast<std::size_t>(len));
    return to_utf8(buf);
}

void AppWindow::set_window_text_utf8(HWND ctrl, const std::string& utf8) {
    SetWindowTextW(ctrl, to_wide(utf8).c_str());
}

bool AppWindow::create(int nCmdShow) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = AppWindow::WndProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"CheongunSillokMainWindow";

    if (!RegisterClassExW(&wc)) {
        return false;
    }

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName,
        L"청운실록 (靑雲實錄) - 도서관 청운마루 청운지기 NFC 관리 프로그램",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1180, 760,
        nullptr, nullptr, hInstance_, this);

    if (!hwnd_) {
        return false;
    }

    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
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
        -15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"맑은 고딕");

    banner_font_ = CreateFontW(
        -20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"맑은 고딕");

    auto make_ctrl = [this](const wchar_t* cls, const wchar_t* text, DWORD style,
                            int x, int y, int w, int h, int id = 0, DWORD ex = 0) -> HWND {
        HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 x, y, w, h, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 hInstance_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
        return c;
    };

    lbl_banner_ = make_ctrl(L"STATIC", L"청운마루 출결 대기 중 — NFC 카드를 리더기에 대어 주세요.",
                            SS_LEFT | SS_CENTERIMAGE, 16, 12, 860, 36, 0, WS_EX_STATICEDGE);
    SendMessageW(lbl_banner_, WM_SETFONT, reinterpret_cast<WPARAM>(banner_font_), TRUE);

    btn_export_csv_ = make_ctrl(L"BUTTON", L"엑셀(CSV) 내보내기", BS_PUSHBUTTON,
                                890, 14, 150, 32, IDC_BTN_EXPORT_CSV);

    make_ctrl(L"STATIC", L"검색:", SS_LEFT | SS_CENTERIMAGE, 16, 58, 42, 26);
    edit_search_ = make_ctrl(L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER, 62, 58, 220, 26, IDC_EDIT_SEARCH);
    btn_search_ = make_ctrl(L"BUTTON", L"조회", BS_PUSHBUTTON, 290, 58, 70, 26, IDC_BTN_SEARCH);

    make_ctrl(L"STATIC", L"테스트 UID:", SS_LEFT | SS_CENTERIMAGE, 390, 58, 82, 26);
    edit_test_uid_ = make_ctrl(L"EDIT", L"04:A2:3B:1C", ES_AUTOHSCROLL | WS_BORDER,
                               476, 58, 160, 26, IDC_EDIT_TEST_UID);
    btn_test_tap_ = make_ctrl(L"BUTTON", L"테스트 태깅", BS_PUSHBUTTON,
                              644, 58, 100, 26, IDC_BTN_TEST_TAP);

    list_members_ = make_ctrl(WC_LISTVIEWW, L"",
                              LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
                              16, 94, 730, 280, IDC_LIST_MEMBERS);
    ListView_SetExtendedListViewStyle(list_members_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    add_lv_column(list_members_, 0, L"ID", 45);
    add_lv_column(list_members_, 1, L"이름", 85);
    add_lv_column(list_members_, 2, L"학번/기수", 90);
    add_lv_column(list_members_, 3, L"소속", 90);
    add_lv_column(list_members_, 4, L"직책", 75);
    add_lv_column(list_members_, 5, L"상태", 70);
    add_lv_column(list_members_, 6, L"누적 시간", 95);
    add_lv_column(list_members_, 7, L"NFC UID", 150);

    make_ctrl(L"STATIC", L"최근 출결 및 근무 시간 기록", SS_LEFT, 16, 384, 300, 22);
    list_attendance_ = make_ctrl(WC_LISTVIEWW, L"",
                                 LVS_REPORT | LVS_SINGLESEL | WS_BORDER,
                                 16, 408, 730, 265, IDC_LIST_ATTENDANCE);
    ListView_SetExtendedListViewStyle(list_attendance_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    add_lv_column(list_attendance_, 0, L"날짜", 95);
    add_lv_column(list_attendance_, 1, L"이름", 95);
    add_lv_column(list_attendance_, 2, L"출근", 95);
    add_lv_column(list_attendance_, 3, L"퇴근", 95);
    add_lv_column(list_attendance_, 4, L"근무 시간", 110);
    add_lv_column(list_attendance_, 5, L"비고", 210);

    const int fx = 768;
    const int lw = 82;
    const int ew = 280;
    int fy = 94;
    const int step = 34;

    make_ctrl(L"STATIC", L"청운지기 정보 관리 (추가 / 수정 / 삭제)", SS_LEFT, fx, fy - 24, 340, 22);

    auto add_field = [&](const wchar_t* label, int id, const wchar_t* def_val = L"") -> HWND {
        make_ctrl(L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, fx, fy, lw, 26);
        HWND e = make_ctrl(L"EDIT", def_val, ES_AUTOHSCROLL | WS_BORDER, fx + lw + 6, fy, ew, 26, id);
        fy += step;
        return e;
    };

    edit_name_ = add_field(L"이름 *", IDC_EDIT_NAME);
    edit_student_id_ = add_field(L"학번/기수", IDC_EDIT_STUDENT_ID);
    edit_dept_ = add_field(L"학년·반/소속", IDC_EDIT_DEPT);
    edit_role_ = add_field(L"직책", IDC_EDIT_ROLE, L"청운지기");
    edit_phone_ = add_field(L"연락처", IDC_EDIT_PHONE);
    edit_uid_ = add_field(L"NFC UID", IDC_EDIT_UID);
    edit_memo_ = add_field(L"비고", IDC_EDIT_MEMO);

    btn_add_ = make_ctrl(L"BUTTON", L"추가", BS_PUSHBUTTON, fx, fy + 6, 86, 32, IDC_BTN_ADD);
    btn_update_ = make_ctrl(L"BUTTON", L"수정", BS_PUSHBUTTON, fx + 94, fy + 6, 86, 32, IDC_BTN_UPDATE);
    btn_delete_ = make_ctrl(L"BUTTON", L"삭제", BS_PUSHBUTTON, fx + 188, fy + 6, 86, 32, IDC_BTN_DELETE);
    btn_clear_ = make_ctrl(L"BUTTON", L"초기화", BS_PUSHBUTTON, fx + 282, fy + 6, 86, 32, IDC_BTN_CLEAR);

    const int hy = 408;
    make_ctrl(L"STATIC", L"교대 인수인계 메모", SS_LEFT, fx, hy - 24, 200, 22);
    edit_handover_ = make_ctrl(L"EDIT", L"",
                               ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_BORDER,
                               fx, hy, 368, 220, IDC_EDIT_HANDOVER);
    btn_save_handover_ = make_ctrl(L"BUTTON", L"인수인계 메모 저장", BS_PUSHBUTTON,
                                   fx, hy + 230, 368, 34, IDC_BTN_SAVE_HANDOVER);

    status_bar_ = CreateWindowExW(
        0, STATUSCLASSNAMEW, L"준비 완료",
        WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_STATUS_BAR)),
        hInstance_, nullptr);

    set_window_text_utf8(edit_handover_, store_.get_handover_note());
    refresh_member_list();
    refresh_attendance_list();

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

void AppWindow::layout_controls(int /*width*/, int /*height*/) {
    if (status_bar_) {
        SendMessageW(status_bar_, WM_SIZE, 0, 0);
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
        std::wstring dept_w = to_wide(s.member.department);
        std::wstring role_w = to_wide(s.member.role);
        std::wstring status_w = s.is_working ? L"근무중" : L"대기";
        std::wstring dur_w = to_wide(DataStore::format_duration(s.total_minutes));
        std::wstring uid_w = to_wide(s.member.nfc_uid);

        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<LPWSTR>(id_w.c_str());
        item.lParam = static_cast<LPARAM>(s.member.id);
        int row = ListView_InsertItem(list_members_, &item);

        ListView_SetItemText(list_members_, row, 1, const_cast<LPWSTR>(name_w.c_str()));
        ListView_SetItemText(list_members_, row, 2, const_cast<LPWSTR>(sid_w.c_str()));
        ListView_SetItemText(list_members_, row, 3, const_cast<LPWSTR>(dept_w.c_str()));
        ListView_SetItemText(list_members_, row, 4, const_cast<LPWSTR>(role_w.c_str()));
        ListView_SetItemText(list_members_, row, 5, const_cast<LPWSTR>(status_w.c_str()));
        ListView_SetItemText(list_members_, row, 6, const_cast<LPWSTR>(dur_w.c_str()));
        ListView_SetItemText(list_members_, row, 7, const_cast<LPWSTR>(uid_w.c_str()));
    }
}

void AppWindow::refresh_attendance_list() {
    ListView_DeleteAllItems(list_attendance_);
    const auto records = store_.list_attendance();

    for (std::size_t i = 0; i < records.size(); ++i) {
        const auto& r = records[i];
        std::wstring date_w = to_wide(r.date_str);
        std::wstring name_w = to_wide(r.member_name);
        std::wstring in_w = to_wide(DataStore::format_time(r.check_in, "%H:%M:%S"));
        std::wstring out_w = (r.check_out == 0)
                                 ? L"근무중"
                                 : to_wide(DataStore::format_time(r.check_out, "%H:%M:%S"));
        std::wstring dur_w = (r.check_out == 0)
                                 ? L"-"
                                 : to_wide(DataStore::format_duration(r.duration_minutes));
        std::wstring note_w = to_wide(r.note);

        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<LPWSTR>(date_w.c_str());
        int row = ListView_InsertItem(list_attendance_, &item);

        ListView_SetItemText(list_attendance_, row, 1, const_cast<LPWSTR>(name_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 2, const_cast<LPWSTR>(in_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 3, const_cast<LPWSTR>(out_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 4, const_cast<LPWSTR>(dur_w.c_str()));
        ListView_SetItemText(list_attendance_, row, 5, const_cast<LPWSTR>(note_w.c_str()));
    }
}

void AppWindow::populate_form_from_selected() {
    int idx = ListView_GetNextItem(list_members_, -1, LVNI_SELECTED);
    if (idx < 0) {
        return;
    }
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = idx;
    if (!ListView_GetItem(list_members_, &item)) {
        return;
    }

    selected_member_id_ = static_cast<int>(item.lParam);
    auto m_opt = store_.get_member(selected_member_id_);
    if (!m_opt.has_value()) {
        return;
    }
    const Member& m = m_opt.value();
    set_window_text_utf8(edit_name_, m.name);
    set_window_text_utf8(edit_student_id_, m.student_id);
    set_window_text_utf8(edit_dept_, m.department);
    set_window_text_utf8(edit_role_, m.role);
    set_window_text_utf8(edit_phone_, m.phone);
    set_window_text_utf8(edit_uid_, m.nfc_uid);
    set_window_text_utf8(edit_memo_, m.memo);
}

void AppWindow::clear_form() {
    selected_member_id_ = 0;
    set_window_text_utf8(edit_name_, "");
    set_window_text_utf8(edit_student_id_, "");
    set_window_text_utf8(edit_dept_, "");
    set_window_text_utf8(edit_role_, "청운지기");
    set_window_text_utf8(edit_phone_, "");
    set_window_text_utf8(edit_uid_, "");
    set_window_text_utf8(edit_memo_, "");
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
    m.memo = get_window_text_utf8(edit_memo_);

    if (!m.nfc_uid.empty() && store_.find_by_uid(m.nfc_uid).has_value()) {
        MessageBoxW(hwnd_, L"이미 다른 청운지기에게 등록된 NFC UID입니다.", L"청운실록", MB_ICONWARNING | MB_OK);
        return;
    }

    store_.add_member(m);
    refresh_member_list();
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
    m.memo = get_window_text_utf8(edit_memo_);

    if (store_.update_member(m)) {
        refresh_member_list();
        set_banner("'" + m.name + "' 님의 정보가 수정되었습니다.");
    }
}

void AppWindow::on_delete_member() {
    if (selected_member_id_ <= 0) {
        MessageBoxW(hwnd_, L"삭제할 청운지기를 목록에서 먼저 선택해 주세요.", L"청운실록", MB_ICONINFORMATION | MB_OK);
        return;
    }
    int ans = MessageBoxW(hwnd_, L"선택한 청운지기를 명단에서 삭제할까요?\n(기존 출결 기록 파일은 보존됩니다.)",
                          L"청운실록 - 삭제 확인", MB_ICONQUESTION | MB_YESNO);
    if (ans != IDYES) {
        return;
    }
    if (store_.delete_member(selected_member_id_)) {
        clear_form();
        refresh_member_list();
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
    TapResult res = store_.handle_nfc_tap(uid);
    set_banner(res.message);

    if (res.action == TapAction::CheckedIn || res.action == TapAction::CheckedOut) {
        MessageBeep(MB_OK);
        refresh_member_list();
        refresh_attendance_list();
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
            SetFocus(edit_name_);
        }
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
            MessageBoxW(hwnd_, L"출결 기록과 청운지기별 누적 시간 요약 CSV가 저장되었습니다.",
                        L"청운실록 - 내보내기 완료", MB_ICONINFORMATION | MB_OK);
        } else {
            MessageBoxW(hwnd_, L"CSV 파일 저장에 실패했습니다.", L"청운실록 - 오류", MB_ICONERROR | MB_OK);
        }
    }
}

void AppWindow::on_save_handover() {
    std::string note = get_window_text_utf8(edit_handover_);
    if (store_.save_handover_note(note)) {
        update_status_bar("인수인계 메모가 저장되었습니다.");
    }
}

bool AppWindow::prompt_admin_pin() {
    return true;
}

LRESULT AppWindow::handle_message(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            create_controls();
            return 0;

        case WM_SIZE:
            layout_controls(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_BTN_SEARCH:
                    refresh_member_list();
                    return 0;
                case IDC_BTN_ADD:
                    on_add_member();
                    return 0;
                case IDC_BTN_UPDATE:
                    on_update_member();
                    return 0;
                case IDC_BTN_DELETE:
                    on_delete_member();
                    return 0;
                case IDC_BTN_CLEAR:
                    clear_form();
                    return 0;
                case IDC_BTN_TEST_TAP:
                    on_manual_tap();
                    return 0;
                case IDC_BTN_EXPORT_CSV:
                    on_export_csv();
                    return 0;
                case IDC_BTN_SAVE_HANDOVER:
                    on_save_handover();
                    return 0;
            }
            break;

        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lParam);
            if (hdr && hdr->idFrom == IDC_LIST_MEMBERS && hdr->code == LVN_ITEMCHANGED) {
                populate_form_from_selected();
            }
            return 0;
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
            store_.create_backup();
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace sillok

#endif
