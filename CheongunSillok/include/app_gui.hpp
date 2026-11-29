#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "nfc_reader.hpp"
#include "storage.hpp"

#include <string>
#include <vector>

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
    void switch_tab(int tab_idx);
    void refresh_all();
    void refresh_member_list();
    void refresh_attendance_list();
    void refresh_duty_list();
    void refresh_daily_log_ui();
    void refresh_desk_list();
    void populate_form_from_selected();
    void clear_form();
    void update_status_bar(const std::string& text);
    void set_banner(const std::string& text);
    void check_unclosed_on_startup();

    void on_add_member();
    void on_update_member();
    void on_delete_member();
    void on_manual_tap();
    void on_fix_unclosed();
    void on_export_csv();
    void on_quick_export_csv();
    void on_change_pin();
    void on_nfc_tag_received(const std::string& uid);

    void on_visitor_delta(int delta);
    void on_save_daily_log();

    void on_save_handover();
    void on_add_desk_item();
    void on_toggle_desk_item();
    void on_delete_desk_item();

    bool prompt_text_dialog(const std::wstring& title,
                            const std::wstring& prompt,
                            std::string& out_value,
                            bool password_mode = false);
    bool verify_admin_pin_modal();

    static std::wstring to_wide(const std::string& utf8);
    static std::string to_utf8(const std::wstring& wide);
    static std::string get_window_text_utf8(HWND ctrl);
    static void set_window_text_utf8(HWND ctrl, const std::string& utf8);

    HINSTANCE hInstance_ = nullptr;
    HWND hwnd_ = nullptr;
    HFONT ui_font_ = nullptr;
    HFONT banner_font_ = nullptr;
    HFONT big_num_font_ = nullptr;

    HWND lbl_banner_ = nullptr;
    HWND btn_quick_csv_ = nullptr;
    HWND btn_export_csv_ = nullptr;
    HWND btn_change_pin_ = nullptr;
    HWND tab_main_ = nullptr;
    HWND status_bar_ = nullptr;

    std::vector<HWND> tab0_ctrls_;
    std::vector<HWND> tab1_ctrls_;
    std::vector<HWND> tab2_ctrls_;

    HWND edit_search_ = nullptr;
    HWND btn_search_ = nullptr;
    HWND edit_test_uid_ = nullptr;
    HWND chk_substitute_ = nullptr;
    HWND edit_sub_for_ = nullptr;
    HWND btn_test_tap_ = nullptr;
    HWND list_members_ = nullptr;
    HWND list_attendance_ = nullptr;
    HWND btn_fix_unclosed_ = nullptr;

    HWND edit_name_ = nullptr;
    HWND edit_student_id_ = nullptr;
    HWND edit_dept_ = nullptr;
    HWND edit_role_ = nullptr;
    HWND edit_phone_ = nullptr;
    HWND edit_uid_ = nullptr;
    HWND combo_duty_day_ = nullptr;
    HWND edit_duty_start_ = nullptr;
    HWND edit_memo_ = nullptr;
    HWND btn_add_ = nullptr;
    HWND btn_update_ = nullptr;
    HWND btn_delete_ = nullptr;
    HWND btn_clear_ = nullptr;

    HWND lbl_duty_title_ = nullptr;
    HWND list_duty_ = nullptr;
    HWND btn_refresh_duty_ = nullptr;
    HWND lbl_visitor_count_ = nullptr;
    HWND btn_vis_plus1_ = nullptr;
    HWND btn_vis_plus5_ = nullptr;
    HWND btn_vis_minus1_ = nullptr;
    HWND btn_vis_reset_ = nullptr;
    HWND chk_lights_ = nullptr;
    HWND chk_kiosk_ = nullptr;
    HWND chk_shelves_ = nullptr;
    HWND chk_overdue_ = nullptr;
    HWND chk_closing_ = nullptr;
    HWND btn_save_daily_ = nullptr;

    HWND edit_handover_ = nullptr;
    HWND btn_save_handover_ = nullptr;
    HWND combo_desk_cat_ = nullptr;
    HWND edit_desk_title_ = nullptr;
    HWND edit_desk_req_ = nullptr;
    HWND btn_desk_add_ = nullptr;
    HWND btn_desk_toggle_ = nullptr;
    HWND btn_desk_del_ = nullptr;
    HWND list_desk_ = nullptr;

    int selected_member_id_ = 0;
    int current_tab_ = 0;
    DailyLibraryLog daily_log_;
    DataStore& store_;
    NfcReader nfc_reader_;
};

}  // namespace sillok
#endif
