#pragma once

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace sillok {

struct Member {
    int id = 0;
    std::string name;
    std::string student_id;
    std::string department;
    std::string role;
    std::string phone;
    std::string nfc_uid;
    std::string duty_day;
    std::string duty_start;
    std::string memo;
    bool active = true;
};

struct AttendanceRecord {
    int record_id = 0;
    int member_id = 0;
    std::string member_name;
    std::string date_str;
    std::time_t check_in = 0;
    std::time_t check_out = 0;
    int duration_minutes = 0;
    bool is_late = false;
    int late_minutes = 0;
    std::string substitute_for;
    std::string note;
};

enum class TapAction {
    CheckedIn,
    CheckedOut,
    Debounced,
    UnregisteredCard
};

struct TapResult {
    TapAction action = TapAction::UnregisteredCard;
    int member_id = 0;
    std::string member_name;
    std::string nfc_uid;
    int duration_minutes = 0;
    bool is_late = false;
    int late_minutes = 0;
    std::string message;
};

struct MemberSummary {
    Member member;
    bool is_working = false;
    std::time_t current_check_in = 0;
    int total_minutes = 0;
    int session_count = 0;
    int late_count = 0;
    int substitute_count = 0;
};

struct DutyStatusItem {
    Member member;
    std::string status;
    std::string check_in_str;
};

struct DailyLibraryLog {
    std::string date_str;
    int visitor_count = 0;
    bool chk_lights_hvac = false;
    bool chk_kiosk_pc = false;
    bool chk_shelves = false;
    bool chk_overdue = false;
    bool chk_closing = false;
};

struct LibraryDeskItem {
    int id = 0;
    std::string category;
    std::string title;
    std::string requester;
    std::string date_str;
    bool completed = false;
};

}  // namespace sillok
