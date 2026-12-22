#pragma once

#include <fstream>
#include <mutex>
#include <string>

namespace fas {

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error
};

class Logger {
public:
    static Logger& instance();

    void initialize(const std::string& logFilePath);
    void setMinLevel(LogLevel level);

    void log(LogLevel level, const std::string& component, const std::string& message);

    static void debug(const std::string& component, const std::string& message);
    static void info(const std::string& component, const std::string& message);
    static void warning(const std::string& component, const std::string& message);
    static void error(const std::string& component, const std::string& message);

    ~Logger();

private:
    Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    std::mutex m_mutex;
    std::ofstream m_file;
    LogLevel m_minLevel = LogLevel::Info;
    bool m_initialized = false;
};

} // namespace fas
