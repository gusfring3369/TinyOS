#include "keyboard.h"

#include "../kernel/interrupt.h"
#include "../kernel/kernel.h"
#include "../kernel/logger.h"

namespace tinyos::drivers {

void KeyboardDriver::attach(Kernel& kernel) {
    kernel_ = &kernel;
}

void KeyboardDriver::start() {
    if (running_.exchange(true)) return;
    LOG_INFO("DRV/KBD") << "started";
}

void KeyboardDriver::stop() {
    if (!running_.exchange(false)) return;
    LOG_INFO("DRV/KBD") << "stopped";
}

void KeyboardDriver::submitLine(const std::string& line) {
    if (!running_.load()) return;
    {
        std::lock_guard<std::mutex> lk(mu_);
        queue_.push_back(line);
    }
    if (kernel_) {
        // `data` carries the queued line count so a handler can decide how
        // many entries to drain. Real keyboards pass scancodes; ours passes
        // a queue depth, which is plenty for a simulator.
        long depth;
        {
            std::lock_guard<std::mutex> lk(mu_);
            depth = static_cast<long>(queue_.size());
        }
        kernel_->interrupts().triggerInterrupt(InterruptType::KEYBOARD, depth);
    }
}

bool KeyboardDriver::pop(std::string& out) {
    std::lock_guard<std::mutex> lk(mu_);
    if (queue_.empty()) return false;
    out = std::move(queue_.front());
    queue_.pop_front();
    return true;
}

} // namespace tinyos::drivers
