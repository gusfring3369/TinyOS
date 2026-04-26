#include "shell.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

#include "../drivers/keyboard.h"
#include "../kernel/interrupt.h"
#include "../kernel/kernel.h"
#include "../kernel/logger.h"
#include "../kernel/memory.h"
#include "../kernel/scheduler.h"

namespace tinyos {

Shell::Shell(Kernel& kernel) : kernel_(kernel) {
    registerBuiltins();
}

void Shell::registerBuiltins() {
    commands_["help"]  = {"help",  "help",                 "show available commands",
                          [](Shell& s, const Args& a) { return s.cmdHelp(a); }};
    commands_["ps"]    = {"ps",    "ps",                   "list tasks",
                          [](Shell& s, const Args& a) { return s.cmdPs(a); }};
    commands_["run"]   = {"run",   "run",                  "start the scheduler",
                          [](Shell& s, const Args& a) { return s.cmdRun(a); }};
    commands_["stop"]  = {"stop",  "stop",                 "stop the scheduler",
                          [](Shell& s, const Args& a) { return s.cmdStop(a); }};
    commands_["mem"]   = {"mem",   "mem [-v]",             "show memory usage; -v dumps blocks",
                          [](Shell& s, const Args& a) { return s.cmdMem(a); }};
    commands_["alloc"] = {"alloc", "alloc <size>",         "allocate memory; prints handle",
                          [](Shell& s, const Args& a) { return s.cmdAlloc(a); }};
    commands_["free"]  = {"free",  "free <handle>",        "free a previous allocation",
                          [](Shell& s, const Args& a) { return s.cmdFree(a); }};
    commands_["spawn"] = {"spawn", "spawn <demo> [args]",  "spawn a demo task: counter, sleeper, hog, alloc",
                          [](Shell& s, const Args& a) { return s.cmdSpawn(a); }};
    commands_["irq"]   = {"irq",   "irq <type> [data]",    "raise an interrupt: timer, keyboard, io",
                          [](Shell& s, const Args& a) { return s.cmdIrq(a); }};
    commands_["tick"]  = {"tick",  "tick",                 "show current scheduler tick",
                          [](Shell& s, const Args& a) { return s.cmdTick(a); }};
    commands_["exit"]  = {"exit",  "exit",                 "shut down and quit",
                          [](Shell& s, const Args& a) { return s.cmdExit(a); }};
    commands_["quit"]  = commands_["exit"];
}

void Shell::printPrompt() {
    std::cout << "tiny-os> " << std::flush;
}

void Shell::run() {
    std::cout << "Tiny-OS shell. Type `help` for commands.\n";
    std::string line;
    while (!should_exit_) {
        printPrompt();
        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            break;
        }
        if (line.empty()) continue;
        execute(line);
    }
}

int Shell::execute(const std::string& line) {
    auto tokens = tokenize(line);
    if (tokens.empty()) return 0;
    auto it = commands_.find(tokens[0]);
    if (it == commands_.end()) {
        std::cout << "unknown command: " << tokens[0] << " (try `help`)\n";
        return 1;
    }
    Args args(tokens.begin() + 1, tokens.end());
    // Notify the keyboard driver -- this raises a KEYBOARD interrupt.
    kernel_.keyboard().submitLine(line);
    return it->second.fn(*this, args);
}

std::vector<std::string> Shell::tokenize(const std::string& s) {
    std::istringstream iss(s);
    std::vector<std::string> tokens;
    std::string t;
    while (iss >> t) tokens.push_back(t);
    return tokens;
}

// --------------------------------------------------------------------------
// Command implementations
// --------------------------------------------------------------------------

int Shell::cmdHelp(const Args&) {
    std::cout << "available commands:\n";
    // Stable, predictable ordering.
    static const std::vector<std::string> order = {
        "help", "ps", "run", "stop", "mem", "alloc", "free",
        "spawn", "irq", "tick", "exit"
    };
    for (const auto& name : order) {
        auto it = commands_.find(name);
        if (it == commands_.end()) continue;
        std::cout << "  " << std::left << std::setfill(' ') << std::setw(22)
                  << it->second.usage << it->second.description << '\n';
    }
    std::cout << std::right;
    return 0;
}

