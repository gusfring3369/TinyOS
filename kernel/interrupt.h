#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace tinyos {

enum class InterruptType {
    TIMER,        // periodic tick from the timer driver
    KEYBOARD,     // user pressed a key / submitted a command
    IO,           // generic I/O completion
};

const char* interruptTypeName(InterruptType t);

// Payload passed to handlers. `data` is opaque (e.g., scancode for keyboard).
struct InterruptContext {
    InterruptType type;
    long sequence;          // monotonic per-controller counter
    long data;              // type-specific
};

using InterruptHandler = std::function<void(const InterruptContext&)>;

// Multi-handler interrupt vector table. registerHandler returns a token that
// can be used to unregister later. trigger* invokes registered handlers in
// the calling thread (synchronous), which is how an ISR really behaves.
class InterruptController {
public:
    using Token = long;

    Token registerHandler(InterruptType type, InterruptHandler handler);
    bool unregisterHandler(InterruptType type, Token token);
    void triggerInterrupt(InterruptType type, long data = 0);

    long count(InterruptType type) const;

private:
    struct Entry {
        Token token;
        InterruptHandler handler;
    };

    mutable std::mutex mu_;
    std::unordered_map<int, std::vector<Entry>> handlers_;
    std::unordered_map<int, long> counters_;
    std::atomic<Token> next_token_{1};
    std::atomic<long> sequence_{0};
};

} // namespace tinyos
