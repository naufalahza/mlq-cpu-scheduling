#include "mlq/mlq_scheduler.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <print>
#include <sstream>
#include <string>
#include <vector>

namespace mlq
{
    namespace
    {
        struct PendingProcess
        {
            LevelPriority level_priority{};
            std::size_t order_index{};
            ProcessControlBlock pcb;
        };

        struct LevelRuntime
        {
            LevelPriority priority{};
            LevelName name;
            SchedulingPolicy policy{SchedulingPolicy::FCFS};
            LevelTimeQuantum time_quantum;
            ReadyQueue active_queue;
            std::optional<ProcessControlBlock> resumed_process;

            [[nodiscard]] bool has_ready_process() const noexcept
            {
                return resumed_process.has_value() || !active_queue.empty();
            }
        };

        struct RunningContext
        {
            std::size_t level_index{0};
            ProcessControlBlock pcb;
            int quantum_used{0};
        };

        void append_gantt_segment(std::vector<GanttSegment>& chart,
                                  const ProcessId pid,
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
            if (!chart.empty() && chart.back().pid == pid && chart.back().level_priority == level_priority &&
                chart.back().end_time == start_time)
            {
                chart.back().end_time = end_time;
                return;
            }
            chart.push_back(GanttSegment{
                .pid = pid,
                .process_name = std::string(process_name),
                .level_priority = level_priority,
                .level_name = std::string(level_name),
                .start_time = start_time,
                .end_time = end_time,
            });
        }

        std::optional<ProcessControlBlock> pick_next_from_level(LevelRuntime& level)
        {
            if (level.resumed_process.has_value())
            {
                auto pcb = std::move(*level.resumed_process);
                level.resumed_process.reset();
                return pcb;
            }
            if (level.active_queue.empty())
            {
                return std::nullopt;
            }

            if (level.policy == SchedulingPolicy::SJF)
            {
                const ProcessControlBlock* best = nullptr;
                for (const auto& candidate : level.active_queue)
                {
                    if (best == nullptr || candidate.remaining_time < best->remaining_time ||
                        (candidate.remaining_time == best->remaining_time && candidate.arrival_time < best->
                            arrival_time))
                    {
                        best = &candidate;
                    }
                }
                return level.active_queue.extract_process(best->pid);
            }

            return level.active_queue.dequeue();
        }
    } // namespace

