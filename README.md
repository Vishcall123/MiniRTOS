# MiniRTOS

MiniRTOS is a cooperative scheduler for periodic tasks written in C++23. It supports **32 tasks and 32 priority levels** with fixed-size storage. 

MiniRTOS answers two questions with regards to development of scheduling systems for embedded work: when should tasks run, and, if many tasks are due to run, in what order should they dispatch? A minheap + bit manipulation solution was chosen to answer both of these questions.

## Example

Suppose we have a sensor that takes a reading every 2 ms and a telemetry task that transmits the latest reading every 3 ms. At 6 ms, both are due. Giving the sensor higher priority ensures that telemetry gets the newest reading.

```cpp
#include "Scheduler.hpp"
#include <chrono>
#include <iostream>

using namespace std::chrono_literals;

void sample()   { std::cout << 'S'; }
void transmit() { std::cout << 'T'; }

int main() {
    Scheduler scheduler;
    auto sensor = scheduler.addTask(sample, 2ms, 10);
    auto telemetry = scheduler.addTask(transmit, 3ms, 2);
    if (!sensor || !telemetry) return 1;

    for (int i = 0; i < 6; ++i) {
        scheduler.tick();
    }
    std::cout << '\n';
}
```

Each call to `tick()` advances logical time by 1 ms. A task first runs one period after registration.

| Time | Callbacks | Output so far |
| --- | --- | --- |
| 1 ms | None | — |
| 2 ms | Sample | S |
| 3 ms | Transmit | ST |
| 4 ms | Sample | STS |
| 5 ms | None | STS |
| 6 ms | Sample, then transmit | STSST |

To experiment with wall-clock pacing, replace the loop with `scheduler.run(6ms);`. This uses `std::chrono::steady_clock` and `sleep_until`. Host scheduling and callback duration can delay execution.

## How scheduling works

1. **Register.** The scheduler stores the callback, period, priority, and next release time in the first available task slot. Registration returns a task ID or an error through `std::expected`.

2. **Release.** The scheduler checks the earliest release in the min-heap. It moves every due task into the ready set before selecting a callback.

3. **Dispatch.** A 32-bit mask records which priorities have ready tasks. Each priority has its own 32-bit mask of task IDs. The scheduler selects the highest priority (31 first), then the lowest task ID at that priority.

4. **Reschedule.** After the callback returns, the scheduler advances its next release by one period and puts it back in the heap. A callback that cancels itself is removed instead.

The scheduler is **cooperative**. Each callback runs to completion on the calling thread. A long callback can delay every other task, including a higher-priority task that becomes due while it runs. Keep callbacks short and avoid blocking I/O when timing matters.

### Storage and cancellation

The task table, heap, and ready masks use fixed-size arrays. The scheduler needs no dynamic allocation for these structures. Callbacks control their own memory use.

The heap tracks each task's position by ID. Cancelling a delayed task takes O(log n) time, including restoring heap order. Cancelling a ready task clears its bit. A running task can request its own removal, and the scheduler keeps its slot alive until the callback returns safely.

Task IDs are reusable array indices. Discard an ID after removal because a later registration can reuse it. The backing array is purposefully made up of `std::optional` types such that removal is lazy and occurs quickly.

## Build and test

The development setup uses Windows, MSYS2 UCRT64, GCC 15.2, CMake, Ninja, and GoogleTest. Use a C++23 toolchain with `std::expected` support and make sure CMake can find GoogleTest.

From the repository root, run the following commands in PowerShell.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The build compiles the test executable. CTest runs the registered tests. To run the GoogleTest executable directly on Windows, use `.\build\SchedulerTests.exe`.

The tests can drive the scheduler one tick at a time and check the exact callback sequence without waiting for real time to pass.

## Timing and next steps

MiniRTOS currently focuses on single-threaded scheduling. It provides no preemption or hard real-time guarantees. The current paced loop processes one logical tick per iteration, even when the host wakes up late.

Work in progress includes:

- Verify callback execution counts, elapsed times, and overruns with profiling enabled, and test builds with profiling disabled.
- Measure start latency and deadline misses separately from callback duration.
- Define and test how periodic tasks handle missed releases when time jumps forward.