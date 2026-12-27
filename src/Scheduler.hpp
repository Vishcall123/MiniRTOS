#pragma once

#include "Task.hpp"
#include "StaticSizeMinHeap.hpp"
#include "config.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>

using TaskID = std::size_t;
using Milliseconds = std::chrono::milliseconds;

enum class SchedulerError {
    NullFunction,
    InvalidArgument,
    SchedulerFull,
    TaskNotFound
};

class Scheduler {
public:
    [[nodiscard]]
    std::expected<TaskID, SchedulerError>
    addTask(TaskFunction function,
            Milliseconds period,
            Priority priority) noexcept;

    [[nodiscard]]
    std::expected<void, SchedulerError>
    removeTask(TaskID id) noexcept;

    void tick();

    void run(Milliseconds duration);

    [[nodiscard]]
    Milliseconds getCurrentTime() const noexcept;

    template<bool Profiling>
    [[nodiscard]] std::expected<TaskStats, SchedulerError> getTaskStats(TaskID id);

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
};