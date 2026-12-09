#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"

#include <cstdio>
#include <format>
#include <string>
#include <vector>

namespace mlq {

struct GanttSegment {
    int pid{-1};  // -1 indicates CPU idle
    std::string process_name;
    int level_priority{0};
    std::string level_name;
    int start_time{0};
    int end_time{0};

    [[nodiscard]] bool is_idle() const noexcept { return pid < 0; }
    [[nodiscard]] int duration() const noexcept { return end_time - start_time; }
    [[nodiscard]] bool operator==(const GanttSegment&) const = default;
};

struct CompletedProcessRecord {
    int level_priority{0};
    std::string level_name;
    ProcessControlBlock pcb;
};

struct SchedulingMetrics {
    int total_time{0};
    int cpu_busy_time{0};
    int cpu_idle_time{0};
    int context_switches{0};
    double avg_turnaround_time{0.0};
    double avg_waiting_time{0.0};
    double avg_response_time{0.0};
    double cpu_utilization_percent{0.0};
};

struct SimulationResult {
    std::vector<GanttSegment> gantt_chart;
    std::vector<CompletedProcessRecord> completed_processes;
    SchedulingMetrics metrics;
};

class MLQScheduler {
public:
    // Simulates Multi-Level Queue CPU Scheduling on a snapshot of mlq_data
    // without mutating the original MultiLevelQueue.
    // Inter-level policy: Fixed-Priority Preemptive (smaller priority value = higher priority).
    // Intra-level policy: RoundRobin, FCFS, or SJF per PriorityQueueLevel.
    [[nodiscard]] static SimulationResult simulate(const MultiLevelQueue& mlq_data);

    [[nodiscard]] static std::string render_gantt_chart(const SimulationResult& result);
    [[nodiscard]] static std::string render_metrics_table(const SimulationResult& result);
    static void print_report(const SimulationResult& result, std::FILE* out = stdout);
};

}  // namespace mlq

template <>
struct std::formatter<mlq::GanttSegment> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(const mlq::GanttSegment& seg, std::format_context& ctx) const {
        if (seg.is_idle()) {
            return std::format_to(ctx.out(), "[{}-{}] IDLE", seg.start_time, seg.end_time);
        }
        return std::format_to(ctx.out(),
                              "[{}-{}] {} (PID {}, P{})",
                              seg.start_time,
                              seg.end_time,
                              seg.process_name,
                              seg.pid,
                              seg.level_priority);
    }
};
