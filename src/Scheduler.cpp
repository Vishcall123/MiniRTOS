#include "Scheduler.hpp"
#include "config.hpp"
#include <bit>
#include <thread>

using SchedulerTask = Task<EnableProfiling>;

[[nodiscard]] std::expected<TaskID, SchedulerError>
Scheduler::addTask(TaskFunction function, Milliseconds period, Priority priority, MissedReleasePolicy policy) noexcept {
    if (function == nullptr) {
        return std::unexpected(SchedulerError::NullFunction);
    }
    if (period.count() <= 0 || priority > 31) {
        return std::unexpected(SchedulerError::InvalidArgument);
    }

    //find a location in the task array to place our new task
    for (size_t i = 0; i < tasks.size(); i++) {
        if (!tasks[i]) {
            const auto nextExecution = currentTime + period;
            // empty location for value
            tasks[i] = SchedulerTask(function, period, nextExecution, priority, policy);

            if (!heap.push(ScheduledTask(i, nextExecution))) {
                tasks[i].reset();
                return std::unexpected(SchedulerError::SchedulerFull);
            }

            return i;
        }
    }

    // full!
    return std::unexpected(SchedulerError::SchedulerFull);
}

[[nodiscard]] std::expected<void, SchedulerError>
Scheduler::removeTask(TaskID id) noexcept {
    if (id >= tasks.size() || !tasks[id]) {
        return std::unexpected(SchedulerError::TaskNotFound);
    }

    if (tasks[id]->status == Status::Running) {
        tasks[id]->status = Status::PendingDeletion;
        return {};
    }

    if (tasks[id]->status == Status::PendingDeletion) {
        return std::unexpected(SchedulerError::TaskNotFound);
    }

    const Priority prio = tasks[id]->priority;
    (void) heap.remove(id); // if the task is READY (aka not running or deleted) then we must remove from the heap

    ready[prio] &= ~(1u << id);

    if (!ready[prio]) {
        readyPriorities &= ~(1u << prio);
    }

    tasks[id].reset();

    return {};
}

void Scheduler::run(Milliseconds duration) {
    using Clock = std::chrono::steady_clock;

    const auto start = Clock::now();
    const auto initialTime = currentTime;

    while (currentTime < initialTime + duration) {
        const auto nextTick = start + (currentTime - initialTime) + Milliseconds{1};

        std::this_thread::sleep_until(nextTick);

        const auto elapsed = std::chrono::duration_cast<Milliseconds>(
            Clock::now() - start
        );

        advance(initialTime + elapsed);
    }
}

[[nodiscard]]
Milliseconds Scheduler::getCurrentTime() const noexcept {
    return currentTime;
}

std::expected<TaskStats, SchedulerError>
Scheduler::getTaskStats(TaskID id) {
    if (id >= tasks.size() || !tasks[id]) {
        return std::unexpected(SchedulerError::ProfilingDisabled);
    }

    if constexpr (EnableProfiling) {
        return tasks[id]->statistics;
    } else {
        return std::unexpected(SchedulerError::NullFunction);
    }
}

void Scheduler::advance(Milliseconds time) {
    currentTime = time;

    while (auto result = heap.top()) {
        if (result->nextExecution > currentTime) {
            break;
        }
        // add to the scheduler
        auto scheduledItem = heap.pop();
        const TaskID id = scheduledItem->id;

        if (!tasks[id] ||
            tasks[id]->nextExecution != scheduledItem->nextExecution) {
            continue;
        }

        if (!missedReleasePolicy(*tasks[id])) {
            (*tasks[id]).status = Status::Delayed;

            heap.push(ScheduledTask(id, (*tasks[id]).nextExecution));

            continue;
        }

        tasks[id]->status = Status::Ready;

        ready[tasks[id]->priority] |= (1u << scheduledItem->id);

        readyPriorities |= (1u << tasks[id]->priority);
    }

    while (readyPriorities != 0) {
        // highest priority that is on will be closest to the right
        const uint8_t highestPriority = 31 - std::countl_zero(readyPriorities);
        // from this priority, we go into the ready list of priorities and find the ready tasks
        readyPriorities &= ~(1u << highestPriority);
        while (ready[highestPriority] != 0) {
            const uint8_t id = std::countr_zero(ready[highestPriority]);
            ready[highestPriority] &= ~(1u << id);

            auto& task = *tasks[id];
            
            task.status = Status::Running;

            executeTask(task);

            // if the task deleted itself, then we delete and move on. else, we record in statistics.
            if (task.status == Status::PendingDeletion) {
                tasks[id].reset();
                continue;
            }

            task.nextExecution += task.period;
            task.status = Status::Delayed;
            
            heap.push(ScheduledTask(id, task.nextExecution));
        }
    }
}

void Scheduler::tick() {
    advance(currentTime + Milliseconds{1});
}

template<bool Profiling>
void Scheduler::executeTask(Task<Profiling>& task){
    if constexpr (Profiling) {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();

        task.function();

        const auto finish = Clock::now();

        const auto elapsed =
            std::chrono::duration_cast<Microseconds>(
                finish - start
            );

        task.statistics.updateStats(elapsed, task.period);
    } else {
        task.function();
    }
}

bool Scheduler::missedReleasePolicy(SchedulerTask& task) {
    const auto amountMissed = (currentTime - task.nextExecution) / task.period;

    switch (task.policy) {
        case MissedReleasePolicy::CatchUp:
            // Execute every outstanding release - remains unimplemented.
            return false;

        case MissedReleasePolicy::Skip:
            // Calculate the next execution as normal

            task.nextExecution += task.period * amountMissed;

            if (task.nextExecution < currentTime) { 
                // task is not due to execute
                task.nextExecution += task.period;
                return false;
            }
            
            return true;

        case MissedReleasePolicy::Coalesce:
            // Combine outstanding releases into one execution

            task.nextExecution += task.period * amountMissed;

            return true;
    }

    return false;
}


// TESTING ONLY

void Scheduler::advanceTo(Milliseconds time) {
    advance(time);
}