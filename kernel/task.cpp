#include "task.h"

#include <exception>

#include "logger.h"
#include "scheduler.h"

namespace tinyos {

namespace {
// Internal sentinel used to unwind a task's stack during shutdown. Caught
// silently in threadMain() so it never appears in user-visible logs.
struct TaskKilled {};
} // namespace

const char* taskStateName(TaskState s) {
    switch (s) {
        case TaskState::NEW:        return "NEW";
        case TaskState::READY:      return "READY";
        case TaskState::RUNNING:    return "RUNNING";
        case TaskState::BLOCKED:    return "BLOCKED";
        case TaskState::TERMINATED: return "TERMINATED";
    }
    return "?";
}

Task::Task(int id, std::string name, int priority, Body body)
    : id_(id), name_(std::move(name)), priority_(priority), body_(std::move(body)) {}

Task::~Task() {
    killAndJoin();
}

void Task::start() {
    if (started_) return;
    started_ = true;
    thread_ = std::thread([this] { threadMain(); });
}

void Task::threadMain() {
    // Initial park: wait until the scheduler resumes us for the first time.
    {
        std::unique_lock<std::mutex> lk(mu_);
        cv_.wait(lk, [this] { return may_run_ || kill_.load(); });
    }
    if (kill_.load()) {
        finished_.store(true);
        std::lock_guard<std::mutex> lk(mu_);
        parked_ = true;
        cv_.notify_all();
        return;
    }

    try {
        body_(*this);
    } catch (const TaskKilled&) {
        // Normal shutdown path; not an error.
    } catch (const std::exception& e) {
        LOG_ERROR("TASK") << name_ << "#" << id_ << " threw: " << e.what();
    } catch (...) {
        LOG_ERROR("TASK") << name_ << "#" << id_ << " threw unknown exception";
    }

    {
        std::lock_guard<std::mutex> lk(mu_);
        finished_.store(true);
        parked_ = true;
        may_run_ = false;
    }
    cv_.notify_all();
}

void Task::park() {
    std::unique_lock<std::mutex> lk(mu_);
    parked_ = true;
    may_run_ = false;
    cv_.notify_all();
    cv_.wait(lk, [this] { return may_run_ || kill_.load(); });
    if (kill_.load()) {
        // Inject termination by throwing out of the body. threadMain()'s
        // top-level catch turns this into a clean exit.
        throw TaskKilled{};
    }
    parked_ = false;
}

void Task::resumeAndWait() {
    {
        std::lock_guard<std::mutex> lk(mu_);
        parked_ = false;
        may_run_ = true;
    }
    cv_.notify_all();
    std::unique_lock<std::mutex> lk(mu_);
    cv_.wait(lk, [this] { return parked_ || finished_.load(); });
}

void Task::killAndJoin() {
    if (!started_) {
        finished_.store(true);
        return;
    }
    kill_.store(true);
    {
        std::lock_guard<std::mutex> lk(mu_);
        may_run_ = true;          // unblock if parked waiting to run
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void Task::yield() {
    if (!preempt_.load()) return;          // slice not up; keep running
    preempt_.store(false);
    if (sched_) sched_->markPreempted(*this);
    park();                                 // returns when re-dispatched
}

void Task::sleep(int ticks) {
    if (sched_) sched_->markBlocked(*this, ticks);
    park();
}

} // namespace tinyos
