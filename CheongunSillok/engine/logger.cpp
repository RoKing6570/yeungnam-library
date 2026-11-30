#include "logger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace cheongun {

namespace {

std::tm local_tm_now(std::time_t t) {
    std::tm tm_val{};
#ifdef _WIN32
    localtime_s(&tm_val, &t);
#else
    localtime_r(&t, &tm_val);
#endif
    return tm_val;
}

std::string format_date_str(std::time_t t) {
    std::tm tm_val = local_tm_now(t);
    char buf[16]{};
    std::strftime(buf, sizeof(buf), "%Y%m%d", &tm_val);
    return std::string(buf);
}

std::string format_timestamp_str(std::time_t t) {
    std::tm tm_val = local_tm_now(t);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_val);
    return std::string(buf);
}

}  // namespace

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

const char* Logger::level_korean(LogLevel lv) {
    switch (lv) {
        case LogLevel::Debug: return "상세";
        case LogLevel::Info:  return "정보";
        case LogLevel::Warn:  return "주의";
        case LogLevel::Error: return "오류";
    }
    return "정보";
}

void Logger::init(const std::string& log_dir, int keep_days) {
    std::lock_guard<std::mutex> lock(mutex_);
    log_dir_ = log_dir;
    keep_days_ = keep_days;
    std::error_code ec;
    fs::create_directories(log_dir_, ec);
    initialized_ = true;
    rotate_if_needed_locked();
    cleanup_old_logs_locked();
}

void Logger::shutdown() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
    initialized_ = false;
}

void Logger::rotate_if_needed_locked() {
    if (!initialized_) return;
    const std::string today = format_date_str(std::time(nullptr));
    if (today != current_date_ || !file_.is_open()) {
        if (file_.is_open()) file_.close();
        current_date_ = today;
        current_file_path_ = (fs::path(log_dir_) / ("cheongun_" + today + ".log")).string();
        file_.open(current_file_path_, std::ios::binary | std::ios::app);
    }
}

void Logger::cleanup_old_logs_locked() {
    if (keep_days_ <= 0) return;
    std::error_code ec;
    const auto now_tp = fs::file_time_type::clock::now();
    const auto max_age = std::chrono::hours(24 * keep_days_);
    for (const auto& entry : fs::directory_iterator(log_dir_, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::string name = entry.path().filename().string();
        if (name.rfind("cheongun_", 0) == 0 && entry.path().extension() == ".log") {
            auto ftime = entry.last_write_time(ec);
            if (!ec && (now_tp - ftime) > max_age) {
                fs::remove(entry.path(), ec);
            }
        }
    }
}

void Logger::log(LogLevel level,
                 const std::string& module_name,
                 const std::string& func_name,
                 const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string ts = format_timestamp_str(std::time(nullptr));

    LogEntry entry;
    entry.timestamp = ts;
    entry.level = level;
    entry.source_module = module_name.empty() ? "엔진" : module_name;
    entry.function_name = func_name;
    entry.message = message;

    ring_buffer_.push_back(entry);
    if (ring_buffer_.size() > 1000) {
        ring_buffer_.erase(ring_buffer_.begin(), ring_buffer_.begin() + 200);
    }

    if (initialized_) {
        rotate_if_needed_locked();
        if (file_.is_open()) {
            file_ << "[" << ts << "] [" << level_korean(level) << "] "
                  << "[모듈:" << entry.source_module << " / 함수:" << entry.function_name << "] "
                  << entry.message << "\n";
            file_.flush();
        }
    }
}

std::vector<LogEntry> Logger::recent_entries(std::size_t max_count) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (ring_buffer_.size() <= max_count) return ring_buffer_;
    return std::vector<LogEntry>(ring_buffer_.end() - static_cast<std::ptrdiff_t>(max_count),
                                 ring_buffer_.end());
}

void Logger::clear_memory_buffer() {
    std::lock_guard<std::mutex> lock(mutex_);
    ring_buffer_.clear();
}

std::string Logger::current_log_path() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_file_path_;
}

std::string Logger::log_directory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return log_dir_;
}

}  // namespace cheongun
