#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"

#include <cstdio>
#include <format>
#include <string>
#include <vector>

namespace mlq
{
    using GanttStartTime = std::int64_t;
    using GanttEndTime = std::int64_t;

    struct GanttSegment
    {
        ProcessId pid{-1};
        std::string process_name;
        LevelPriority level_priority{0};
        LevelName level_name;
        GanttStartTime start_time{0};
        GanttEndTime end_time{0};

        [[nodiscard]] bool is_idle() const noexcept { return pid < 0; }
        [[nodiscard]] auto duration() const noexcept { return end_time - start_time; }
        [[nodiscard]] bool operator==(const GanttSegment&) const = default;
    };

    struct CompletedProcessRecord
    {
        int level_priority{0};
        std::string level_name;
        ProcessControlBlock pcb;
    };

    struct SchedulingMetrics
    {
        int total_time{0};
        int cpu_busy_time{0};
        int cpu_idle_time{0};
        int context_switches{0};
        double avg_turnaround_time{0.0};
        double avg_waiting_time{0.0};
        double avg_response_time{0.0};
        double cpu_utilization_percent{0.0};
    };

    struct SimulationResult
    {
        std::vector<GanttSegment> gantt_chart;
        std::vector<CompletedProcessRecord> completed_processes;
        SchedulingMetrics metrics;
    };

    class MLQScheduler
    {
    public:
        [[nodiscard]] static SimulationResult simulate(const MultiLevelQueue& mlq_data);

        [[nodiscard]] static std::string render_gantt_chart(const SimulationResult& result);
        [[nodiscard]] static std::string render_metrics_table(const SimulationResult& result);
        static void print_report(const SimulationResult& result, std::FILE* out = stdout);
    };
} // namespace mlq

template <>
struct std::formatter<mlq::GanttSegment>
{
    static constexpr auto parse(const std::format_parse_context& ctx) { return ctx.begin(); }

    static auto format(const mlq::GanttSegment& seg, std::format_context& ctx)
    {
        if (seg.is_idle())
        {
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
