#pragma once

#include <atomic>
#include <thread>

#include "driver.h"

namespace tinyos::drivers {

// Periodic timer driver. Runs a thread that wakes every `period_ms` and
// raises a TIMER interrupt on the kernel's interrupt controller.
class TimerDriver : public Driver {
public:
    explicit TimerDriver(int period_ms = 50);
    ~TimerDriver() override;

    std::string name() const override { return "timer"; }
    void attach(Kernel& kernel) override;
    void start() override;
    void stop() override;

    int periodMs() const { return period_ms_; }

private:
    void loop();

    int period_ms_;
    Kernel* kernel_ = nullptr;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

} // namespace tinyos::drivers
