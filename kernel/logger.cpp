#include "logger.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>

namespace tinyos {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

void Logger::setLevel(LogLevel level) {
    std::lock_guard<std::mutex> lk(mu_);
    min_level_ = level;
}

static const char* levelString(LogLevel lvl) {
    switch (lvl) {
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO:  return "INFO ";
        case LogLevel::WARN:  return "WARN ";
        case LogLevel::ERROR: return "ERROR";
    }
    return "?????";
}

void Logger::log(LogLevel level, const std::string& tag, const std::string& msg) {
    std::lock_guard<std::mutex> lk(mu_);
    if (static_cast<int>(level) < static_cast<int>(min_level_)) return;

    using namespace std::chrono;
    auto now = system_clock::now();
    auto t   = system_clock::to_time_t(now);
    auto ms  = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;

    std::tm tm_buf{};
#if defined(_WIN32)
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif

    // Format into a private stream so we never mutate std::cout's flags
    // (e.g., leaking setfill('0') into other modules that share std::cout).
    std::ostringstream os;
    os << '[' << std::put_time(&tm_buf, "%H:%M:%S")
       << '.' << std::setw(3) << std::setfill('0') << ms.count()
       << "] [" << levelString(level) << "] [" << tag << "] "
       << msg << '\n';
    std::cout << os.str() << std::flush;
}

} // namespace tinyos
