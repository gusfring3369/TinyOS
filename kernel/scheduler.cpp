#include "scheduler.h"

#include <algorithm>
#include <chrono>

#include "logger.h"

namespace tinyos {

Scheduler::Scheduler(int time_slice_ticks)
    : time_slice_ticks_(time_slice_ticks) {}

Scheduler::~Scheduler() {
    stop();
    // Tear down task threads explicitly while we still hold ownership.
    std::lock_guard<std::mutex> lk(mu_);
    for (auto& t : tasks_) {
        t->killAndJoin();
    }
}

int Scheduler::addTask(const std::string& name, Task::Body body, int priority) {
    int id;
    Task* raw;
    {
        std::lock_guard<std::mutex> lk(mu_);
        id = next_id_++;
        auto task = std::make_unique<Task>(id, name, priority, std::move(body));
        raw = task.get();
        raw->bindScheduler(this);
        raw->setState(TaskState::READY);
        tasks_.push_back(std::move(task));
        ready_queue_.push_back(raw);
    }
    raw->start();   // spawn worker thread (it parks until first dispatch)
    LOG_INFO("SCHED") << "added task " << id << " '" << name << "' priority=" << priority;
    cv_.notify_all();
    return id;
}

std::vector<Scheduler::TaskInfo> Scheduler::listTasks() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<TaskInfo> out;
    out.reserve(tasks_.size());
    for (const auto& t : tasks_) {
        out.push_back({t->id(), t->name(), t->state(), t->priority()});
    }
    return out;
}

void Scheduler::start() {
    if (running_.exchange(true)) return;
    shutdown_.store(false);
    LOG_INFO("SCHED") << "scheduler starting (time_slice=" << time_slice_ticks_ << " ticks)";
    worker_ = std::thread([this] { dispatchLoop(); });
}

void Scheduler::stop() {
    if (!running_.exchange(false)) return;
    shutdown_.store(true);
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
    LOG_INFO("SCHED") << "scheduler stopped";
}

void Scheduler::onTimerTick() {
    long t = ++tick_;
    Task* cur = current_.load();
    int used = 0;
    if (cur != nullptr) {
        used = ++slice_used_;
        if (used >= time_slice_ticks_) {
            cur->requestPreempt();
        }
    }
    cv_.notify_all();
    LOG_DEBUG("TIMER") << "tick=" << t << " slice_used=" << used;
}

void Scheduler::markPreempted(Task& self) {
    std::lock_guard<std::mutex> lk(mu_);
    if (self.state() == TaskState::RUNNING) {
        self.setState(TaskState::READY);
        ready_queue_.push_back(&self);
        LOG_INFO("SCHED") << "preempt task " << self.id() << " '" << self.name()
                          << "' (slice expired)";
    }
}

void Scheduler::markBlocked(Task& self, int ticks) {
    long wake_at;
    {
        std::lock_guard<std::mutex> lk(mu_);
        wake_at = tick_.load() + ticks;
        self.setWakeAtTick(wake_at);
        self.setState(TaskState::BLOCKED);
    }
    LOG_INFO("SCHED") << "task " << self.id() << " '" << self.name()
                      << "' sleeping for " << ticks << " ticks (wake_at=" << wake_at << ")";
}

void Scheduler::wakeSleepersLocked() {
    long now = tick_.load();
    for (auto& t : tasks_) {
        if (t->state() == TaskState::BLOCKED && t->wakeAtTick() != 0 && now >= t->wakeAtTick()) {
            t->setState(TaskState::READY);
            t->setWakeAtTick(0);
            ready_queue_.push_back(t.get());
            LOG_INFO("SCHED") << "task " << t->id() << " '" << t->name() << "' woke up";
        }
    }
}

Task* Scheduler::pickNextLocked() {
    wakeSleepersLocked();
    if (ready_queue_.empty()) return nullptr;

    // Highest priority first; FIFO within a priority class.
    auto best_it = ready_queue_.begin();
    for (auto it = ready_queue_.begin(); it != ready_queue_.end(); ++it) {
        if ((*it)->priority() > (*best_it)->priority()) best_it = it;
    }
    Task* next = *best_it;
    ready_queue_.erase(best_it);
    return next;
}

void Scheduler::dispatchLoop() {
    while (!shutdown_.load()) {
        Task* next = nullptr;
        {
            std::unique_lock<std::mutex> lk(mu_);
            cv_.wait_for(lk, std::chrono::milliseconds(50), [this] {
                if (shutdown_.load()) return true;
                if (!ready_queue_.empty()) return true;
                long now = tick_.load();
                for (auto& t : tasks_) {
                    if (t->state() == TaskState::BLOCKED && now >= t->wakeAtTick()) return true;
                }
                return false;
            });
            if (shutdown_.load()) break;
            next = pickNextLocked();
            if (!next) continue;
            next->setState(TaskState::RUNNING);
            current_.store(next);
            slice_used_.store(0);
            next->clearPreempt();
        }

        LOG_INFO("SCHED") << "dispatch task " << next->id() << " '" << next->name() << "'";

        // Hand the CPU to the task. resumeAndWait() returns when the task
        // calls yield() or sleep() (which park it) or when it finishes.
        next->resumeAndWait();

        {
            std::lock_guard<std::mutex> lk(mu_);
            current_.store(nullptr);
            if (next->finished()) {
                next->setState(TaskState::TERMINATED);
                LOG_INFO("SCHED") << "task " << next->id() << " '" << next->name()
                                  << "' completed";
            } else if (next->state() == TaskState::RUNNING) {
                // Task parked but neither yield-reschedule nor sleep ran the
                // bookkeeping (shouldn't happen in normal flow). Be safe:
                // treat as a voluntary yield.
                next->setState(TaskState::READY);
                ready_queue_.push_back(next);
            }
        }
    }
}

} // namespace tinyos
