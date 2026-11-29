#include "storage.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace sillok {

namespace {

std::vector<std::string> split_tab(const std::string& line) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : line) {
        if (c == '\t') {
            parts.push_back(current);
            current.clear();
        } else if (c != '\r') {
            current.push_back(c);
        }
    }
    parts.push_back(current);
    return parts;
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::tm to_local_tm(std::time_t t) {
    std::tm tm_val{};
#ifdef _WIN32
    localtime_s(&tm_val, &t);
#else
    localtime_r(&t, &tm_val);
#endif
    return tm_val;
}

}  // namespace

DataStore::DataStore(std::string data_dir) : data_dir_(std::move(data_dir)) {}

std::string DataStore::normalize_uid(const std::string& raw_uid) {
    std::string hex;
    hex.reserve(raw_uid.size());
    for (char c : raw_uid) {
        if (std::isxdigit(static_cast<unsigned char>(c))) {
            hex.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
    }
    if (hex.empty()) {
        return "";
    }
    std::string formatted;
    for (std::size_t i = 0; i < hex.size(); ++i) {
        if (i > 0 && i % 2 == 0) {
            formatted.push_back(':');
        }
        formatted.push_back(hex[i]);
    }
    return formatted;
}

std::string DataStore::format_time(std::time_t t, const char* fmt) {
    if (t <= 0) {
        return "-";
    }
    std::tm tm_val = to_local_tm(t);
    char buf[64]{};
    std::strftime(buf, sizeof(buf), fmt, &tm_val);
    return std::string(buf);
}

std::string DataStore::format_duration(int minutes) {
    if (minutes < 0) {
        minutes = 0;
    }
    int hours = minutes / 60;
    int mins = minutes % 60;
    std::ostringstream oss;
    if (hours > 0) {
        oss << hours << "시간 " << mins << "분";
    } else {
        oss << mins << "분";
    }
    return oss.str();
}

std::string DataStore::weekday_korean(std::time_t t) {
    static const char* kDays[] = {"일", "월", "화", "수", "목", "금", "토"};
    std::tm tm_val = to_local_tm(t);
    int w = tm_val.tm_wday;
    if (w < 0 || w > 6) {
        return "자율";
    }
    return kDays[w];
}

int DataStore::parse_hhmm_minutes(const std::string& hhmm) {
    int h = -1;
    int m = -1;
    if (std::sscanf(hhmm.c_str(), "%d:%d", &h, &m) == 2 &&
        h >= 0 && h <= 23 && m >= 0 && m <= 59) {
        return h * 60 + m;
    }
    return -1;
}

std::string DataStore::sanitize_field(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\t' || c == '\n' || c == '\r') {
            out.push_back(' ');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string DataStore::escape_csv(const std::string& s) {
    bool needs_quote = false;
    for (char c : s) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) {
        return s;
    }
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') {
            out += "\"\"";
        } else {
            out.push_back(c);
        }
    }
    out.push_back('"');
    return out;
}

bool DataStore::load() {
    std::error_code ec;
    fs::create_directories(data_dir_, ec);

    load_config();
    load_members();
    load_attendance();
    load_desk_items();

    std::ifstream hfile(fs::path(data_dir_) / "handover.txt", std::ios::binary);
    if (hfile) {
        std::ostringstream oss;
        oss << hfile.rdbuf();
        handover_note_ = oss.str();
    }
    return true;
}

bool DataStore::save() const {
    std::error_code ec;
    fs::create_directories(data_dir_, ec);
    return save_config() && save_members() && save_attendance() && save_desk_items();
}

