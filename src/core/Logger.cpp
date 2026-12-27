#include "core/Logger.hpp"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace pndx::core {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

void Logger::setLogFile(const std::string& filePath) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fileStream_.is_open()) {
        fileStream_.close();
    }
    if (filePath.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::path p(filePath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    fileStream_.open(filePath, std::ios::app);
}

void Logger::setMinimumLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    minLevel_ = level;
}

void Logger::setConsoleOutput(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    consoleOutput_ = enabled;
}

void Logger::log(LogLevel level, const std::string& category, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (static_cast<int>(level) < static_cast<int>(minLevel_)) {
        return;
    }

    const std::string ts = currentTimestamp();
    LogEntry entry{ts, level, category, message};

    if (recent_.size() >= kMaxRecentEntries) {
        recent_.pop_front();
    }
    recent_.push_back(entry);

    const std::string line = "[" + ts + "] [" + levelToString(level) + "] [" + category + "] " + message;
    if (fileStream_.is_open()) {
        fileStream_ << line << '\n';
        fileStream_.flush();
    }
    if (consoleOutput_) {
        if (level == LogLevel::Error || level == LogLevel::Warn) {
            std::cerr << line << '\n';
        } else {
            std::cout << line << '\n';
        }
    }
}

void Logger::debug(const std::string& category, const std::string& message) {
    log(LogLevel::Debug, category, message);
}

void Logger::info(const std::string& category, const std::string& message) {
    log(LogLevel::Info, category, message);
}

void Logger::warn(const std::string& category, const std::string& message) {
    log(LogLevel::Warn, category, message);
}

void Logger::error(const std::string& category, const std::string& message) {
    log(LogLevel::Error, category, message);
}

std::vector<LogEntry> Logger::recentEntries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {recent_.begin(), recent_.end()};
}

void Logger::clearRecent() {
    std::lock_guard<std::mutex> lock(mutex_);
    recent_.clear();
}

std::string Logger::levelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

std::string Logger::currentTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &tt);
#else
    localtime_r(&tt, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

} // namespace pndx::core
