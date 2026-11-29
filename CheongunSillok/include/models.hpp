#pragma once

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace sillok {

struct Member {
    int id = 0;
    std::string name;         // 이름 (UTF-8)
    std::string student_id;   // 학번 또는 기수
    std::string department;   // 학년/반 또는 소속
    std::string role;         // 직책 (예: 청운지기, 부장, 부부장)
    std::string phone;        // 연락처
    std::string nfc_uid;      // NFC 카드 UID (대문자 HEX, 예: 04:A2:3B:1C)
    std::string memo;         // 비고
    bool active = true;
};

struct AttendanceRecord {
    int record_id = 0;
    int member_id = 0;
    std::string member_name;
    std::string date_str;       // YYYY-MM-DD
    std::time_t check_in = 0;   // 출근 시각 (Unix timestamp)
    std::time_t check_out = 0;  // 퇴근 시각 (0이면 현재 근무 중)
    int duration_minutes = 0;   // 산출된 근무 시간(분)
    std::string note;           // 비고 (예: 대타, 관리자 보정)
};

enum class TapAction {
    CheckedIn,          // 정상 출근 처리
    CheckedOut,         // 정상 퇴근 처리
    Debounced,          // 중복 태깅 방지 (쿨다운 이내)
    UnregisteredCard    // 미등록 NFC 카드
};

struct TapResult {
    TapAction action = TapAction::UnregisteredCard;
    int member_id = 0;
    std::string member_name;
    std::string nfc_uid;
    int duration_minutes = 0;
    std::string message;
};

struct MemberSummary {
    Member member;
    bool is_working = false;
    std::time_t current_check_in = 0;
    int total_minutes = 0;
    int session_count = 0;
};

}  // namespace sillok
