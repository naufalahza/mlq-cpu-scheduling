#include "mlq/multi_level_queue.hpp"

#include <gtest/gtest.h>

#include <format>
#include <ranges>
#include <sstream>
#include <vector>

using namespace mlq;

namespace {

MultiLevelQueue make_sample_mlq() {
    MultiLevelQueue mlq_data;
    EXPECT_TRUE(mlq_data.add_queue_level(3, "Batch Process", SchedulingPolicy::FCFS).has_value());
    EXPECT_TRUE(mlq_data.add_queue_level(1, "System Process", SchedulingPolicy::RoundRobin, 2).has_value());
    EXPECT_TRUE(mlq_data.add_queue_level(2, "Interactive Process", SchedulingPolicy::RoundRobin, 4).has_value());

    EXPECT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(101, "init_daemon", 0, 4)).has_value());
    EXPECT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(102, "kernel_irq", 1, 3)).has_value());
    EXPECT_TRUE(mlq_data.enqueue_process("Interactive Process", ProcessControlBlock(201, "text_editor", 1, 6)).has_value());
    EXPECT_TRUE(mlq_data.enqueue_process("Interactive Process", ProcessControlBlock(202, "web_browser", 2, 5)).has_value());
    EXPECT_TRUE(mlq_data.enqueue_process(3, ProcessControlBlock(301, "log_archiver", 0, 8)).has_value());
    return mlq_data;
}

}  // namespace

TEST(MultiLevelQueueTest, ParentInsertSortedAndValidation) {
    MultiLevelQueue mlq_data;
    EXPECT_TRUE(mlq_data.empty());

    // Invalid inputs
    EXPECT_EQ(mlq_data.add_queue_level(0, "Invalid", SchedulingPolicy::FCFS).error(), MlqError::InvalidPriority);
    EXPECT_EQ(mlq_data.add_queue_level(1, "", SchedulingPolicy::FCFS).error(), MlqError::InvalidLevelName);
    EXPECT_EQ(mlq_data.add_queue_level(1, "Sys", SchedulingPolicy::RoundRobin).error(), MlqError::InvalidQuantum);
    EXPECT_EQ(mlq_data.add_queue_level(1, "Sys", SchedulingPolicy::RoundRobin, 0).error(), MlqError::InvalidQuantum);

    // Insert out of order -> must stay sorted by priority
    ASSERT_TRUE(mlq_data.add_queue_level(3, "Batch Process", SchedulingPolicy::FCFS).has_value());
    ASSERT_TRUE(mlq_data.add_queue_level(1, "System Process", SchedulingPolicy::RoundRobin, 2).has_value());
    ASSERT_TRUE(mlq_data.add_queue_level(2, "Interactive Process", SchedulingPolicy::SJF).has_value());

    // Duplicates rejected
    EXPECT_EQ(mlq_data.add_queue_level(1, "Other", SchedulingPolicy::FCFS).error(), MlqError::DuplicatePriority);
    EXPECT_EQ(mlq_data.add_queue_level(4, "Batch Process", SchedulingPolicy::FCFS).error(),
              MlqError::DuplicateLevelName);

    std::vector<int> priorities;
    for (const auto& level : mlq_data) {
        priorities.push_back(level.priority);
    }
    EXPECT_EQ(priorities, (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(mlq_data.level_count(), 3u);
}

TEST(MultiLevelQueueTest, ParentSearchAndCascadeDelete) {
    auto mlq_data = make_sample_mlq();
    EXPECT_EQ(mlq_data.total_process_count(), 5u);

    const auto* sys = mlq_data.find_queue_level(1);
    ASSERT_NE(sys, nullptr);
    EXPECT_EQ(sys->name, "System Process");
    EXPECT_EQ(mlq_data.find_queue_level("Interactive Process")->priority, 2);
    EXPECT_EQ(mlq_data.find_queue_level(99), nullptr);

    // Delete parent by priority -> cascades to its child processes
    ASSERT_TRUE(mlq_data.remove_queue_level(1).has_value());
    EXPECT_EQ(mlq_data.level_count(), 2u);
    EXPECT_EQ(mlq_data.total_process_count(), 3u);
    EXPECT_EQ(mlq_data.find_queue_level(1), nullptr);
    EXPECT_FALSE(mlq_data.locate_process(101).has_value());

    // Delete parent by name
    ASSERT_TRUE(mlq_data.remove_queue_level("Batch Process").has_value());
    EXPECT_EQ(mlq_data.level_count(), 1u);
    EXPECT_EQ(mlq_data.total_process_count(), 2u);

    // Deleting non-existent parent returns LevelNotFound
    EXPECT_EQ(mlq_data.remove_queue_level("Ghost").error(), MlqError::LevelNotFound);
}

TEST(MultiLevelQueueTest, ChildEnqueueDequeueTerminateAndValidation) {
    auto mlq_data = make_sample_mlq();

    // Validation errors
    EXPECT_EQ(mlq_data.enqueue_process(99, ProcessControlBlock(500, "x", 0, 2)).error(), MlqError::LevelNotFound);
    EXPECT_EQ(mlq_data.enqueue_process(1, ProcessControlBlock(101, "dup", 0, 2)).error(),
              MlqError::DuplicateProcessId);
    EXPECT_EQ(mlq_data.enqueue_process(1, ProcessControlBlock(0, "bad_pid", 0, 2)).error(),
              MlqError::InvalidProcessId);
    EXPECT_EQ(mlq_data.enqueue_process(1, ProcessControlBlock(501, "", 0, 2)).error(),
              MlqError::InvalidProcessName);
    EXPECT_EQ(mlq_data.enqueue_process(1, ProcessControlBlock(502, "neg_at", -1, 2)).error(),
              MlqError::InvalidArrivalTime);
    EXPECT_EQ(mlq_data.enqueue_process(1, ProcessControlBlock(503, "zero_bt", 0, 0)).error(),
              MlqError::InvalidBurstTime);

    // FIFO dequeue from System Process
    auto first = mlq_data.dequeue_process(1);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->name, "init_daemon");

    auto second = mlq_data.dequeue_process("System Process");
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->name, "kernel_irq");

    EXPECT_EQ(mlq_data.dequeue_process(1).error(), MlqError::QueueEmpty);

    // Terminate specific child from Interactive Process
    auto terminated = mlq_data.terminate_process("Interactive Process", "web_browser");
    ASSERT_TRUE(terminated.has_value());
    EXPECT_EQ(terminated->pid, 202);
    EXPECT_EQ(terminated->state, ProcessState::Terminated);

    EXPECT_EQ(mlq_data.terminate_process(2, 202).error(), MlqError::ProcessNotFound);
    EXPECT_EQ(mlq_data.terminate_process(99, 201).error(), MlqError::LevelNotFound);
}

