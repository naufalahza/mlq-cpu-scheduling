#include "mlq/scheduler_observer.hpp"

#include <algorithm>
#include <format>

namespace mlq
{
    void GanttChartCollector::on_simulation_start()
    {
        segments_.clear();
    }

    void GanttChartCollector::on_tick(const std::int64_t time,
                                      const LevelPriority level_priority,
                                      const std::string_view level_name,
                                      const ProcessControlBlock& pcb)
    {
        append_segment(pcb.pid, pcb.name, level_priority, level_name, time, time + 1);
    }

    void GanttChartCollector::on_cpu_idle(const std::int64_t start_time, const std::int64_t end_time)
    {
        append_segment(-1, "IDLE", 0, "CPU Idle", start_time, end_time);
    }

    void GanttChartCollector::append_segment(const ProcessId pid,
                                             const std::string_view process_name,
                                             const LevelPriority level_priority,
                                             const std::string_view level_name,
                                             const std::int64_t start_time,
                                             const std::int64_t end_time)
    {
        if (start_time >= end_time)
        {
            return;
        }
        if (!segments_.empty() && segments_.back().pid == pid && segments_.back().level_priority == level_priority &&
            segments_.back().end_time == start_time)
        {
            segments_.back().end_time = end_time;
            return;
        }
        segments_.push_back(GanttSegment{
            .pid = pid,
            .process_name = std::string(process_name),
            .level_priority = level_priority,
            .level_name = std::string(level_name),
            .start_time = start_time,
            .end_time = end_time,
        });
    }

    void MetricsCollector::on_simulation_start()
    {
        metrics_ = SchedulingMetrics{};
        completed_.clear();
        last_dispatched_pid_ = -1;
    }

    void MetricsCollector::on_process_dispatched(const std::int64_t time,
                                                 const LevelPriority level_priority,
                                                 const std::string_view level_name,
                                                 const ProcessControlBlock& pcb)
    {
        (void)time;
        (void)level_priority;
        (void)level_name;
        if (last_dispatched_pid_ != -1 && last_dispatched_pid_ != pcb.pid)
        {
            ++metrics_.context_switches;
        }
        last_dispatched_pid_ = pcb.pid;
    }

    void MetricsCollector::on_tick(const std::int64_t time,
                                   const LevelPriority level_priority,
                                   const std::string_view level_name,
                                   const ProcessControlBlock& pcb)
    {
        (void)time;
        (void)level_priority;
        (void)level_name;
        (void)pcb;
        ++metrics_.cpu_busy_time;
    }

    void MetricsCollector::on_cpu_idle(const std::int64_t start_time, const std::int64_t end_time)
    {
        if (end_time > start_time)
        {
            metrics_.cpu_idle_time += static_cast<int>(end_time - start_time);
        }
    }

    void MetricsCollector::on_process_completed(const std::int64_t time,
                                                const LevelPriority level_priority,
                                                const std::string_view level_name,
                                                const ProcessControlBlock& pcb)
    {
        (void)time;
        completed_.push_back(CompletedProcessRecord{
            .level_priority = level_priority,
            .level_name = std::string(level_name),
            .pcb = pcb,
        });
    }

    void MetricsCollector::on_simulation_end(const std::int64_t total_time)
    {
        std::ranges::sort(completed_,
                          [](const CompletedProcessRecord& a, const CompletedProcessRecord& b)
                          {
                              if (a.level_priority != b.level_priority)
                              {
                                  return a.level_priority < b.level_priority;
                              }
                              return a.pcb.pid < b.pcb.pid;
                          });

        metrics_.total_time = static_cast<int>(total_time);
        double sum_tat = 0.0;
        double sum_wt = 0.0;
        double sum_rt = 0.0;

        for (const auto& rec : completed_)
        {
            sum_tat += static_cast<double>(rec.pcb.turnaround_time().value_or(0));
            sum_wt += static_cast<double>(rec.pcb.waiting_time().value_or(0));
            sum_rt += static_cast<double>(rec.pcb.response_time().value_or(0));
        }

        if (const auto count = static_cast<double>(completed_.size()); count > 0.0)
        {
            metrics_.avg_turnaround_time = sum_tat / count;
            metrics_.avg_waiting_time = sum_wt / count;
            metrics_.avg_response_time = sum_rt / count;
        }
        if (metrics_.total_time > 0)
        {
            metrics_.cpu_utilization_percent =
                (static_cast<double>(metrics_.cpu_busy_time) / static_cast<double>(metrics_.total_time)) * 100.0;
        }
    }

    void TraceLogObserver::on_simulation_start()
    {
        entries_.clear();
    }

    void TraceLogObserver::on_process_admitted(const std::int64_t time,
                                               const LevelPriority level_priority,
                                               const ProcessControlBlock& pcb)
    {
        entries_.push_back(std::format("[t={}] ADMIT {} (PID {}, P{})", time, pcb.name, pcb.pid, level_priority));
    }

    void TraceLogObserver::on_process_dispatched(const std::int64_t time,
                                                 const LevelPriority level_priority,
                                                 const std::string_view level_name,
                                                 const ProcessControlBlock& pcb)
    {
        entries_.push_back(
            std::format("[t={}] DISPATCH {} (PID {}, P{}: {})", time, pcb.name, pcb.pid, level_priority, level_name));
    }

    void TraceLogObserver::on_cpu_idle(const std::int64_t start_time, const std::int64_t end_time)
    {
        entries_.push_back(std::format("[t={}..{}] CPU IDLE", start_time, end_time));
    }

    void TraceLogObserver::on_process_preempted(const std::int64_t time,
                                                const LevelPriority level_priority,
                                                const ProcessControlBlock& pcb,
                                                const bool quantum_expired)
    {
        entries_.push_back(std::format("[t={}] PREEMPT {} (PID {}, P{}, reason={})",
                                       time,
                                       pcb.name,
                                       pcb.pid,
                                       level_priority,
                                       quantum_expired ? "quantum" : "higher_priority"));
    }

    void TraceLogObserver::on_process_completed(const std::int64_t time,
                                                const LevelPriority level_priority,
                                                const std::string_view level_name,
                                                const ProcessControlBlock& pcb)
    {
        (void)level_name;
        entries_.push_back(std::format("[t={}] COMPLETE {} (PID {}, P{})", time, pcb.name, pcb.pid, level_priority));
    }
} // namespace mlq