bool DataStore::create_backup() const {
    std::error_code ec;
    const std::string stamp = format_time(std::time(nullptr), "%Y%m%d_%H%M%S");
    const fs::path backup_dir = fs::path(data_dir_) / "backups" / stamp;
    fs::create_directories(backup_dir, ec);
    if (ec) {
        return false;
    }

    for (const char* name : {"members.tsv", "attendance.tsv", "desk_items.tsv",
                             "handover.txt", "config.ini"}) {
        const fs::path src = fs::path(data_dir_) / name;
        if (fs::exists(src, ec)) {
            fs::copy_file(src, backup_dir / name, fs::copy_options::overwrite_existing, ec);
        }
    }
    return true;
}

bool DataStore::load_config() {
    std::ifstream ifs(fs::path(data_dir_) / "config.ini");
    if (!ifs) {
        return false;
    }
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        auto pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }
        std::string key = line.substr(0, pos);
        std::string val = line.substr(pos + 1);
        if (key == "admin_pin" && !val.empty()) {
            admin_pin_ = val;
        } else if (key == "debounce_seconds") {
            try {
                int sec = std::stoi(val);
                if (sec >= 0 && sec <= 3600) {
                    debounce_seconds_ = sec;
                }
            } catch (...) {
            }
        } else if (key == "late_grace_minutes") {
            try {
                int g = std::stoi(val);
                if (g >= 0 && g <= 120) {
                    late_grace_minutes_ = g;
                }
            } catch (...) {
            }
        }
    }
    return true;
}

bool DataStore::save_config() const {
    std::ofstream ofs(fs::path(data_dir_) / "config.ini", std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "admin_pin=" << sanitize_field(admin_pin_) << "\n";
    ofs << "debounce_seconds=" << debounce_seconds_ << "\n";
    ofs << "late_grace_minutes=" << late_grace_minutes_ << "\n";
    return true;
}

bool DataStore::load_members() {
    members_.clear();
    next_member_id_ = 1;

    std::ifstream ifs(fs::path(data_dir_) / "members.tsv", std::ios::binary);
    if (!ifs) {
        return false;
    }
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        if (first) {
            first = false;
            continue;
        }
        if (line.empty()) {
            continue;
        }
        auto cols = split_tab(line);
        if (cols.size() < 9) {
            continue;
        }
        Member m;
        try {
            m.id = std::stoi(cols[0]);
        } catch (...) {
            continue;
        }
        m.name = cols[1];
        m.student_id = cols[2];
        m.department = cols[3];
        m.role = cols[4];
        m.phone = cols[5];
        m.nfc_uid = normalize_uid(cols[6]);
        if (cols.size() >= 11) {
            m.duty_day = cols[7];
            m.duty_start = cols[8];
            m.memo = cols[9];
            m.active = (cols[10] != "0");
        } else {
            m.duty_day = "자율";
            m.duty_start = "";
            m.memo = cols[7];
            m.active = (cols[8] != "0");
        }
        if (m.id >= next_member_id_) {
            next_member_id_ = m.id + 1;
        }
        members_.push_back(std::move(m));
    }
    return true;
}

