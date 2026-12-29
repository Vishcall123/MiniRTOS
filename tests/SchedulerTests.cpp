#include <gtest/gtest.h>

#include "Scheduler.hpp"
#include <array>
#include <chrono>
#include <string>

using namespace std::chrono_literals;

class SchedulerTest : public ::testing::Test {
protected:
    Scheduler scheduler;

    static inline std::string trace;
    static inline Scheduler* active;
    static inline TaskID target;
    static inline bool cancelled;

    void SetUp() override {
        trace.clear();
        active = &scheduler;
        target = 0;
        cancelled = false;
    }

    void TearDown() override {
        active = nullptr;
    }

    static void taskA() {
        trace += 'A';
    }

    static void taskB() {
        trace += 'B';
    }

    static void taskC() {
        trace += 'C';
    }

    static void cancelTask() {
        trace += 'X';
        cancelled = active->removeTask(target).has_value();
    }

    void advance(int ticks) {
        for (int i = 0; i < ticks; ++i) {
            scheduler.tick();
        }
    }
};

// TASK REGISTRATION TESTS
TEST_F(SchedulerTest, RegisterValid) {
    EXPECT_EQ(0, scheduler.addTask(taskA, 1ms, 0));
    EXPECT_EQ(1, scheduler.addTask(taskA, 1ms, 31));
}

TEST_F(SchedulerTest, NullTaskPointer) {
    auto result = scheduler.addTask(nullptr, 1ms, 0);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), SchedulerError::NullFunction);
}

TEST_F(SchedulerTest, RegisterZeroPeriod) {
    auto result = scheduler.addTask(taskA, 0ms, 0);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), SchedulerError::InvalidArgument);
}

TEST_F(SchedulerTest, RegisterNegativePeriod) {
    auto result = scheduler.addTask(taskA, -1ms, 0);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), SchedulerError::InvalidArgument);
}

TEST_F(SchedulerTest, RegisterInvalidPriority) {
    auto result = scheduler.addTask(taskA, 1ms, 32);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), SchedulerError::InvalidArgument);
}

TEST_F(SchedulerTest, OverflowTasks) {
    for (int i = 0; i < 32; i++) {
        EXPECT_EQ(i, scheduler.addTask(taskA, 1ms, 0));
    }

    EXPECT_FALSE(scheduler.addTask(taskA, 1ms, 0).has_value());
}

TEST_F(SchedulerTest, FailedRegistrationPreservesCapacity) {
    ASSERT_FALSE(scheduler.addTask(nullptr, 1ms, 0));
    ASSERT_FALSE(scheduler.addTask(taskA, 0ms, 0));
    ASSERT_FALSE(scheduler.addTask(taskA, 1ms, 32));

    // All 32 slots should still be available
    for (std::size_t i = 0; i < 32; ++i) {
        auto result = scheduler.addTask(taskA, 1ms, 0);

        ASSERT_TRUE(result);
        EXPECT_EQ(*result, i);
    }

    auto overflow = scheduler.addTask(taskA, 1ms, 0);

    ASSERT_FALSE(overflow);
    EXPECT_EQ(overflow.error(), SchedulerError::SchedulerFull);
}

TEST_F(SchedulerTest, UniquePriorityTasks) {
    for (int i = 0; i < 32; i++) {
        EXPECT_EQ(i, scheduler.addTask(taskA, 1ms, i));
    }
}

TEST_F(SchedulerTest, RegisterDuplicateCallbacks) {
    auto first = scheduler.addTask(taskA, 1ms, 0);
    auto second = scheduler.addTask(taskA, 1ms, 0);

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    EXPECT_NE(*first, *second);

    advance(1);

    EXPECT_EQ(trace, "AA");
}

// TASK REMOVAL
TEST_F(SchedulerTest, RemoveValid) {
    auto first = scheduler.addTask(taskA, 1ms, 0);
    ASSERT_TRUE(first);

    EXPECT_TRUE(scheduler.removeTask(*first));

    advance(10);

    EXPECT_TRUE(trace.empty());
}

TEST_F(SchedulerTest, RemoveNonExistent) {
    EXPECT_FALSE(scheduler.removeTask(0));

    advance(10);

    EXPECT_TRUE(trace.empty());
}

TEST_F(SchedulerTest, RemoveOOB) {
    EXPECT_EQ(SchedulerError::TaskNotFound,scheduler.removeTask(33).error());

    advance(10);

    EXPECT_TRUE(trace.empty());
}

TEST_F(SchedulerTest, RemoveTwice) {
    auto first = scheduler.addTask(taskA, 1ms, 0);
    ASSERT_TRUE(first);
    EXPECT_TRUE(scheduler.removeTask(*first));
    EXPECT_EQ(SchedulerError::TaskNotFound, scheduler.removeTask(*first).error());
}


TEST_F(SchedulerTest, RemoveBeforeExecute) {
    auto first = scheduler.addTask(taskA, 5ms, 0);
    ASSERT_TRUE(first);
    EXPECT_TRUE(scheduler.removeTask(*first));

    advance(25);

    EXPECT_TRUE(trace.empty());
}

TEST_F(SchedulerTest, RemoveAfterExecute) {
    auto first = scheduler.addTask(taskA, 5ms, 0);
    ASSERT_TRUE(first);

    advance(15);
    EXPECT_TRUE(scheduler.removeTask(*first));
    advance(15);

    EXPECT_EQ("AAA",trace);
}


// testing missed releases

TEST_F(SchedulerTest, CoalesceOnTime) {
    auto first = scheduler.addTask(taskA, 5ms, 0, MissedReleasePolicy::Coalesce);
    ASSERT_TRUE(first);

    scheduler.advanceTo(Milliseconds{5});

    EXPECT_EQ("A",trace);

}

TEST_F(SchedulerTest, CoalesceLate) {
    auto first = scheduler.addTask(taskA, 5ms, 0, MissedReleasePolicy::Coalesce);
    ASSERT_TRUE(first);

    scheduler.advanceTo(Milliseconds{23});

    EXPECT_EQ("A",trace);
}

TEST_F(SchedulerTest, ColaesceOnTime) {
    auto first = scheduler.addTask(taskA, 5ms, 0, MissedReleasePolicy::Coalesce);
    ASSERT_TRUE(first);

    scheduler.advanceTo(Milliseconds{20});

    EXPECT_EQ("A",trace);
}

TEST_F(SchedulerTest, SkipOnTime) {
    auto first = scheduler.addTask(taskA, 5ms, 0, MissedReleasePolicy::Skip);
    ASSERT_TRUE(first);

    scheduler.advanceTo(Milliseconds{5});

    EXPECT_EQ("A",trace);
}

TEST_F(SchedulerTest, Skiplate) {
    auto first = scheduler.addTask(taskA, 5ms, 0, MissedReleasePolicy::Skip);
    ASSERT_TRUE(first);

    scheduler.advanceTo(Milliseconds{23});

    EXPECT_EQ("",trace);
}

TEST_F(SchedulerTest, SkipExactMultiple) {
    auto first = scheduler.addTask(taskA, 5ms, 0, MissedReleasePolicy::Skip);
    ASSERT_TRUE(first);

    scheduler.advanceTo(Milliseconds{25});

    EXPECT_EQ("A",trace);
}
