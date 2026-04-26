#pragma once

#include <string>

namespace tinyos {
class Kernel;
} // namespace tinyos

namespace tinyos::drivers {

// Common driver interface. Drivers are owned by the Kernel; start() spins up
// any background threads, stop() joins them. attach() is called once at
// registration so the driver can stash a kernel pointer for raising
// interrupts.
class Driver {
public:
    virtual ~Driver() = default;

    virtual std::string name() const = 0;
    virtual void attach(Kernel& kernel) = 0;
    virtual void start() = 0;
    virtual void stop() = 0;
};

} // namespace tinyos::drivers
