#include "kernel.h"

#include "../drivers/keyboard.h"
#include "../drivers/timer.h"
#include "logger.h"

namespace tinyos {

Kernel::Kernel(std::size_t arena_bytes, int time_slice_ticks, int timer_period_ms)
    : scheduler_(time_slice_ticks),
      memory_(arena_bytes),
      timer_(std::make_unique<drivers::TimerDriver>(timer_period_ms)),
      keyboard_(std::make_unique<drivers::KeyboardDriver>()) {}

Kernel::~Kernel() {
    shutdown();
}

void Kernel::boot() {
    if (booted_) return;
    booted_ = true;
    LOG_INFO("KERNEL") << "booting tiny-os";

    timer_->attach(*this);
    keyboard_->attach(*this);
    registered_ = {timer_.get(), keyboard_.get()};

    // Hard-wire the timer ISR -> scheduler tick.
    interrupts_.registerHandler(InterruptType::TIMER,
        [this](const InterruptContext&) { scheduler_.onTimerTick(); });

    // Default keyboard handler just logs the depth; user tasks can register
    // additional handlers to react to input.
    interrupts_.registerHandler(InterruptType::KEYBOARD,
        [](const InterruptContext& ctx) {
            LOG_DEBUG("INTR") << "keyboard isr (queue depth=" << ctx.data << ")";
        });

    // Bring drivers online.
    for (auto* d : registered_) d->start();

    LOG_INFO("KERNEL") << "boot complete";
}

void Kernel::shutdown() {
    if (!booted_) return;
    booted_ = false;
    LOG_INFO("KERNEL") << "shutting down";
    scheduler_.stop();
    for (auto* d : registered_) d->stop();
    LOG_INFO("KERNEL") << "shutdown complete";
}

} // namespace tinyos