int Shell::cmdPs(const Args&) {
    auto tasks = kernel_.scheduler().listTasks();
    std::cout << std::setfill(' ');
    std::cout << "  ID  PRIO  STATE       NAME\n";
    std::cout << "  --  ----  ----------  ----\n";
    for (const auto& t : tasks) {
        std::cout << "  " << std::right << std::setw(2) << t.id
                  << "  " << std::setw(4) << t.priority
                  << "  " << std::left  << std::setw(10) << taskStateName(t.state)
                  << "  " << t.name << '\n';
    }
    std::cout << std::right;
    if (tasks.empty()) std::cout << "  (no tasks)\n";
    return 0;
}

int Shell::cmdRun(const Args&) {
    if (kernel_.scheduler().isRunning()) {
        std::cout << "scheduler already running\n";
        return 0;
    }
    kernel_.scheduler().start();
    return 0;
}

int Shell::cmdStop(const Args&) {
    if (!kernel_.scheduler().isRunning()) {
        std::cout << "scheduler not running\n";
        return 0;
    }
    kernel_.scheduler().stop();
    return 0;
}

int Shell::cmdMem(const Args& args) {
    auto s = kernel_.memory().stats();
    std::cout << "memory: total=" << s.total_bytes
              << " used=" << s.used_bytes
              << " free=" << s.free_bytes
              << " blocks=" << s.block_count
              << " (free=" << s.free_block_count
              << ", largest_free=" << s.largest_free_block << ")\n";
    if (!args.empty() && args[0] == "-v") {
        auto blocks = kernel_.memory().dumpBlocks();
        std::cout << std::setfill(' ') << std::right;
        std::cout << "  OFFSET     SIZE    STATE\n";
        for (const auto& b : blocks) {
            std::cout << "  " << std::setw(6) << b.offset
                      << "  " << std::setw(7) << b.size
                      << "  " << (b.free ? "free" : "USED") << '\n';
        }
    }
    return 0;
}

int Shell::cmdAlloc(const Args& args) {
    if (args.empty()) {
        std::cout << "usage: alloc <size>\n";
        return 1;
    }
    std::size_t size = 0;
    try { size = std::stoul(args[0]); }
    catch (...) { std::cout << "invalid size\n"; return 1; }
    void* p = kernel_.memory().allocate(size);
    if (!p) {
        std::cout << "alloc failed (OOM)\n";
        return 1;
    }
    int id = next_alloc_id_++;
    allocs_[id] = p;
    std::cout << "allocated " << size << " bytes -> handle #" << id
              << " (ptr=" << p << ")\n";
    return 0;
}

int Shell::cmdFree(const Args& args) {
    if (args.empty()) {
        std::cout << "usage: free <handle>\n";
        return 1;
    }
    int id = 0;
    try { id = std::stoi(args[0]); }
    catch (...) { std::cout << "invalid handle\n"; return 1; }
    auto it = allocs_.find(id);
    if (it == allocs_.end()) {
        std::cout << "no such handle\n";
        return 1;
    }
    if (kernel_.memory().free(it->second)) {
        allocs_.erase(it);
        std::cout << "freed handle #" << id << '\n';
    } else {
        std::cout << "free failed\n";
    }
    return 0;
}

int Shell::cmdTick(const Args&) {
    std::cout << "tick=" << kernel_.scheduler().currentTick()
              << " running=" << (kernel_.scheduler().isRunning() ? "yes" : "no") << '\n';
    return 0;
}

