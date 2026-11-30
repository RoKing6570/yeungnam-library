#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace cheongun {

enum class LogLevel {
    Debug = 0,
    Info,
    Warn,
    Error
};

struct LogEntry {
    std::string timestamp;
    LogLevel level = LogLevel::Info;
    std::string source_module;
    std::string function_name;
    std::string message;
};

class Logger {
public:
    static Logger& instance();

    void init(const std::string& log_dir = "logs", int keep_days = 30);
    void shutdown();

    void log(LogLevel level,
             const std::string& module_name,
             const std::string& func_name,
             const std::string& message);

    std::vector<LogEntry> recent_entries(std::size_t max_count = 300) const;
    void clear_memory_buffer();
    std::string current_log_path() const;
    std::string log_directory() const;

    static const char* level_korean(LogLevel lv);

private:
    Logger() = default;
    void rotate_if_needed_locked();
    void cleanup_old_logs_locked();

    mutable std::mutex mutex_;
    std::string log_dir_ = "logs";
    std::string current_date_;
    std::string current_file_path_;
    std::ofstream file_;
    std::vector<LogEntry> ring_buffer_;
    int keep_days_ = 30;
    bool initialized_ = false;
};

#define CG_LOG_DEBUG(mod, msg) ::cheongun::Logger::instance().log(::cheongun::LogLevel::Debug, (mod), __func__, (msg))
#define CG_LOG_INFO(mod, msg)  ::cheongun::Logger::instance().log(::cheongun::LogLevel::Info,  (mod), __func__, (msg))
#define CG_LOG_WARN(mod, msg)  ::cheongun::Logger::instance().log(::cheongun::LogLevel::Warn,  (mod), __func__, (msg))
#define CG_LOG_ERROR(mod, msg) ::cheongun::Logger::instance().log(::cheongun::LogLevel::Error, (mod), __func__, (msg))

}  // namespace cheongun