TEST(MultiLevelQueueTest, FindChildInLevelAndGlobalLocate) {
    auto mlq_data = make_sample_mlq();

    // Local search (within specific parent)
    const auto* local_hit = mlq_data.find_process_in_level(2, "text_editor");
    ASSERT_NE(local_hit, nullptr);
    EXPECT_EQ(local_hit->pid, 201);
    EXPECT_EQ(mlq_data.find_process_in_level(1, "text_editor"), nullptr);
    EXPECT_NE(mlq_data.find_process_in_level("Batch Process", 301), nullptr);

    // Global search (across entire MLQ)
    const auto loc_by_pid = mlq_data.locate_process(301);
    ASSERT_TRUE(loc_by_pid.has_value());
    EXPECT_EQ(loc_by_pid->level_priority, 3);
    EXPECT_EQ(loc_by_pid->level_name, "Batch Process");
    EXPECT_EQ(loc_by_pid->pcb->name, "log_archiver");

    const auto loc_by_name = mlq_data.locate_process("kernel_irq");
    ASSERT_TRUE(loc_by_name.has_value());
    EXPECT_EQ(loc_by_name->level_priority, 1);
    EXPECT_EQ(loc_by_name->pcb->pid, 102);

    EXPECT_FALSE(mlq_data.locate_process(999).has_value());
    EXPECT_FALSE(mlq_data.locate_process("missing").has_value());
}

TEST(MultiLevelQueueTest, DeepCopyAndFormattingMatchesSpec) {
    static_assert(std::ranges::forward_range<MultiLevelQueue>);

    MultiLevelQueue mlq_data;
    ASSERT_TRUE(mlq_data.add_queue_level(1, "System Process", SchedulingPolicy::RoundRobin, 2).has_value());
    ASSERT_TRUE(mlq_data.add_queue_level(2, "Interactive Process", SchedulingPolicy::RoundRobin, 4).has_value());
    ASSERT_TRUE(mlq_data.add_queue_level(3, "Batch Process", SchedulingPolicy::FCFS).has_value());
    ASSERT_TRUE(mlq_data.add_queue_level(4, "Background Process", SchedulingPolicy::SJF).has_value());

    ASSERT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(1, "init_daemon", 0, 4)).has_value());
    ASSERT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(2, "kernel_irq", 1, 2)).has_value());
    ASSERT_TRUE(mlq_data.enqueue_process(2, ProcessControlBlock(3, "text_editor", 1, 5)).has_value());
    // Level 3 ("Batch Process") intentionally left empty to match spec example
    ASSERT_TRUE(mlq_data.enqueue_process(4, ProcessControlBlock(4, "disk_indexer", 3, 7)).has_value());

    const std::string expected =
        "Process Queue:\n"
        "\n"
        "1. System Process:\n"
        "   -> init_daemon\n"
        "   -> kernel_irq\n"
        "2. Interactive Process:\n"
        "   -> text_editor\n"
        "3. Batch Process:\n"
        "4. Background Process:\n"
        "   -> disk_indexer";

    EXPECT_EQ(std::format("{}", mlq_data), expected);

    std::ostringstream oss;
    oss << mlq_data;
    EXPECT_EQ(oss.str(), expected);

    // Deep copy independence
    MultiLevelQueue copy = mlq_data;
    ASSERT_TRUE(copy.terminate_process(1, 1).has_value());
    EXPECT_EQ(copy.total_process_count(), 3u);
    EXPECT_EQ(mlq_data.total_process_count(), 4u);
}
