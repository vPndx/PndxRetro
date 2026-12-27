#pragma once

#include <deque>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace pndx::core {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

struct LogEntry {
    std::string timestamp;
    LogLevel level = LogLevel::Info;
    std::string category;
    std::string message;
};

/**
 * @brief Thread-safe application logger writing to file, console, and an in-memory ring buffer.
 */
class Logger {
public:
    static Logger& instance();

    void setLogFile(const std::string& filePath);
    void setMinimumLevel(LogLevel level);
    void setConsoleOutput(bool enabled);

    void log(LogLevel level, const std::string& category, const std::string& message);
    void debug(const std::string& category, const std::string& message);
    void info(const std::string& category, const std::string& message);
    void warn(const std::string& category, const std::string& message);
    void error(const std::string& category, const std::string& message);

    std::vector<LogEntry> recentEntries() const;
    void clearRecent();

    static std::string levelToString(LogLevel level);

private:
    Logger() = default;
    ~Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static std::string currentTimestamp();

    mutable std::mutex mutex_;
    std::ofstream fileStream_;
    std::deque<LogEntry> recent_;
    LogLevel minLevel_ = LogLevel::Info;
    bool consoleOutput_ = true;
    static constexpr size_t kMaxRecentEntries = 200;
};

} // namespace pndx::core
