#pragma once

#include "models.hpp"

#include <ctime>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace sillok {

class DataStore {
public:
    explicit DataStore(std::string data_dir = "data");

    bool load();
    bool save() const;
    bool create_backup() const;

    int add_member(Member member);
    bool update_member(const Member& member);
    bool delete_member(int member_id);
    std::optional<Member> get_member(int member_id) const;
    std::optional<Member> find_by_uid(const std::string& raw_uid) const;
    std::vector<MemberSummary> list_member_summaries(const std::string& keyword = "") const;

    TapResult handle_nfc_tap(const std::string& raw_uid,
                             std::time_t now = 0,
                             const std::string& substitute_for = "");

    std::vector<AttendanceRecord> list_unclosed_records(const std::string& before_date = "") const;
    bool fix_unclosed_record(int record_id, int duration_minutes, const std::string& note);

    std::vector<DutyStatusItem> get_duty_status_for_date(std::time_t now = 0) const;

    std::vector<AttendanceRecord> list_attendance(const std::string& date_filter = "") const;
    bool export_attendance_csv(const std::string& file_path) const;
    bool export_summary_csv(const std::string& file_path) const;
    std::string quick_export_csv_bundle() const;

    DailyLibraryLog get_daily_log(const std::string& date_str = "") const;
    bool save_daily_log(const DailyLibraryLog& log);

    int add_desk_item(LibraryDeskItem item);
    bool toggle_desk_item(int item_id);
    bool delete_desk_item(int item_id);
    std::vector<LibraryDeskItem> list_desk_items() const;

    std::string get_handover_note() const;
    bool save_handover_note(const std::string& note);

    std::string get_admin_pin() const { return admin_pin_; }
    void set_admin_pin(const std::string& pin);
    bool verify_admin_pin(const std::string& input) const { return input == admin_pin_; }

    int get_debounce_seconds() const { return debounce_seconds_; }
    void set_debounce_seconds(int seconds);

    static std::string normalize_uid(const std::string& raw_uid);
    static std::string format_time(std::time_t t, const char* fmt = "%Y-%m-%d %H:%M:%S");
    static std::string format_duration(int minutes);
    static std::string weekday_korean(std::time_t t);
    static int parse_hhmm_minutes(const std::string& hhmm);

private:
    std::string data_dir_;
    std::vector<Member> members_;
    std::vector<AttendanceRecord> records_;
    std::vector<LibraryDeskItem> desk_items_;
    std::unordered_map<std::string, std::time_t> last_tap_time_;
    std::string handover_note_;
    std::string admin_pin_ = "1234";
    int debounce_seconds_ = 60;
    int late_grace_minutes_ = 5;
    int next_member_id_ = 1;
    int next_record_id_ = 1;
    int next_desk_id_ = 1;

    static std::string sanitize_field(const std::string& s);
    static std::string escape_csv(const std::string& s);
    bool save_members() const;
    bool save_attendance() const;
    bool save_desk_items() const;
    bool save_config() const;
    bool load_members();
    bool load_attendance();
    bool load_desk_items();
    bool load_config();
};

}  // namespace sillok