bool DataStore::save_members() const {
    std::ofstream ofs(fs::path(data_dir_) / "members.tsv", std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "id\tname\tstudent_id\tdepartment\trole\tphone\tnfc_uid\tduty_day\tduty_start\tmemo\tactive\n";
    for (const auto& m : members_) {
        ofs << m.id << '\t'
            << sanitize_field(m.name) << '\t'
            << sanitize_field(m.student_id) << '\t'
            << sanitize_field(m.department) << '\t'
            << sanitize_field(m.role) << '\t'
            << sanitize_field(m.phone) << '\t'
            << sanitize_field(m.nfc_uid) << '\t'
            << sanitize_field(m.duty_day.empty() ? "자율" : m.duty_day) << '\t'
            << sanitize_field(m.duty_start) << '\t'
            << sanitize_field(m.memo) << '\t'
            << (m.active ? "1" : "0") << '\n';
    }
    return true;
}

bool DataStore::load_attendance() {
    records_.clear();
    next_record_id_ = 1;

    std::ifstream ifs(fs::path(data_dir_) / "attendance.tsv", std::ios::binary);
    if (!ifs) {
        return false;
    }
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        if (first) {
            first = false;
            continue;
        }
        if (line.empty()) {
            continue;
        }
        auto cols = split_tab(line);
        if (cols.size() < 8) {
            continue;
        }
        AttendanceRecord r;
        try {
            r.record_id = std::stoi(cols[0]);
            r.member_id = std::stoi(cols[1]);
            r.check_in = static_cast<std::time_t>(std::stoll(cols[4]));
            r.check_out = static_cast<std::time_t>(std::stoll(cols[5]));
            r.duration_minutes = std::stoi(cols[6]);
        } catch (...) {
            continue;
        }
        r.member_name = cols[2];
        r.date_str = cols[3];
        if (cols.size() >= 11) {
            r.is_late = (cols[7] == "1");
            try {
                r.late_minutes = std::stoi(cols[8]);
            } catch (...) {
                r.late_minutes = 0;
            }
            r.substitute_for = cols[9];
            r.note = cols[10];
        } else {
            r.note = cols[7];
        }
        if (r.record_id >= next_record_id_) {
            next_record_id_ = r.record_id + 1;
        }
        records_.push_back(std::move(r));
    }
    return true;
}

bool DataStore::save_attendance() const {
    std::ofstream ofs(fs::path(data_dir_) / "attendance.tsv", std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "record_id\tmember_id\tmember_name\tdate\tcheck_in\tcheck_out\tduration_minutes\tis_late\tlate_minutes\tsubstitute_for\tnote\n";
    for (const auto& r : records_) {
        ofs << r.record_id << '\t'
            << r.member_id << '\t'
            << sanitize_field(r.member_name) << '\t'
            << sanitize_field(r.date_str) << '\t'
            << static_cast<long long>(r.check_in) << '\t'
            << static_cast<long long>(r.check_out) << '\t'
            << r.duration_minutes << '\t'
            << (r.is_late ? "1" : "0") << '\t'
            << r.late_minutes << '\t'
            << sanitize_field(r.substitute_for) << '\t'
            << sanitize_field(r.note) << '\n';
    }
    return true;
}

bool DataStore::load_desk_items() {
    desk_items_.clear();
    next_desk_id_ = 1;

    std::ifstream ifs(fs::path(data_dir_) / "desk_items.tsv", std::ios::binary);
    if (!ifs) {
        return false;
    }
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        if (first) {
            first = false;
            continue;
        }
        if (line.empty()) {
            continue;
        }
        auto cols = split_tab(line);
        if (cols.size() < 6) {
            continue;
        }
        LibraryDeskItem item;
        try {
            item.id = std::stoi(cols[0]);
        } catch (...) {
            continue;
        }
        item.category = cols[1];
        item.title = cols[2];
        item.requester = cols[3];
        item.date_str = cols[4];
        item.completed = (cols[5] == "1");
        if (item.id >= next_desk_id_) {
            next_desk_id_ = item.id + 1;
        }
        desk_items_.push_back(std::move(item));
    }
    return true;
}

