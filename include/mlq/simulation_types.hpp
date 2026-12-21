#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"

#include <cstdint>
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
        LevelPriority level_priority{};
        std::string level_name;
        GanttStartTime start_time{};
        GanttEndTime end_time{};

        [[nodiscard]] bool is_idle() const noexcept { return pid < 0; }
        [[nodiscard]] auto duration() const noexcept { return end_time - start_time; }
        [[nodiscard]] bool operator==(const GanttSegment&) const = default;
    };

    struct CompletedProcessRecord
    {
        LevelPriority level_priority{0};
        std::string level_name;
        ProcessControlBlock pcb;
    };

    struct SchedulingMetrics
    {
        std::int64_t total_time{0};
        std::int64_t cpu_busy_time{0};
        std::int64_t cpu_idle_time{0};
        std::int32_t context_switches{0};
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
} // namespace mlq
