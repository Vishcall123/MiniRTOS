#pragma once

#include "Task.hpp"
#include "StaticSizeMinHeap.hpp"
#include "config.hpp"

#include <cstddef>
#include <array>
#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>

using TaskID = std::size_t;
using Milliseconds = std::chrono::milliseconds;
using SchedulerTask = Task<EnableProfiling>;

enum class SchedulerError {
    NullFunction,
    InvalidArgument,
    SchedulerFull,
    TaskNotFound,
    ProfilingDisabled
};

class Scheduler {
public:
    [[nodiscard]] std::expected<TaskID, SchedulerError>
    addTask(TaskFunction function,
        Milliseconds period,
        Priority priority,
        MissedReleasePolicy policy = MissedReleasePolicy::Coalesce) noexcept;


    [[nodiscard]]
    std::expected<void, SchedulerError>
    removeTask(TaskID id) noexcept;

    void tick();

    void run(Milliseconds duration);

    [[nodiscard]]
    Milliseconds getCurrentTime() const noexcept;

    [[nodiscard]] std::expected<TaskStats, SchedulerError> getTaskStats(TaskID id);

    void advanceTo(Milliseconds time);

private:
    static constexpr std::size_t MAX_TASKS = 32;

    // Task registry
    std::array<std::optional<Task<EnableProfiling>>, MAX_TASKS> tasks{};

    // Delayed task heap
    MinHeap<ScheduledTask, MAX_TASKS> heap{};

    // Ready task bitmaps
    std::array<std::uint32_t, 32> ready{};
    std::uint32_t readyPriorities{0};

    Milliseconds currentTime{0};

    void advance(Milliseconds time);

    template<bool Profiling>
    void executeTask(Task<Profiling>& task);

    bool missedReleasePolicy(SchedulerTask& task);


};