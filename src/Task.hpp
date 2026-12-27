#pragma once

#include <cstdint>
#include<chrono>
#include <type_traits>
using Milliseconds = std::chrono::milliseconds;
using Microseconds = std::chrono::microseconds;

// function pointer
using TaskFunction = void(*)();

//priorities are 0 - 31, so 8 bits is plenty
using Priority = uint8_t;

using TaskID = std::size_t;

enum class Status : std::uint8_t {
    Running,
    Ready,
    Delayed,
    Blocked,
    Suspended,
    PendingDeletion
};

enum class MissedReleasePolicy : std::uint8_t {
    CatchUp,
    Skip,
    Coalesce
};

struct TaskStats {
    std::uint64_t executionCount{0};
    std::uint64_t deadlineMisses{0};
    std::uint64_t overruns{0};

    Microseconds totalExecutionTime{0};
    Microseconds maxExecutionTime{0};
    Microseconds maxStartLatency{0};
    Microseconds maxResponseTime{0};
    Microseconds maxTardiness{0};

    void updateStats(const Microseconds executionTime, const Milliseconds period) noexcept{
        totalExecutionTime += executionTime;
        maxExecutionTime = std::max(maxExecutionTime, executionTime);
        executionCount++;

        if (executionTime > period) {
            overruns++;
        }
    }

    [[nodiscard]]
    Microseconds averageExecutionTime() const noexcept {
        if (executionCount == 0) {
            return Microseconds{0};
        }

        return totalExecutionTime /
            static_cast<Microseconds::rep>(executionCount);
    }
};

struct Empty{};

template <bool ProfilingSwitch>
struct Task {
    TaskFunction function;
    Milliseconds period;
    Milliseconds nextExecution;
    Priority priority;
    Status status{Status::Delayed};
    [[no_unique_address]] 
    std::conditional_t<ProfilingSwitch, TaskStats, Empty> statistics;

    MissedReleasePolicy policy{MissedReleasePolicy::Coalesce};

    [[nodiscard]] bool remove() {
        status = Status::PendingDeletion;
    }
};

struct ScheduledTask {
    TaskID id;
    Milliseconds nextExecution;

    bool operator<(const ScheduledTask& other) const noexcept {
        return nextExecution < other.nextExecution;
    }
};



