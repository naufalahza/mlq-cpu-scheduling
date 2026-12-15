#pragma once

#include "mlq/simulation_types.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace mlq
{
    /**
     * @brief Observer interface (GoF Observer Pattern) for subscribing to MLQ simulation lifecycle events.
     */
    class ISchedulerObserver
    {
    public:
        virtual ~ISchedulerObserver() = default;

        virtual void on_simulation_start()
        {
        }

        virtual void on_process_admitted(const std::int64_t time,
                                         const LevelPriority level_priority,
                                         const ProcessControlBlock& pcb)
        {
            (void)time;
            (void)level_priority;
            (void)pcb;
        }

        virtual void on_process_dispatched(const std::int64_t time,
                                           const LevelPriority level_priority,
                                           const std::string_view level_name,
                                           const ProcessControlBlock& pcb)
        {
            (void)time;
            (void)level_priority;
            (void)level_name;
            (void)pcb;
        }

        virtual void on_tick(const std::int64_t time,
                             const LevelPriority level_priority,
                             const std::string_view level_name,
                             const ProcessControlBlock& pcb)
        {
            (void)time;
            (void)level_priority;
            (void)level_name;
            (void)pcb;
        }

        virtual void on_cpu_idle(std::int64_t start_time, std::int64_t end_time)
        {
            (void)start_time;
            (void)end_time;
        }

        virtual void on_process_preempted(const std::int64_t time,
                                          const LevelPriority level_priority,
                                          const ProcessControlBlock& pcb,
                                          const bool quantum_expired)
        {
            (void)time;
            (void)level_priority;
            (void)pcb;
            (void)quantum_expired;
        }

        virtual void on_process_completed(const std::int64_t time,
                                          const LevelPriority level_priority,
                                          const std::string_view level_name,
                                          const ProcessControlBlock& pcb)
        {
            (void)time;
            (void)level_priority;
            (void)level_name;
            (void)pcb;
        }

        virtual void on_simulation_end(const std::int64_t total_time)
        {
            (void)total_time;
        }
    };

    /**
     * @brief Concrete Observer that builds and merges contiguous Gantt chart segments.
     */
    class GanttChartCollector final : public ISchedulerObserver
    {
    public:
        void on_simulation_start() override;
        void on_tick(std::int64_t time,
                     LevelPriority level_priority,
                     std::string_view level_name,
                     const ProcessControlBlock& pcb) override;
        void on_cpu_idle(std::int64_t start_time, std::int64_t end_time) override;

        [[nodiscard]] const std::vector<GanttSegment>& segments() const noexcept { return segments_; }
        [[nodiscard]] std::vector<GanttSegment> take_segments() noexcept { return std::move(segments_); }

    private:
        void append_segment(ProcessId pid,
                            std::string_view process_name,
                            LevelPriority level_priority,
                            std::string_view level_name,
                            std::int64_t start_time,
                            std::int64_t end_time);

        std::vector<GanttSegment> segments_;
    };

    /**
     * @brief Concrete Observer that aggregates CPU scheduling metrics and completed processes.
     */
    class MetricsCollector final : public ISchedulerObserver
    {
    public:
        void on_simulation_start() override;
        void on_process_dispatched(std::int64_t time,
                                   LevelPriority level_priority,
                                   std::string_view level_name,
                                   const ProcessControlBlock& pcb) override;
        void on_tick(std::int64_t time,
                     LevelPriority level_priority,
                     std::string_view level_name,
                     const ProcessControlBlock& pcb) override;
        void on_cpu_idle(std::int64_t start_time, std::int64_t end_time) override;
        void on_process_completed(std::int64_t time,
                                  LevelPriority level_priority,
                                  std::string_view level_name,
                                  const ProcessControlBlock& pcb) override;
        void on_simulation_end(std::int64_t total_time) override;

        [[nodiscard]] const SchedulingMetrics& metrics() const noexcept { return metrics_; }

        [[nodiscard]] const std::vector<CompletedProcessRecord>& completed_processes() const noexcept
        {
            return completed_;
        }

        [[nodiscard]] std::vector<CompletedProcessRecord> take_completed_processes() noexcept
        {
            return std::move(completed_);
        }

    private:
        SchedulingMetrics metrics_{};
        std::vector<CompletedProcessRecord> completed_;
        ProcessId last_dispatched_pid_{-1};
    };

    /**
     * @brief Concrete Observer that records human-readable execution trace events.
     */
    class TraceLogObserver final : public ISchedulerObserver
    {
    public:
        void on_simulation_start() override;
        void on_process_admitted(std::int64_t time,
                                 LevelPriority level_priority,
                                 const ProcessControlBlock& pcb) override;
        void on_process_dispatched(std::int64_t time,
                                   LevelPriority level_priority,
                                   std::string_view level_name,
                                   const ProcessControlBlock& pcb) override;
        void on_cpu_idle(std::int64_t start_time, std::int64_t end_time) override;
        void on_process_preempted(std::int64_t time,
                                  LevelPriority level_priority,
                                  const ProcessControlBlock& pcb,
                                  bool quantum_expired) override;
        void on_process_completed(std::int64_t time,
                                  LevelPriority level_priority,
                                  std::string_view level_name,
                                  const ProcessControlBlock& pcb) override;

        [[nodiscard]] const std::vector<std::string>& entries() const noexcept { return entries_; }

    private:
        std::vector<std::string> entries_;
    };
} // namespace mlq
