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

    // 청운지기 CRUD
    int add_member(Member member);
    bool update_member(const Member& member);
    bool delete_member(int member_id);
    std::optional<Member> get_member(int member_id) const;
    std::optional<Member> find_by_uid(const std::string& raw_uid) const;
    std::vector<MemberSummary> list_member_summaries(const std::string& keyword = "") const;

    // NFC 태깅 기반 자동 출결 처리
    TapResult handle_nfc_tap(const std::string& raw_uid, std::time_t now = 0);

    // 출결 기록 조회 및 내보내기
    std::vector<AttendanceRecord> list_attendance(const std::string& date_filter = "") const;
    bool export_attendance_csv(const std::string& file_path) const;
    bool export_summary_csv(const std::string& file_path) const;

    // 인수인계 메모
    std::string get_handover_note() const;
    bool save_handover_note(const std::string& note);

    // 설정 (관리자 PIN, 중복 태깅 방지 초)
    std::string get_admin_pin() const { return admin_pin_; }
    void set_admin_pin(const std::string& pin);
    bool verify_admin_pin(const std::string& input) const { return input == admin_pin_; }

    int get_debounce_seconds() const { return debounce_seconds_; }
    void set_debounce_seconds(int seconds);

    // 유틸리티
    static std::string normalize_uid(const std::string& raw_uid);
    static std::string format_time(std::time_t t, const char* fmt = "%Y-%m-%d %H:%M:%S");
    static std::string format_duration(int minutes);

private:
    std::string data_dir_;
    std::vector<Member> members_;
    std::vector<AttendanceRecord> records_;
    std::unordered_map<std::string, std::time_t> last_tap_time_;
    std::string handover_note_;
    std::string admin_pin_ = "1234";
    int debounce_seconds_ = 60;
    int next_member_id_ = 1;
    int next_record_id_ = 1;

    static std::string sanitize_field(const std::string& s);
    static std::string escape_csv(const std::string& s);
    bool save_members() const;
    bool save_attendance() const;
    bool save_config() const;
    bool load_members();
    bool load_attendance();
    bool load_config();
};

}  // namespace sillok
