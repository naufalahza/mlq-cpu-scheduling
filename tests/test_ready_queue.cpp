#include "mlq/pcb.hpp"
#include "mlq/ready_queue.hpp"

#include <gtest/gtest.h>

#include <format>
#include <ranges>
#include <sstream>
#include <vector>

using namespace mlq;

TEST(ProcessControlBlockTest, MetricsAndFormatting) {
    ProcessControlBlock pcb(101, "init_daemon", 2, 6, ProcessState::Ready);
    EXPECT_EQ(pcb.remaining_time, 6);
    EXPECT_FALSE(pcb.is_completed());
    EXPECT_FALSE(pcb.turnaround_time().has_value());
    EXPECT_FALSE(pcb.waiting_time().has_value());
    EXPECT_FALSE(pcb.response_time().has_value());

    pcb.start_time = 4;
    pcb.completion_time = 12;
    pcb.remaining_time = 0;
    pcb.state = ProcessState::Terminated;

    EXPECT_TRUE(pcb.is_completed());
    EXPECT_EQ(pcb.response_time(), 2);
    EXPECT_EQ(pcb.turnaround_time(), 10);
    EXPECT_EQ(pcb.waiting_time(), 4);

    EXPECT_EQ(std::format("{:s}", pcb), "init_daemon");
    EXPECT_EQ(std::format("{}", pcb), "init_daemon (PID: 101, AT: 2, BT: 6, State: Terminated)");
    EXPECT_EQ(std::format("{:v}", pcb), "init_daemon [PID=101, AT=2, BT=6, Rem=0, State=Terminated]");
}

TEST(ReadyQueueTest, FifoEnqueueDequeueAndPeek) {
    ReadyQueue queue;
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0u);
    EXPECT_EQ(queue.front(), nullptr);
    EXPECT_EQ(queue.back(), nullptr);
    EXPECT_FALSE(queue.dequeue().has_value());

    queue.enqueue(ProcessControlBlock(1, "kernel_irq", 0, 3));
    queue.enqueue(ProcessControlBlock(2, "page_daemon", 1, 5));
    queue.enqueue(ProcessControlBlock(3, "io_worker", 2, 4));

    EXPECT_FALSE(queue.empty());
    EXPECT_EQ(queue.size(), 3u);
    ASSERT_NE(queue.front(), nullptr);
    ASSERT_NE(queue.back(), nullptr);
    EXPECT_EQ(queue.front()->pid, 1);
    EXPECT_EQ(queue.back()->pid, 3);

    auto p1 = queue.dequeue();
    ASSERT_TRUE(p1.has_value());
    EXPECT_EQ(p1->name, "kernel_irq");
    EXPECT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue.front()->pid, 2);

    auto p2 = queue.dequeue();
    ASSERT_TRUE(p2.has_value());
    EXPECT_EQ(p2->name, "page_daemon");

    auto p3 = queue.dequeue();
    ASSERT_TRUE(p3.has_value());
    EXPECT_EQ(p3->name, "io_worker");

    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.front(), nullptr);
    EXPECT_EQ(queue.back(), nullptr);
    EXPECT_FALSE(queue.dequeue().has_value());
}

TEST(ReadyQueueTest, RemoveHeadMiddleTailMaintainsTailPointer) {
    ReadyQueue queue;
    queue.enqueue(ProcessControlBlock(1, "p1", 0, 2));
    queue.enqueue(ProcessControlBlock(2, "p2", 0, 3));
    queue.enqueue(ProcessControlBlock(3, "p3", 0, 4));
    queue.enqueue(ProcessControlBlock(4, "p4", 0, 5));

    // Remove middle
    EXPECT_TRUE(queue.remove_process(2));
    EXPECT_EQ(queue.size(), 3u);
    EXPECT_EQ(queue.find_process(2), nullptr);
    EXPECT_EQ(queue.back()->pid, 4);

    // Remove tail
    EXPECT_TRUE(queue.remove_process("p4"));
    EXPECT_EQ(queue.size(), 2u);
    ASSERT_NE(queue.back(), nullptr);
    EXPECT_EQ(queue.back()->pid, 3);

    // Enqueue after tail removal must still append cleanly
    queue.enqueue(ProcessControlBlock(5, "p5", 1, 2));
    EXPECT_EQ(queue.back()->pid, 5);

    // Remove head
    EXPECT_TRUE(queue.remove_process(1));
    EXPECT_EQ(queue.front()->pid, 3);
    EXPECT_EQ(queue.size(), 2u);

    // Removing non-existent returns false
    EXPECT_FALSE(queue.remove_process(999));
    EXPECT_FALSE(queue.remove_process("ghost"));
}

TEST(ReadyQueueTest, FindAndDeepCopyMoveSemantics) {
    ReadyQueue original;
    original.enqueue(ProcessControlBlock(10, "editor", 0, 5));
    original.enqueue(ProcessControlBlock(11, "browser", 1, 8));

    auto* found = original.find_process("browser");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->pid, 11);
    EXPECT_TRUE(original.contains_pid(10));
    EXPECT_FALSE(original.contains_pid(99));

    // Deep copy must be independent
    ReadyQueue copy(original);
    EXPECT_EQ(copy.size(), 2u);
    copy.find_process(10)->name = "vim";
    EXPECT_EQ(original.find_process(10)->name, "editor");
    EXPECT_EQ(copy.find_process(10)->name, "vim");

    // Move semantics
    ReadyQueue moved(std::move(copy));
    EXPECT_EQ(moved.size(), 2u);
    EXPECT_TRUE(copy.empty());
    EXPECT_EQ(moved.front()->name, "vim");
}

TEST(ReadyQueueTest, ForwardRangeAndFormatting) {
    static_assert(std::forward_iterator<ReadyQueue::Iterator>);
    static_assert(std::forward_iterator<ReadyQueue::ConstIterator>);
    static_assert(std::ranges::forward_range<ReadyQueue>);

    ReadyQueue queue;
    queue.enqueue(ProcessControlBlock(1, "init_daemon", 0, 3));
    queue.enqueue(ProcessControlBlock(2, "kernel_irq", 1, 2));

    std::vector<int> pids;
    for (const auto& pcb : queue) {
        pids.push_back(pcb.pid);
    }
    EXPECT_EQ(pids, (std::vector<int>{1, 2}));

    EXPECT_EQ(std::format("{}", queue), "   -> init_daemon\n   -> kernel_irq");

    std::ostringstream oss;
    oss << queue;
    EXPECT_EQ(oss.str(), "   -> init_daemon\n   -> kernel_irq");

    queue.clear();
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(std::format("{}", queue), "");
}
