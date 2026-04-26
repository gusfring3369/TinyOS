#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace tinyos {

class Scheduler;

enum class TaskState {
    NEW,          // created but thread not yet started
    READY,        // sitting in the run queue
    RUNNING,      // currently dispatched
    BLOCKED,      // sleeping or waiting on I/O
    TERMINATED    // body returned
};

const char* taskStateName(TaskState s);

// A Task owns its own thread which sits parked on a condition variable until
// the scheduler resumes it. yield()/sleep() park the task back. This gives us
// real preemptive multitasking semantics in user space without coroutines or
// ucontext games -- task bodies can be written as straight-line code with
// real local variables and the stack is preserved across yields.
class Task {
public:
    using Body = std::function<void(Task&)>;

    Task(int id, std::string name, int priority, Body body);
    ~Task();

    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    int id() const { return id_; }
    const std::string& name() const { return name_; }
    int priority() const { return priority_; }
    TaskState state() const { return state_; }
    void setState(TaskState s) { state_ = s; }

    long wakeAtTick() const { return wake_at_tick_; }
    void setWakeAtTick(long t) { wake_at_tick_ = t; }

    bool finished() const { return finished_.load(); }

    // The scheduler binds itself before dispatching so the body can call
    // task.yield()/task.sleep().
    void bindScheduler(Scheduler* s) { sched_ = s; }

    // --- ISR-side -------------------------------------------------------
    void requestPreempt() { preempt_.store(true); }
    void clearPreempt() { preempt_.store(false); }
    bool preemptRequested() const { return preempt_.load(); }

    // --- Scheduler-side -------------------------------------------------
    // Spawns the worker thread (idempotent). The thread waits in park()
    // until resumeAndWait() is called.
    void start();

    // Resume the task, then block until it parks itself (yield/sleep) or
    // finishes. Should only be called by the scheduler dispatch loop.
    void resumeAndWait();

    // Set the kill flag; signals the worker to wake up and exit. Called
    // during scheduler shutdown.
    void killAndJoin();

    // --- Task-body side -------------------------------------------------
    // Called from inside the body. Cooperates with the scheduler.
    void yield();
    void sleep(int ticks);

private:
    void threadMain();
    void park();    // body parks; scheduler is waiting in resumeAndWait()

    int id_;
    std::string name_;
    int priority_;
    TaskState state_ = TaskState::NEW;
    long wake_at_tick_ = 0;
    Body body_;
    Scheduler* sched_ = nullptr;

    std::thread thread_;
    std::mutex mu_;
    std::condition_variable cv_;
    bool may_run_ = false;     // scheduler -> body: "go"
    bool parked_ = true;       // body -> scheduler: "I yielded"
    std::atomic<bool> finished_{false};
    std::atomic<bool> preempt_{false};
    std::atomic<bool> kill_{false};
    bool started_ = false;
};

} // namespace tinyos
