#pragma once

#include <memory>
#include <vector>

#include "interrupt.h"
#include "memory.h"
#include "scheduler.h"

namespace tinyos {
namespace drivers {
class Driver;
class TimerDriver;
class KeyboardDriver;
} // namespace drivers

// Top-level kernel facade. Owns the scheduler, memory manager, interrupt
// controller, and registered drivers. Wires the timer interrupt to the
// scheduler at boot. Use Kernel::boot() once on startup, Kernel::shutdown()
// before exit.
class Kernel {
public:
    Kernel(std::size_t arena_bytes = 1024 * 1024,
           int time_slice_ticks = 5,
           int timer_period_ms = 50);
    ~Kernel();

    // Initializes drivers, registers ISR routing. Idempotent.
    void boot();

    // Stops scheduler + drivers.
    void shutdown();

    Scheduler& scheduler() { return scheduler_; }
    MemoryManager& memory() { return memory_; }
    InterruptController& interrupts() { return interrupts_; }

    drivers::TimerDriver& timer() { return *timer_; }
    drivers::KeyboardDriver& keyboard() { return *keyboard_; }

private:
    Scheduler scheduler_;
    MemoryManager memory_;
    InterruptController interrupts_;

    std::unique_ptr<drivers::TimerDriver> timer_;
    std::unique_ptr<drivers::KeyboardDriver> keyboard_;
    std::vector<drivers::Driver*> registered_;

    bool booted_ = false;
};

} // namespace tinyos
