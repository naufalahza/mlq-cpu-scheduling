#include "mlq/json_serializer.hpp"
#include "mlq/mlq_scheduler.hpp"
#include "mlq/multi_level_queue.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

using namespace mlq;

namespace {

MultiLevelQueue build_verified_scenario() {
    MultiLevelQueue mlq_data;
    EXPECT_TRUE(mlq_data.add_queue_level(1, "System Process", SchedulingPolicy::RoundRobin, 2).has_value());
    EXPECT_TRUE(mlq_data.add_queue_level(2, "Interactive Process", SchedulingPolicy::FCFS).has_value());

    EXPECT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(1, "P1", 0, 4)).has_value());
    EXPECT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(2, "P2", 1, 3)).has_value());
    EXPECT_TRUE(mlq_data.enqueue_process(2, ProcessControlBlock(3, "P3", 0, 3)).has_value());
    return mlq_data;
}

}  // namespace

TEST(MLQSchedulerTest, FixedPriorityWithRoundRobinAndFcfsMetricsExact) {
    const auto mlq_data = build_verified_scenario();
    const auto result = MLQScheduler::simulate(mlq_data);

    // Original MLQ must remain untouched
    EXPECT_EQ(mlq_data.total_process_count(), 3u);

    // Expected Gantt: P1[0-2], P2[2-4], P1[4-6], P2[6-7], P3[7-10]
    ASSERT_EQ(result.gantt_chart.size(), 5u);
    EXPECT_EQ(result.gantt_chart[0].process_name, "P1");
    EXPECT_EQ(result.gantt_chart[0].start_time, 0);
    EXPECT_EQ(result.gantt_chart[0].end_time, 2);

    EXPECT_EQ(result.gantt_chart[1].process_name, "P2");
    EXPECT_EQ(result.gantt_chart[1].start_time, 2);
    EXPECT_EQ(result.gantt_chart[1].end_time, 4);

    EXPECT_EQ(result.gantt_chart[2].process_name, "P1");
    EXPECT_EQ(result.gantt_chart[2].start_time, 4);
    EXPECT_EQ(result.gantt_chart[2].end_time, 6);

    EXPECT_EQ(result.gantt_chart[3].process_name, "P2");
    EXPECT_EQ(result.gantt_chart[3].start_time, 6);
    EXPECT_EQ(result.gantt_chart[3].end_time, 7);

    EXPECT_EQ(result.gantt_chart[4].process_name, "P3");
    EXPECT_EQ(result.gantt_chart[4].start_time, 7);
    EXPECT_EQ(result.gantt_chart[4].end_time, 10);

    // Verify per-process TAT, WT, RT
    ASSERT_EQ(result.completed_processes.size(), 3u);
    EXPECT_EQ(result.completed_processes[0].pcb.pid, 1);
    EXPECT_EQ(result.completed_processes[0].pcb.turnaround_time(), 6);
    EXPECT_EQ(result.completed_processes[0].pcb.waiting_time(), 2);
    EXPECT_EQ(result.completed_processes[0].pcb.response_time(), 0);

    EXPECT_EQ(result.completed_processes[1].pcb.pid, 2);
    EXPECT_EQ(result.completed_processes[1].pcb.turnaround_time(), 6);
    EXPECT_EQ(result.completed_processes[1].pcb.waiting_time(), 3);
    EXPECT_EQ(result.completed_processes[1].pcb.response_time(), 1);

    EXPECT_EQ(result.completed_processes[2].pcb.pid, 3);
    EXPECT_EQ(result.completed_processes[2].pcb.turnaround_time(), 10);
    EXPECT_EQ(result.completed_processes[2].pcb.waiting_time(), 7);
    EXPECT_EQ(result.completed_processes[2].pcb.response_time(), 7);

    EXPECT_EQ(result.metrics.total_time, 10);
    EXPECT_EQ(result.metrics.cpu_busy_time, 10);
    EXPECT_EQ(result.metrics.cpu_idle_time, 0);
    EXPECT_DOUBLE_EQ(result.metrics.cpu_utilization_percent, 100.0);
    EXPECT_NEAR(result.metrics.avg_turnaround_time, 22.0 / 3.0, 1e-6);
    EXPECT_NEAR(result.metrics.avg_waiting_time, 12.0 / 3.0, 1e-6);
    EXPECT_NEAR(result.metrics.avg_response_time, 8.0 / 3.0, 1e-6);

    const std::string gantt_text = MLQScheduler::render_gantt_chart(result);
    EXPECT_NE(gantt_text.find("P1 (P1)"), std::string::npos);
    EXPECT_NE(gantt_text.find("P3 (P2)"), std::string::npos);
}

