#pragma once

#include <atomic>
#include <deque>
#include <mutex>
#include <string>

#include "driver.h"

namespace tinyos::drivers {

// Keyboard driver. The shell pushes user input here via submitLine(); the
// driver raises a KEYBOARD interrupt for each line so the kernel can route
// it (e.g., to a listening task). It also exposes pop() for code that wants
// to drain the input queue directly.
class KeyboardDriver : public Driver {
public:
    KeyboardDriver() = default;
    ~KeyboardDriver() override = default;

    std::string name() const override { return "keyboard"; }
    void attach(Kernel& kernel) override;
    void start() override;
    void stop() override;

    // Called by the shell on each line of input. Raises KEYBOARD interrupt.
    void submitLine(const std::string& line);

    // Drain one queued line if available.
    bool pop(std::string& out);

private:
    Kernel* kernel_ = nullptr;
    std::atomic<bool> running_{false};
    std::mutex mu_;
    std::deque<std::string> queue_;
};

} // namespace tinyos::drivers
