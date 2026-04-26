#include "timer.h"

#include <chrono>

#include "../kernel/interrupt.h"
#include "../kernel/kernel.h"
#include "../kernel/logger.h"

namespace tinyos::drivers {

TimerDriver::TimerDriver(int period_ms) : period_ms_(period_ms) {}

TimerDriver::~TimerDriver() {
    stop();
}

void TimerDriver::attach(Kernel& kernel) {
    kernel_ = &kernel;
}

void TimerDriver::start() {
    if (!kernel_) return;
    if (running_.exchange(true)) return;
    LOG_INFO("DRV/TIMER") << "starting (period=" << period_ms_ << "ms)";
    thread_ = std::thread([this] { loop(); });
}

void TimerDriver::stop() {
    if (!running_.exchange(false)) return;
    if (thread_.joinable()) thread_.join();
    LOG_INFO("DRV/TIMER") << "stopped";
}

void TimerDriver::loop() {
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(period_ms_));
        if (!running_.load()) break;
        kernel_->interrupts().triggerInterrupt(InterruptType::TIMER);
    }
}

} // namespace tinyos::drivers