bool DataStore::save_desk_items() const {
    std::ofstream ofs(fs::path(data_dir_) / "desk_items.tsv", std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "id\tcategory\ttitle\trequester\tdate\tcompleted\n";
    for (const auto& item : desk_items_) {
        ofs << item.id << '\t'
            << sanitize_field(item.category) << '\t'
            << sanitize_field(item.title) << '\t'
            << sanitize_field(item.requester) << '\t'
            << sanitize_field(item.date_str) << '\t'
            << (item.completed ? "1" : "0") << '\n';
    }
    return true;
}

int DataStore::add_member(Member member) {
    member.id = next_member_id_++;
    member.nfc_uid = normalize_uid(member.nfc_uid);
    if (member.role.empty()) {
        member.role = "청운지기";
    }
    if (member.duty_day.empty()) {
        member.duty_day = "자율";
    }
    member.active = true;
    int id = member.id;
    members_.push_back(std::move(member));
    save_members();
    return id;
}

bool DataStore::update_member(const Member& member) {
    for (auto& m : members_) {
        if (m.id == member.id) {
            m.name = member.name;
            m.student_id = member.student_id;
            m.department = member.department;
            m.role = member.role.empty() ? "청운지기" : member.role;
            m.phone = member.phone;
            m.nfc_uid = normalize_uid(member.nfc_uid);
            m.duty_day = member.duty_day.empty() ? "자율" : member.duty_day;
            m.duty_start = member.duty_start;
            m.memo = member.memo;
            m.active = member.active;
            save_members();
            return true;
        }
    }
    return false;
}

bool DataStore::delete_member(int member_id) {
    auto it = std::remove_if(members_.begin(), members_.end(),
                             [member_id](const Member& m) { return m.id == member_id; });
    if (it == members_.end()) {
        return false;
    }
    members_.erase(it, members_.end());
    save_members();
    return true;
}

std::optional<Member> DataStore::get_member(int member_id) const {
    for (const auto& m : members_) {
        if (m.id == member_id) {
            return m;
        }
    }
    return std::nullopt;
}

std::optional<Member> DataStore::find_by_uid(const std::string& raw_uid) const {
    const std::string norm = normalize_uid(raw_uid);
    if (norm.empty()) {
        return std::nullopt;
    }
    for (const auto& m : members_) {
        if (m.active && m.nfc_uid == norm) {
            return m;
        }
    }
    return std::nullopt;
}

std::vector<MemberSummary> DataStore::list_member_summaries(const std::string& keyword) const {
    std::vector<MemberSummary> result;
    const std::string kw = to_lower_ascii(keyword);

    for (const auto& m : members_) {
        if (!kw.empty()) {
            std::string hay = to_lower_ascii(m.name + " " + m.student_id + " " +
                                             m.department + " " + m.role + " " +
                                             m.duty_day + " " + m.nfc_uid);
            if (hay.find(kw) == std::string::npos) {
                continue;
            }
        }
        MemberSummary summary;
        summary.member = m;
        for (const auto& r : records_) {
            if (r.member_id == m.id) {
                summary.session_count++;
                summary.total_minutes += r.duration_minutes;
                if (r.is_late) {
                    summary.late_count++;
                }
                if (!r.substitute_for.empty()) {
                    summary.substitute_count++;
                }
                if (r.check_out == 0) {
                    summary.is_working = true;
                    summary.current_check_in = r.check_in;
                }
            }
        }
        result.push_back(std::move(summary));
    }
    return result;
}

TapResult DataStore::handle_nfc_tap(const std::string& raw_uid,
                                    std::time_t now,
                                    const std::string& substitute_for) {
    if (now == 0) {
        now = std::time(nullptr);
    }
    TapResult res;
    res.nfc_uid = normalize_uid(raw_uid);
    if (res.nfc_uid.empty()) {
        res.action = TapAction::UnregisteredCard;
        res.message = "유효하지 않은 NFC UID입니다.";
        return res;
    }

    auto member_opt = find_by_uid(res.nfc_uid);
    if (!member_opt.has_value()) {
        res.action = TapAction::UnregisteredCard;
        res.message = "미등록 NFC 카드 (" + res.nfc_uid + ")입니다. 청운지기로 바로 등록할 수 있습니다.";
        return res;
    }

    const Member& m = member_opt.value();
    res.member_id = m.id;
    res.member_name = m.name;

    auto last_it = last_tap_time_.find(res.nfc_uid);
    if (last_it != last_tap_time_.end() && (now - last_it->second) < debounce_seconds_) {
        int remain = debounce_seconds_ - static_cast<int>(now - last_it->second);
        res.action = TapAction::Debounced;
        res.message = m.name + " 님 중복 태깅 무시 (" + std::to_string(remain) + "초 후 재시도 가능)";
        return res;
    }
    last_tap_time_[res.nfc_uid] = now;

    for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
        if (it->member_id == m.id && it->check_out == 0) {
            it->check_out = now;
            int mins = static_cast<int>((now - it->check_in) / 60);
            if (mins < 1 && now > it->check_in) {
                mins = 1;
            }
            it->duration_minutes = std::max(0, mins);
            save_attendance();

            res.action = TapAction::CheckedOut;
            res.duration_minutes = it->duration_minutes;
            res.message = m.name + " 님 퇴근 완료! (이번 근무: " + format_duration(it->duration_minutes) + ")";
            return res;
        }
    }

    AttendanceRecord rec;
    rec.record_id = next_record_id_++;
    rec.member_id = m.id;
    rec.member_name = m.name;
    rec.date_str = format_time(now, "%Y-%m-%d");
    rec.check_in = now;
    rec.check_out = 0;
    rec.duration_minutes = 0;
    rec.substitute_for = sanitize_field(substitute_for);

    const std::string today_day = weekday_korean(now);
    const int scheduled_mins = parse_hhmm_minutes(m.duty_start);
    if (rec.substitute_for.empty() && scheduled_mins >= 0 &&
        (m.duty_day == today_day || m.duty_day == "매일")) {
        std::tm tm_now = to_local_tm(now);
        int actual_mins = tm_now.tm_hour * 60 + tm_now.tm_min;
        if (actual_mins > scheduled_mins + late_grace_minutes_) {
            rec.is_late = true;
            rec.late_minutes = actual_mins - scheduled_mins;
        }
    }

    if (!rec.substitute_for.empty()) {
        rec.note = "대타(원담당: " + rec.substitute_for + ")";
    } else if (rec.is_late) {
        rec.note = "지각 (+" + std::to_string(rec.late_minutes) + "분)";
    }

    res.is_late = rec.is_late;
    res.late_minutes = rec.late_minutes;
    records_.push_back(std::move(rec));
    save_attendance();

    res.action = TapAction::CheckedIn;
    res.message = m.name + " 님 출근 처리 (" + format_time(now, "%H:%M:%S") + ")";
    if (!substitute_for.empty()) {
        res.message += " [대타: " + substitute_for + "]";
    } else if (res.is_late) {
        res.message += " [지각 +" + std::to_string(res.late_minutes) + "분]";
    }
    return res;
}

