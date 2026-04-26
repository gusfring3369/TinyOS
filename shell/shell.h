#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tinyos {

class Kernel;

// Interactive command shell. Runs on the calling thread (typically main).
// Returns from run() when the user enters `exit` or stdin is closed.
class Shell {
public:
    explicit Shell(Kernel& kernel);

    void run();

private:
    using Args = std::vector<std::string>;
    using CommandFn = std::function<int(Shell&, const Args&)>;

    struct Command {
        std::string name;
        std::string usage;
        std::string description;
        CommandFn fn;
    };

    void registerBuiltins();
    void printPrompt();
    int execute(const std::string& line);
    static std::vector<std::string> tokenize(const std::string& s);

    Kernel& kernel_;
    std::unordered_map<std::string, Command> commands_;
    bool should_exit_ = false;

    // Command implementations.
    int cmdHelp(const Args&);
    int cmdPs(const Args&);
    int cmdRun(const Args&);
    int cmdStop(const Args&);
    int cmdMem(const Args&);
    int cmdAlloc(const Args&);
    int cmdFree(const Args&);
    int cmdSpawn(const Args&);
    int cmdIrq(const Args&);
    int cmdTick(const Args&);
    int cmdExit(const Args&);

    // Tracks live allocations so `free <id>` works without raw addresses.
    std::unordered_map<int, void*> allocs_;
    int next_alloc_id_ = 1;
};

} // namespace tinyos
