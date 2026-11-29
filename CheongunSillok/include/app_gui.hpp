#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "nfc_reader.hpp"
#include "storage.hpp"

#include <string>

namespace sillok {

class AppWindow {
public:
    AppWindow(HINSTANCE hInstance, DataStore& store);
    ~AppWindow();

    bool create(int nCmdShow);
    int run_message_loop();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handle_message(UINT msg, WPARAM wParam, LPARAM lParam);

    void create_controls();
    void layout_controls(int width, int height);
    void refresh_member_list();
    void refresh_attendance_list();
    void populate_form_from_selected();
    void clear_form();
    void update_status_bar(const std::string& text);
    void set_banner(const std::string& text);

    void on_add_member();
    void on_update_member();
    void on_delete_member();
    void on_manual_tap();
    void on_export_csv();
    void on_save_handover();
    void on_nfc_tag_received(const std::string& uid);
    bool prompt_admin_pin();

    static std::wstring to_wide(const std::string& utf8);
    static std::string to_utf8(const std::wstring& wide);
    static std::string get_window_text_utf8(HWND ctrl);
    static void set_window_text_utf8(HWND ctrl, const std::string& utf8);

    HINSTANCE hInstance_ = nullptr;
    HWND hwnd_ = nullptr;
    HFONT ui_font_ = nullptr;
    HFONT banner_font_ = nullptr;

    HWND lbl_banner_ = nullptr;
    HWND edit_search_ = nullptr;
    HWND btn_search_ = nullptr;
    HWND list_members_ = nullptr;
    HWND list_attendance_ = nullptr;

    HWND edit_name_ = nullptr;
    HWND edit_student_id_ = nullptr;
    HWND edit_dept_ = nullptr;
    HWND edit_role_ = nullptr;
    HWND edit_phone_ = nullptr;
    HWND edit_uid_ = nullptr;
    HWND edit_memo_ = nullptr;

    HWND btn_add_ = nullptr;
    HWND btn_update_ = nullptr;
    HWND btn_delete_ = nullptr;
    HWND btn_clear_ = nullptr;

    HWND edit_test_uid_ = nullptr;
    HWND btn_test_tap_ = nullptr;
    HWND btn_export_csv_ = nullptr;
    HWND edit_handover_ = nullptr;
    HWND btn_save_handover_ = nullptr;
    HWND status_bar_ = nullptr;

    int selected_member_id_ = 0;
    DataStore& store_;
    NfcReader nfc_reader_;
};

}  // namespace sillok
#endif