    SimulationResult MLQScheduler::simulate(const MultiLevelQueue& mlq_data)
    {
        SimulationResult result;

        std::vector<LevelRuntime> levels;
        std::vector<PendingProcess> pending;
        std::size_t order_counter = 0;

        for (const auto& level : mlq_data)
        {
            levels.push_back(LevelRuntime{
                .priority = level.priority,
                .name = level.name,
                .policy = level.policy,
                .time_quantum = level.time_quantum,
                .active_queue = ReadyQueue{},
                .resumed_process = std::nullopt,
            });

            for (const auto& pcb : level.ready_queue)
            {
                ProcessControlBlock snapshot = pcb;
                snapshot.remaining_time = snapshot.burst_time;
                snapshot.state = ProcessState::Ready;
                snapshot.start_time = std::nullopt;
                snapshot.completion_time = std::nullopt;
                pending.push_back(PendingProcess{
                    .level_priority = level.priority,
                    .order_index = order_counter++,
                    .pcb = std::move(snapshot)
                });
            }
        }

        if (pending.empty())
        {
            return result;
        }

        std::ranges::sort(pending, [](const PendingProcess& lhs, const PendingProcess& rhs)
        {
            if (lhs.pcb.arrival_time != rhs.pcb.arrival_time)
            {
                return lhs.pcb.arrival_time < rhs.pcb.arrival_time;
            }
            if (lhs.level_priority != rhs.level_priority)
            {
                return lhs.level_priority < rhs.level_priority;
            }
            return lhs.order_index < rhs.order_index;
        });

        auto find_level_index = [&levels](const LevelPriority priority) -> std::size_t
        {
            for (std::size_t i = 0; i < levels.size(); ++i)
            {
                if (levels[i].priority == priority)
                {
                    return i;
                }
            }
            return levels.size();
        };

        std::size_t next_pending_idx = 0;
        const std::size_t total_processes = pending.size();

        auto admit_arrivals = [&](const int up_to_time)
        {
            while (next_pending_idx < pending.size() && pending[next_pending_idx].pcb.arrival_time <= up_to_time)
            {
                if (const std::size_t lvl_idx = find_level_index(pending[next_pending_idx].level_priority); lvl_idx <
                    levels.size())
                {
                    levels[lvl_idx].active_queue.enqueue(std::move(pending[next_pending_idx].pcb));
                }
                ++next_pending_idx;
            }
        };

        auto highest_ready_level_index = [&levels]() -> std::optional<std::size_t>
        {
            for (std::size_t i = 0; i < levels.size(); ++i)
            {
                if (levels[i].has_ready_process())
                {
                    return i;
                }
            }
            return std::nullopt;
        };

        int current_time = 0;
        std::optional<RunningContext> running;
        int last_dispatched_pid = -1;

        while (result.completed_processes.size() < total_processes)
        {
            admit_arrivals(current_time);

            if (const auto ready_lvl = highest_ready_level_index(); running.has_value() && ready_lvl.has_value() && *
                ready_lvl < running->level_index)
            {
                auto& old_level = levels[running->level_index];
                running->pcb.state = ProcessState::Ready;
                if (old_level.policy == SchedulingPolicy::RoundRobin)
                {
                    old_level.active_queue.enqueue(std::move(running->pcb));
                }
                else
                {
                    old_level.resumed_process = std::move(running->pcb);
                }
                running.reset();
            }

            if (!running.has_value())
            {
                if (const auto dispatch_lvl = highest_ready_level_index(); dispatch_lvl.has_value())
                {
                    if (auto picked = pick_next_from_level(levels[*dispatch_lvl]); picked.has_value())
                    {
                        if (last_dispatched_pid != -1 && last_dispatched_pid != picked->pid)
                        {
                            ++result.metrics.context_switches;
                        }
                        last_dispatched_pid = picked->pid;
                        running = RunningContext{
                            .level_index = *dispatch_lvl, .pcb = std::move(*picked), .quantum_used = 0
                        };
                    }
                }
            }

            if (!running.has_value())
            {
                if (next_pending_idx < pending.size())
                {
                    const int next_arrival = pending[next_pending_idx].pcb.arrival_time;
                    append_gantt_segment(result.gantt_chart, -1, "IDLE", 0, "CPU Idle", current_time, next_arrival);
                    result.metrics.cpu_idle_time += (next_arrival - current_time);
                    current_time = next_arrival;
                    continue;
                }
                break;
            }

            auto& active_level = levels[running->level_index];
            if (!running->pcb.start_time.has_value())
            {
                running->pcb.start_time = current_time;
            }
            running->pcb.state = ProcessState::Running;

            append_gantt_segment(result.gantt_chart,
                                 running->pcb.pid,
                                 running->pcb.name,
                                 active_level.priority,
                                 active_level.name,
                                 current_time,
                                 current_time + 1);

            --running->pcb.remaining_time;
            ++running->quantum_used;
            ++result.metrics.cpu_busy_time;
            ++current_time;

            if (running->pcb.remaining_time <= 0)
            {
                running->pcb.completion_time = current_time;
                running->pcb.state = ProcessState::Terminated;
                result.completed_processes.push_back(CompletedProcessRecord{
                    .level_priority = active_level.priority,
                    .level_name = active_level.name,
                    .pcb = std::move(running->pcb),
                });
                running.reset();
            }
            else if (active_level.policy == SchedulingPolicy::RoundRobin &&
                active_level.time_quantum.has_value() &&
                running->quantum_used >= *active_level.time_quantum)
            {
                admit_arrivals(current_time);
                running->pcb.state = ProcessState::Ready;
                active_level.active_queue.enqueue(std::move(running->pcb));
                running.reset();
            }
        }

        std::ranges::sort(result.completed_processes,
                          [](const CompletedProcessRecord& a, const CompletedProcessRecord& b)
                          {
                              if (a.level_priority != b.level_priority)
                              {
                                  return a.level_priority < b.level_priority;
                              }
                              return a.pcb.pid < b.pcb.pid;
                          });

        result.metrics.total_time = current_time;
        double sum_tat = 0.0;
        double sum_wt = 0.0;
        double sum_rt = 0.0;

        for (const auto& rec : result.completed_processes)
        {
            sum_tat += static_cast<double>(rec.pcb.turnaround_time().value_or(0));
            sum_wt += static_cast<double>(rec.pcb.waiting_time().value_or(0));
            sum_rt += static_cast<double>(rec.pcb.response_time().value_or(0));
        }

        if (const auto count = static_cast<double>(result.completed_processes.size()); count > 0.0)
        {
            result.metrics.avg_turnaround_time = sum_tat / count;
            result.metrics.avg_waiting_time = sum_wt / count;
            result.metrics.avg_response_time = sum_rt / count;
        }
        if (result.metrics.total_time > 0)
        {
            result.metrics.cpu_utilization_percent =
                (static_cast<double>(result.metrics.cpu_busy_time) / static_cast<double>(result.metrics.total_time)) *
                100.0;
        }

        return result;
    }