TEST(MLQSchedulerTest, HigherPriorityPreemptionCpuIdleAndSjf) {
    MultiLevelQueue mlq_data;
    ASSERT_TRUE(mlq_data.add_queue_level(1, "System Process", SchedulingPolicy::FCFS).has_value());
    ASSERT_TRUE(mlq_data.add_queue_level(2, "Batch Process", SchedulingPolicy::SJF).has_value());

    // CPU idle from 0..2, Batch B1(AT=2, BT=5) and B2(AT=2, BT=2) arrive at t=2 -> SJF picks B2 first.
    // System S1 arrives at t=3 (BT=2) -> preempts B2 at t=3, runs 3..5, then B2 resumes 5..6, then B1 runs 6..11.
    ASSERT_TRUE(mlq_data.enqueue_process(2, ProcessControlBlock(10, "B1", 2, 5)).has_value());
    ASSERT_TRUE(mlq_data.enqueue_process(2, ProcessControlBlock(11, "B2", 2, 2)).has_value());
    ASSERT_TRUE(mlq_data.enqueue_process(1, ProcessControlBlock(1, "S1", 3, 2)).has_value());

    const auto result = MLQScheduler::simulate(mlq_data);

    ASSERT_EQ(result.gantt_chart.size(), 5u);
    EXPECT_TRUE(result.gantt_chart[0].is_idle());
    EXPECT_EQ(result.gantt_chart[0].start_time, 0);
    EXPECT_EQ(result.gantt_chart[0].end_time, 2);

    EXPECT_EQ(result.gantt_chart[1].process_name, "B2");
    EXPECT_EQ(result.gantt_chart[1].start_time, 2);
    EXPECT_EQ(result.gantt_chart[1].end_time, 3);

    EXPECT_EQ(result.gantt_chart[2].process_name, "S1");
    EXPECT_EQ(result.gantt_chart[2].start_time, 3);
    EXPECT_EQ(result.gantt_chart[2].end_time, 5);

    EXPECT_EQ(result.gantt_chart[3].process_name, "B2");
    EXPECT_EQ(result.gantt_chart[3].start_time, 5);
    EXPECT_EQ(result.gantt_chart[3].end_time, 6);

    EXPECT_EQ(result.gantt_chart[4].process_name, "B1");
    EXPECT_EQ(result.gantt_chart[4].start_time, 6);
    EXPECT_EQ(result.gantt_chart[4].end_time, 11);

    EXPECT_EQ(result.metrics.cpu_idle_time, 2);
    EXPECT_EQ(result.metrics.cpu_busy_time, 9);
    EXPECT_EQ(result.metrics.total_time, 11);
}

