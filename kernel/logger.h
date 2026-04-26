#pragma once

#include <mutex>
#include <sstream>
#include <string>

namespace tinyos {

enum class LogLevel { DEBUG, INFO, WARN, ERROR };

// Thread-safe logger. Each log() call atomically prints a single line so
// messages from the timer thread / scheduler thread / shell never tear.
class Logger {
public:
    static Logger& instance();

    void setLevel(LogLevel level);
    void log(LogLevel level, const std::string& tag, const std::string& msg);

    // Convenience helpers.
    void debug(const std::string& tag, const std::string& msg) { log(LogLevel::DEBUG, tag, msg); }
    void info(const std::string& tag, const std::string& msg)  { log(LogLevel::INFO,  tag, msg); }
    void warn(const std::string& tag, const std::string& msg)  { log(LogLevel::WARN,  tag, msg); }
    void error(const std::string& tag, const std::string& msg) { log(LogLevel::ERROR, tag, msg); }

private:
    Logger() = default;
    std::mutex mu_;
    LogLevel min_level_ = LogLevel::INFO;
};

// Stream-style helper: LOG_INFO("SCHED") << "task " << id << " ran";
class LogStream {
public:
    LogStream(LogLevel level, std::string tag) : level_(level), tag_(std::move(tag)) {}
    ~LogStream() { Logger::instance().log(level_, tag_, ss_.str()); }

    template <typename T>
    LogStream& operator<<(const T& v) { ss_ << v; return *this; }

private:
    LogLevel level_;
    std::string tag_;
    std::ostringstream ss_;
};

#define LOG_DEBUG(tag) ::tinyos::LogStream(::tinyos::LogLevel::DEBUG, tag)
#define LOG_INFO(tag)  ::tinyos::LogStream(::tinyos::LogLevel::INFO,  tag)
#define LOG_WARN(tag)  ::tinyos::LogStream(::tinyos::LogLevel::WARN,  tag)
#define LOG_ERROR(tag) ::tinyos::LogStream(::tinyos::LogLevel::ERROR, tag)

} // namespace tinyos
