// Tiny-OS entry point. Boots the kernel and hands control to the shell.

#include <cstdlib>
#include <iostream>
#include <string>

#include "kernel/kernel.h"
#include "kernel/logger.h"
#include "shell/shell.h"

namespace {

int parseIntArg(const std::string& flag, const std::string& value, int fallback) {
    try { return std::stoi(value); }
    catch (...) {
        std::cerr << "invalid value for " << flag << ": " << value
                  << " (using " << fallback << ")\n";
        return fallback;
    }
}

void printUsage() {
    std::cout <<
        "Usage: tiny-os [options]\n"
        "  --arena <bytes>      memory arena size (default 1048576)\n"
        "  --slice <ticks>      scheduler time slice in ticks (default 5)\n"
        "  --period <ms>        timer period in ms (default 50)\n"
        "  --log <level>        log level: debug|info|warn|error (default info)\n"
        "  --help               show this message\n";
}

tinyos::LogLevel parseLogLevel(const std::string& s, tinyos::LogLevel fallback) {
    if (s == "debug") return tinyos::LogLevel::DEBUG;
    if (s == "info")  return tinyos::LogLevel::INFO;
    if (s == "warn")  return tinyos::LogLevel::WARN;
    if (s == "error") return tinyos::LogLevel::ERROR;
    return fallback;
}

} // namespace

int main(int argc, char** argv) {
    std::size_t arena_bytes  = 1024 * 1024;
    int time_slice_ticks     = 5;
    int timer_period_ms      = 50;
    tinyos::LogLevel level   = tinyos::LogLevel::INFO;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--help") { printUsage(); return 0; }
        if (i + 1 >= argc) { printUsage(); return 1; }
        std::string v = argv[++i];
        if      (a == "--arena")  arena_bytes      = static_cast<std::size_t>(parseIntArg(a, v, 1024 * 1024));
        else if (a == "--slice")  time_slice_ticks = parseIntArg(a, v, 5);
        else if (a == "--period") timer_period_ms  = parseIntArg(a, v, 50);
        else if (a == "--log")    level            = parseLogLevel(v, tinyos::LogLevel::INFO);
        else { std::cerr << "unknown flag: " << a << "\n"; return 1; }
    }

    tinyos::Logger::instance().setLevel(level);

    tinyos::Kernel kernel(arena_bytes, time_slice_ticks, timer_period_ms);
    kernel.boot();

    tinyos::Shell shell(kernel);
    shell.run();

    kernel.shutdown();
    std::cout << "goodbye.\n";
    return 0;
}