int Shell::cmdIrq(const Args& args) {
    if (args.empty()) {
        std::cout << "usage: irq <timer|keyboard|io> [data]\n";
        return 1;
    }
    InterruptType type;
    if      (args[0] == "timer")    type = InterruptType::TIMER;
    else if (args[0] == "keyboard") type = InterruptType::KEYBOARD;
    else if (args[0] == "io")       type = InterruptType::IO;
    else { std::cout << "unknown interrupt type\n"; return 1; }
    long data = 0;
    if (args.size() >= 2) {
        try { data = std::stol(args[1]); } catch (...) {}
    }
    kernel_.interrupts().triggerInterrupt(type, data);
    return 0;
}

int Shell::cmdExit(const Args&) {
    should_exit_ = true;
    return 0;
}

// --------------------------------------------------------------------------
// Demo task spawners
// --------------------------------------------------------------------------

int Shell::cmdSpawn(const Args& args) {
    if (args.empty()) {
        std::cout << "usage: spawn <counter|sleeper|hog|alloc> [args]\n";
        return 1;
    }
    const std::string& kind = args[0];

    if (kind == "counter") {
        // Counts to N, yielding each iteration so the scheduler can preempt.
        int n = (args.size() >= 2) ? std::stoi(args[1]) : 20;
        int prio = (args.size() >= 3) ? std::stoi(args[2]) : 0;
        int id = kernel_.scheduler().addTask("counter", [n](Task& self) {
            for (int i = 1; i <= n; ++i) {
                LOG_INFO("TASK") << self.name() << "#" << self.id()
                                 << " step " << i << "/" << n;
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                self.yield();
            }
        }, prio);
        std::cout << "spawned counter (id=" << id << ", n=" << n << ", prio=" << prio << ")\n";
    } else if (kind == "sleeper") {
        // Wakes, logs, sleeps for N ticks, repeats M times.
        int sleep_ticks = (args.size() >= 2) ? std::stoi(args[1]) : 5;
        int reps = (args.size() >= 3) ? std::stoi(args[2]) : 3;
        int id = kernel_.scheduler().addTask("sleeper", [sleep_ticks, reps](Task& self) {
            for (int i = 1; i <= reps; ++i) {
                LOG_INFO("TASK") << self.name() << "#" << self.id()
                                 << " awake (" << i << "/" << reps << "), sleeping "
                                 << sleep_ticks << " ticks";
                self.sleep(sleep_ticks);
            }
        });
        std::cout << "spawned sleeper (id=" << id << ", sleep=" << sleep_ticks
                  << " ticks, reps=" << reps << ")\n";
    } else if (kind == "hog") {
        // CPU hog: never yields voluntarily until done. Demonstrates that
        // scheduling is cooperative -- no yields means it runs to completion.
        // (Realistic kernels would preempt via signals; we log a warning.)
        int n = (args.size() >= 2) ? std::stoi(args[1]) : 5;
        int id = kernel_.scheduler().addTask("hog", [n](Task& self) {
            LOG_WARN("TASK") << self.name() << "#" << self.id()
                             << " refusing to yield for " << n << " steps";
            for (int i = 1; i <= n; ++i) {
                LOG_INFO("TASK") << self.name() << "#" << self.id()
                                 << " hog step " << i;
                std::this_thread::sleep_for(std::chrono::milliseconds(40));
            }
        });
        std::cout << "spawned hog (id=" << id << ")\n";
    } else if (kind == "alloc") {
        // Demonstrates kernel memory APIs from inside a task.
        std::size_t bytes = (args.size() >= 2) ? std::stoul(args[1]) : 256;
        Kernel* k = &kernel_;
        int id = kernel_.scheduler().addTask("alloc-demo", [k, bytes](Task& self) {
            void* p = k->memory().allocate(bytes);
            self.yield();
            if (p) {
                LOG_INFO("TASK") << self.name() << "#" << self.id()
                                 << " holding " << bytes << " bytes";
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
                k->memory().free(p);
            }
        });
        std::cout << "spawned alloc-demo (id=" << id << ", size=" << bytes << ")\n";
    } else {
        std::cout << "unknown demo: " << kind << '\n';
        return 1;
    }
    return 0;
}

} // namespace tinyos
