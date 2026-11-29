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
    std::tm tm_val{};
#ifdef _WIN32
    localtime_s(&tm_val, &t);
#else
    localtime_r(&t, &tm_val);
#endif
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
    return save_config() && save_members() && save_attendance();
}

bool DataStore::create_backup() const {
    std::error_code ec;
    const std::string stamp = format_time(std::time(nullptr), "%Y%m%d_%H%M%S");
    const fs::path backup_dir = fs::path(data_dir_) / "backups" / stamp;
    fs::create_directories(backup_dir, ec);
    if (ec) {
        return false;
    }

    for (const char* name : {"members.tsv", "attendance.tsv", "handover.txt", "config.ini"}) {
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
        m.memo = cols[7];
        m.active = (cols[8] != "0");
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
    ofs << "id\tname\tstudent_id\tdepartment\trole\tphone\tnfc_uid\tmemo\tactive\n";
    for (const auto& m : members_) {
        ofs << m.id << '\t'
            << sanitize_field(m.name) << '\t'
            << sanitize_field(m.student_id) << '\t'
            << sanitize_field(m.department) << '\t'
            << sanitize_field(m.role) << '\t'
            << sanitize_field(m.phone) << '\t'
            << sanitize_field(m.nfc_uid) << '\t'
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
        r.note = cols[7];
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
    ofs << "record_id\tmember_id\tmember_name\tdate\tcheck_in\tcheck_out\tduration_minutes\tnote\n";
    for (const auto& r : records_) {
        ofs << r.record_id << '\t'
            << r.member_id << '\t'
            << sanitize_field(r.member_name) << '\t'
            << sanitize_field(r.date_str) << '\t'
            << static_cast<long long>(r.check_in) << '\t'
            << static_cast<long long>(r.check_out) << '\t'
            << r.duration_minutes << '\t'
            << sanitize_field(r.note) << '\n';
    }
    return true;
}

int DataStore::add_member(Member member) {
    member.id = next_member_id_++;
    member.nfc_uid = normalize_uid(member.nfc_uid);
    if (member.role.empty()) {
        member.role = "청운지기";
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
                                             m.department + " " + m.role + " " + m.nfc_uid);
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

TapResult DataStore::handle_nfc_tap(const std::string& raw_uid, std::time_t now) {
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
    records_.push_back(std::move(rec));
    save_attendance();

    res.action = TapAction::CheckedIn;
    res.message = m.name + " 님 출근 처리되었습니다! (" + format_time(now, "%H:%M:%S") + ")";
    return res;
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
    ofs << "기록번호,날짜,이름,출근시각,퇴근시각,근무시간(분),근무시간(표시),비고\n";
    for (const auto& r : records_) {
        ofs << r.record_id << ','
            << escape_csv(r.date_str) << ','
            << escape_csv(r.member_name) << ','
            << escape_csv(format_time(r.check_in, "%H:%M:%S")) << ','
            << escape_csv(r.check_out == 0 ? "근무중" : format_time(r.check_out, "%H:%M:%S")) << ','
            << r.duration_minutes << ','
            << escape_csv(r.check_out == 0 ? "근무중" : format_duration(r.duration_minutes)) << ','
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
    ofs << "ID,이름,학번/기수,소속,직책,연락처,NFC_UID,출석횟수,누적시간(분),누적시간(표시)\n";
    for (const auto& s : list_member_summaries()) {
        ofs << s.member.id << ','
            << escape_csv(s.member.name) << ','
            << escape_csv(s.member.student_id) << ','
            << escape_csv(s.member.department) << ','
            << escape_csv(s.member.role) << ','
            << escape_csv(s.member.phone) << ','
            << escape_csv(s.member.nfc_uid) << ','
            << s.session_count << ','
            << s.total_minutes << ','
            << escape_csv(format_duration(s.total_minutes)) << '\n';
    }
    return true;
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