    std::string MLQScheduler::render_gantt_chart(const SimulationResult& result)
    {
        if (result.gantt_chart.empty())
        {
            return "GANTT Chart: (no processes scheduled)";
        }

        std::string top_border = "+";
        std::string label_row = "|";
        std::string bottom_border = "+";
        std::string time_row;

        for (const auto& seg : result.gantt_chart)
        {
            const std::string label =
                seg.is_idle() ? " IDLE " : std::format(" {} (P{}) ", seg.process_name, seg.level_priority);
            const std::size_t cell_width = std::max<std::size_t>(label.size(), 6);
            const std::size_t pad_left = (cell_width - label.size()) / 2;
            const std::size_t pad_right = cell_width - label.size() - pad_left;

            top_border += std::string(cell_width, '-') + "+";
            label_row += std::string(pad_left, ' ') + label + std::string(pad_right, ' ') + "|";
            bottom_border += std::string(cell_width, '-') + "+";

            const std::string start_str = std::to_string(seg.start_time);
            if (const std::size_t target_len = cell_width + 1; start_str.size() < target_len)
            {
                time_row += start_str + std::string(target_len - start_str.size(), ' ');
            }
            else
            {
                time_row += start_str + " ";
            }
        }
        time_row += std::to_string(result.gantt_chart.back().end_time);

        return std::format("GANTT Chart:\n{}\n{}\n{}\n{}", top_border, label_row, bottom_border, time_row);
    }

    std::string MLQScheduler::render_metrics_table(const SimulationResult& result)
    {
        if (result.completed_processes.empty())
        {
            return "Scheduling Metrics: (no completed processes)";
        }

        std::ostringstream oss;
        oss << std::format("{:<6} {:<18} {:<20} {:>4} {:>4} {:>4} {:>4} {:>4} {:>4} {:>4}\n",
                           "PID",
                           "Process",
                           "Queue Level",
                           "AT",
                           "BT",
                           "ST",
                           "CT",
                           "TAT",
                           "WT",
                           "RT");
        oss << std::string(86, '-') << '\n';

        for (const auto& rec : result.completed_processes)
        {
            const auto& p = rec.pcb;
            oss << std::format("{:<6} {:<18} {:<20} {:>4} {:>4} {:>4} {:>4} {:>4} {:>4} {:>4}\n",
                               p.pid,
                               p.name,
                               rec.level_name,
                               p.arrival_time,
                               p.burst_time,
                               p.start_time.value_or(0),
                               p.completion_time.value_or(0),
                               p.turnaround_time().value_or(0),
                               p.waiting_time().value_or(0),
                               p.response_time().value_or(0));
        }

        oss << std::string(86, '-') << '\n';
        oss << std::format(
            "Summary:\n"
            "  Average Turnaround Time (TAT) : {:.2f}\n"
            "  Average Waiting Time (WT)     : {:.2f}\n"
            "  Average Response Time (RT)    : {:.2f}\n"
            "  Total Execution Time          : {} (Busy: {}, Idle: {})\n"
            "  CPU Utilization               : {:.2f}%\n"
            "  Context Switches              : {}",
            result.metrics.avg_turnaround_time,
            result.metrics.avg_waiting_time,
            result.metrics.avg_response_time,
            result.metrics.total_time,
            result.metrics.cpu_busy_time,
            result.metrics.cpu_idle_time,
            result.metrics.cpu_utilization_percent,
            result.metrics.context_switches);

        return oss.str();
    }

    void MLQScheduler::print_report(const SimulationResult& result, std::FILE* out)
    {
        std::println(out, "{}\n", render_gantt_chart(result));
        std::println(out, "{}", render_metrics_table(result));
    }
} // namespace mlq