std::vector<AttendanceRecord> DataStore::list_unclosed_records(const std::string& before_date) const {
    std::vector<AttendanceRecord> out;
    for (const auto& r : records_) {
        if (r.check_out == 0) {
            if (before_date.empty() || r.date_str < before_date) {
                out.push_back(r);
            }
        }
    }
    return out;
}

bool DataStore::fix_unclosed_record(int record_id, int duration_minutes, const std::string& note) {
    if (duration_minutes < 0) {
        return false;
    }
    for (auto& r : records_) {
        if (r.record_id == record_id && r.check_out == 0) {
            r.duration_minutes = duration_minutes;
            r.check_out = r.check_in + static_cast<std::time_t>(duration_minutes) * 60;
            std::string tag = note.empty() ? "[관리자 보정]" : ("[관리자 보정] " + note);
            if (r.note.empty()) {
                r.note = tag;
            } else {
                r.note += " / " + tag;
            }
            save_attendance();
            return true;
        }
    }
    return false;
}

std::vector<DutyStatusItem> DataStore::get_duty_status_for_date(std::time_t now) const {
    if (now == 0) {
        now = std::time(nullptr);
    }
    const std::string today_day = weekday_korean(now);
    const std::string today_date = format_time(now, "%Y-%m-%d");

    std::vector<DutyStatusItem> out;
    for (const auto& m : members_) {
        if (!m.active) {
            continue;
        }
        if (m.duty_day != today_day && m.duty_day != "매일") {
            continue;
        }
        DutyStatusItem item;
        item.member = m;
        item.status = "미출근";
        item.check_in_str = "-";

        for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
            if (it->member_id == m.id && it->date_str == today_date) {
                item.check_in_str = format_time(it->check_in, "%H:%M:%S");
                if (it->check_out == 0) {
                    item.status = it->is_late ? ("근무중(지각+" + std::to_string(it->late_minutes) + "분)") : "근무중";
                } else {
                    item.status = it->is_late ? ("지각(+" + std::to_string(it->late_minutes) + "분)") : "출근완료";
                }
                break;
            }
        }
        out.push_back(std::move(item));
    }
    return out;
}

