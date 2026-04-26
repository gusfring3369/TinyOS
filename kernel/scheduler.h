#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "task.h"

namespace tinyos {

// Round-Robin (priority-aware) scheduler with real preemption.
//
// Each task runs on its own thread that parks on a condition variable. The
// dispatcher resumes one task at a time, waits for it to yield/sleep/finish,
// then picks the next. The timer ISR sets a per-task preempt flag when the
// current task's slice is exhausted; the next yield() will park the task
// back to READY. sleep() parks the task to BLOCKED until enough ticks pass.
//
// Why this design: it gives true context-switch semantics (real local
// variables, real call stack, real timing) without depending on coroutines
// or platform-specific context APIs.
class Scheduler {
public:
    explicit Scheduler(int time_slice_ticks = 5);
    ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    int addTask(const std::string& name, Task::Body body, int priority = 0);

    struct TaskInfo {
        int id;
        std::string name;
        TaskState state;
        int priority;
    };
    std::vector<TaskInfo> listTasks() const;

    void start();
    void stop();

    bool isRunning() const { return running_.load(); }
    long currentTick() const { return tick_.load(); }

    // ISR-side hook: called from the timer interrupt handler.
    void onTimerTick();

    // Task-body-side hooks: called from inside Task::yield() / Task::sleep()
    // before parking.
    void markPreempted(Task& self);
    void markBlocked(Task& self, int ticks);

private:
    void dispatchLoop();
    void wakeSleepersLocked();    // promote BLOCKED -> READY when due
    Task* pickNextLocked();       // requires mu_ held

    mutable std::mutex mu_;
    std::condition_variable cv_;

    std::vector<std::unique_ptr<Task>> tasks_;
    std::deque<Task*> ready_queue_;
    std::atomic<Task*> current_{nullptr};
    int next_id_ = 1;

    int time_slice_ticks_;
    std::atomic<int> slice_used_{0};
    std::atomic<long> tick_{0};

    std::atomic<bool> running_{false};
    std::atomic<bool> shutdown_{false};
    std::thread worker_;
};

} // namespace tinyos
