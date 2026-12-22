#include "Logger.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace fas {

namespace {
const char* levelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug:   return "DEBUG";
        case LogLevel::Info:    return "INFO ";
        case LogLevel::Warning: return "WARN ";
        case LogLevel::Error:   return "ERROR";
    }
    return "INFO ";
}

std::string currentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}
} // namespace

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

Logger::~Logger() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_file.is_open()) {
        m_file.close();
    }
}

void Logger::initialize(const std::string& logFilePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::filesystem::path p(logFilePath);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    if (m_file.is_open()) {
        m_file.close();
    }
    m_file.open(logFilePath, std::ios::out | std::ios::app);
    m_initialized = m_file.is_open();
}

void Logger::setMinLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_minLevel = level;
}

void Logger::log(LogLevel level, const std::string& component, const std::string& message) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (static_cast<int>(level) < static_cast<int>(m_minLevel)) {
        return;
    }

    std::string line = "[" + currentTimestamp() + "] [" + levelToString(level) + "] [" + component + "] " + message;
    if (level == LogLevel::Error || level == LogLevel::Warning) {
        std::cerr << line << std::endl;
    } else {
        std::cout << line << std::endl;
    }

    if (m_initialized && m_file.is_open()) {
        m_file << line << '\n';
        m_file.flush();
    }
}

void Logger::debug(const std::string& component, const std::string& message) {
    instance().log(LogLevel::Debug, component, message);
}

void Logger::info(const std::string& component, const std::string& message) {
    instance().log(LogLevel::Info, component, message);
}

void Logger::warning(const std::string& component, const std::string& message) {
    instance().log(LogLevel::Warning, component, message);
}

void Logger::error(const std::string& component, const std::string& message) {
    instance().log(LogLevel::Error, component, message);
}

} // namespace fas