std::vector<AttendanceRecord> DataStore::list_attendance(const std::string& date_filter) const {
    std::vector<AttendanceRecord> out;
    for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
        if (!date_filter.empty() && it->date_str != date_filter) {
            continue;
        }
        out.push_back(*it);
    }
    return out;
}

bool DataStore::export_attendance_csv(const std::string& file_path) const {
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "\xEF\xBB\xBF";
    ofs << "기록번호,날짜,이름,출근시각,퇴근시각,근무시간(분),근무시간(표시),지각여부,대타원담당,비고\n";
    for (const auto& r : records_) {
        ofs << r.record_id << ','
            << escape_csv(r.date_str) << ','
            << escape_csv(r.member_name) << ','
            << escape_csv(format_time(r.check_in, "%H:%M:%S")) << ','
            << escape_csv(r.check_out == 0 ? "미퇴근/근무중" : format_time(r.check_out, "%H:%M:%S")) << ','
            << r.duration_minutes << ','
            << escape_csv(r.check_out == 0 ? "근무중" : format_duration(r.duration_minutes)) << ','
            << escape_csv(r.is_late ? ("지각(+" + std::to_string(r.late_minutes) + "분)") : "정상") << ','
            << escape_csv(r.substitute_for.empty() ? "-" : r.substitute_for) << ','
            << escape_csv(r.note) << '\n';
    }
    return true;
}

bool DataStore::export_summary_csv(const std::string& file_path) const {
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "\xEF\xBB\xBF";
    ofs << "ID,이름,학번/기수,소속,직책,당번요일,당번시각,연락처,NFC_UID,출석횟수,지각횟수,대타횟수,누적시간(분),누적시간(표시)\n";
    for (const auto& s : list_member_summaries()) {
        ofs << s.member.id << ','
            << escape_csv(s.member.name) << ','
            << escape_csv(s.member.student_id) << ','
            << escape_csv(s.member.department) << ','
            << escape_csv(s.member.role) << ','
            << escape_csv(s.member.duty_day) << ','
            << escape_csv(s.member.duty_start) << ','
            << escape_csv(s.member.phone) << ','
            << escape_csv(s.member.nfc_uid) << ','
            << s.session_count << ','
            << s.late_count << ','
            << s.substitute_count << ','
            << s.total_minutes << ','
            << escape_csv(format_duration(s.total_minutes)) << '\n';
    }
    return true;
}

std::string DataStore::quick_export_csv_bundle() const {
    std::error_code ec;
    const fs::path export_dir = fs::path(data_dir_) / "exports";
    fs::create_directories(export_dir, ec);
    const std::string stamp = format_time(std::time(nullptr), "%Y%m%d_%H%M%S");
    const std::string att_path = (export_dir / ("attendance_" + stamp + ".csv")).string();
    const std::string sum_path = (export_dir / ("summary_" + stamp + ".csv")).string();
    if (export_attendance_csv(att_path) && export_summary_csv(sum_path)) {
        return export_dir.string();
    }
    return "";
}