TEST(JsonSerializerTest, ExportAndImportRoundTripStandaloneAndCombined) {
    MultiLevelQueue original;
    ASSERT_TRUE(original.add_queue_level(1, "System Process", SchedulingPolicy::RoundRobin, 2).has_value());
    ASSERT_TRUE(original.add_queue_level(2, "Interactive Process", SchedulingPolicy::RoundRobin, 4).has_value());
    ASSERT_TRUE(original.add_queue_level(3, "Batch Process", SchedulingPolicy::FCFS).has_value());

    ASSERT_TRUE(original.enqueue_process(1, ProcessControlBlock(101, "init_daemon", 0, 4)).has_value());
    ASSERT_TRUE(original.enqueue_process(1, ProcessControlBlock(102, "kernel_irq", 1, 3)).has_value());
    ASSERT_TRUE(original.enqueue_process(2, ProcessControlBlock(201, "text_editor", 1, 5)).has_value());
    ASSERT_TRUE(original.enqueue_process(2, ProcessControlBlock(202, "web_browser", 2, 6)).has_value());
    ASSERT_TRUE(original.enqueue_process(3, ProcessControlBlock(301, "backup_job", 0, 7)).has_value());

    const auto temp_dir = std::filesystem::temp_directory_path() / "mlq_test_json";
    const auto mlq_path = temp_dir / "mlq_only.json";
    const auto sim_path = temp_dir / "mlq_simulation.json";

    // 1. Standalone export -> import round-trip
    ASSERT_TRUE(export_mlq_to_json(original, mlq_path).has_value());
    auto imported = import_mlq_from_json(mlq_path);
    ASSERT_TRUE(imported.has_value()) << imported.error();

    EXPECT_EQ(imported->level_count(), original.level_count());
    EXPECT_EQ(imported->total_process_count(), original.total_process_count());
    EXPECT_EQ(std::format("{}", *imported), std::format("{}", original));

    // 2. Combined simulation export -> import round-trip
    const auto sim_result = MLQScheduler::simulate(original);
    ASSERT_TRUE(export_simulation_to_json(original, sim_result, sim_path).has_value());

    auto imported_from_sim = import_mlq_from_json(sim_path);
    ASSERT_TRUE(imported_from_sim.has_value()) << imported_from_sim.error();
    EXPECT_EQ(std::format("{}", *imported_from_sim), std::format("{}", original));

    // Cleanup temporary files
    std::error_code ec;
    std::filesystem::remove_all(temp_dir, ec);
}

TEST(JsonSerializerTest, InvalidJsonProducesDescriptiveErrors) {
    // Missing file
    EXPECT_FALSE(import_mlq_from_json("nonexistent_dir/missing.json").has_value());

    // Missing queue_levels key
    const nlohmann::json missing_levels = {{"hello", "world"}};
    EXPECT_FALSE(from_json(missing_levels).has_value());

    // Unknown policy
    const nlohmann::json bad_policy = {
        {"queue_levels",
         {{{"priority", 1}, {"name", "Sys"}, {"scheduling_policy", "InvalidAlgo"}, {"processes", nlohmann::json::array()}}}}
    };
    EXPECT_FALSE(from_json(bad_policy).has_value());

    // Duplicate PID across levels
    const nlohmann::json dup_pid = {
        {"queue_levels",
         {
             {{"priority", 1},
              {"name", "Sys"},
              {"scheduling_policy", "FCFS"},
              {"processes", {{{"pid", 1}, {"name", "p1"}, {"arrival_time", 0}, {"burst_time", 3}}}}},
             {{"priority", 2},
              {"name", "Batch"},
              {"scheduling_policy", "FCFS"},
              {"processes", {{{"pid", 1}, {"name", "p2"}, {"arrival_time", 0}, {"burst_time", 2}}}}},
         }}
    };
    EXPECT_FALSE(from_json(dup_pid).has_value());
}

TEST(MLQSchedulerTest, EmptyMlqReturnsEmptyResult) {
    MultiLevelQueue empty_mlq;
    const auto res = MLQScheduler::simulate(empty_mlq);
    EXPECT_TRUE(res.gantt_chart.empty());
    EXPECT_TRUE(res.completed_processes.empty());
    EXPECT_EQ(res.metrics.total_time, 0);
    EXPECT_DOUBLE_EQ(res.metrics.cpu_utilization_percent, 0.0);
}