DailyLibraryLog DataStore::get_daily_log(const std::string& date_str) const {
    DailyLibraryLog log;
    log.date_str = date_str.empty() ? format_time(std::time(nullptr), "%Y-%m-%d") : date_str;

    std::ifstream ifs(fs::path(data_dir_) / ("daily_" + log.date_str + ".ini"));
    if (!ifs) {
        return log;
    }
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        auto pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }
        std::string k = line.substr(0, pos);
        std::string v = line.substr(pos + 1);
        if (k == "visitor_count") {
            try { log.visitor_count = std::max(0, std::stoi(v)); } catch (...) {}
        } else if (k == "chk_lights_hvac") {
            log.chk_lights_hvac = (v == "1");
        } else if (k == "chk_kiosk_pc") {
            log.chk_kiosk_pc = (v == "1");
        } else if (k == "chk_shelves") {
            log.chk_shelves = (v == "1");
        } else if (k == "chk_overdue") {
            log.chk_overdue = (v == "1");
        } else if (k == "chk_closing") {
            log.chk_closing = (v == "1");
        }
    }
    return log;
}

bool DataStore::save_daily_log(const DailyLibraryLog& log) {
    std::error_code ec;
    fs::create_directories(data_dir_, ec);
    const std::string d = log.date_str.empty() ? format_time(std::time(nullptr), "%Y-%m-%d") : log.date_str;
    std::ofstream ofs(fs::path(data_dir_) / ("daily_" + d + ".ini"), std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << "visitor_count=" << std::max(0, log.visitor_count) << "\n";
    ofs << "chk_lights_hvac=" << (log.chk_lights_hvac ? "1" : "0") << "\n";
    ofs << "chk_kiosk_pc=" << (log.chk_kiosk_pc ? "1" : "0") << "\n";
    ofs << "chk_shelves=" << (log.chk_shelves ? "1" : "0") << "\n";
    ofs << "chk_overdue=" << (log.chk_overdue ? "1" : "0") << "\n";
    ofs << "chk_closing=" << (log.chk_closing ? "1" : "0") << "\n";
    return true;
}

int DataStore::add_desk_item(LibraryDeskItem item) {
    item.id = next_desk_id_++;
    if (item.category.empty()) {
        item.category = "희망도서";
    }
    if (item.date_str.empty()) {
        item.date_str = format_time(std::time(nullptr), "%Y-%m-%d");
    }
    int id = item.id;
    desk_items_.push_back(std::move(item));
    save_desk_items();
    return id;
}

bool DataStore::toggle_desk_item(int item_id) {
    for (auto& item : desk_items_) {
        if (item.id == item_id) {
            item.completed = !item.completed;
            save_desk_items();
            return true;
        }
    }
    return false;
}

bool DataStore::delete_desk_item(int item_id) {
    auto it = std::remove_if(desk_items_.begin(), desk_items_.end(),
                             [item_id](const LibraryDeskItem& x) { return x.id == item_id; });
    if (it == desk_items_.end()) {
        return false;
    }
    desk_items_.erase(it, desk_items_.end());
    save_desk_items();
    return true;
}

std::vector<LibraryDeskItem> DataStore::list_desk_items() const {
    std::vector<LibraryDeskItem> out(desk_items_.rbegin(), desk_items_.rend());
    return out;
}

std::string DataStore::get_handover_note() const {
    return handover_note_;
}

bool DataStore::save_handover_note(const std::string& note) {
    handover_note_ = note;
    std::error_code ec;
    fs::create_directories(data_dir_, ec);
    std::ofstream ofs(fs::path(data_dir_) / "handover.txt", std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return false;
    }
    ofs << handover_note_;
    return true;
}

void DataStore::set_admin_pin(const std::string& pin) {
    if (!pin.empty()) {
        admin_pin_ = pin;
        save_config();
    }
}

void DataStore::set_debounce_seconds(int seconds) {
    debounce_seconds_ = std::max(0, seconds);
    save_config();
}

}  // namespace sillok
