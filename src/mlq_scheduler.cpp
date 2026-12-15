#include "mlq/mlq_scheduler.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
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
            std::string name;
            std::unique_ptr<ISchedulingStrategy> strategy;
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

        std::optional<ProcessControlBlock> pick_next_from_level(LevelRuntime& level)
        {
            if (level.resumed_process.has_value())
            {
                auto pcb = std::move(*level.resumed_process);
                level.resumed_process.reset();
                return pcb;
            }
            if (level.active_queue.empty() || !level.strategy)
            {
                return std::nullopt;
            }
            return level.strategy->pick_next(level.active_queue);
        }
    } // namespace

    MLQScheduler::MLQScheduler(const ISchedulingStrategyFactory* strategy_factory) noexcept
        : strategy_factory_(strategy_factory)
    {
    }

    void MLQScheduler::add_observer(ISchedulerObserver* observer)
    {
        if (observer == nullptr)
        {
            return;
        }
        if (std::ranges::find(observers_, observer) == observers_.end())
        {
            observers_.push_back(observer);
        }
    }

    void MLQScheduler::remove_observer(ISchedulerObserver* observer)
    {
        std::erase(observers_, observer);
    }

    SimulationResult MLQScheduler::run(const MultiLevelQueue& mlq_data) const
    {
        DefaultSchedulingStrategyFactory default_factory;
        const ISchedulingStrategyFactory& factory =
            strategy_factory_ != nullptr ? *strategy_factory_ : default_factory;

        GanttChartCollector gantt_collector;
        MetricsCollector metrics_collector;

        std::vector<ISchedulerObserver*> all_observers;
        all_observers.reserve(observers_.size() + 2);
        all_observers.push_back(&gantt_collector);
        all_observers.push_back(&metrics_collector);
        for (auto* obs : observers_)
        {
            if (obs != nullptr)
            {
                all_observers.push_back(obs);
            }
        }

        auto notify = [&all_observers](auto&& fn)
        {
            for (auto* obs : all_observers)
            {
                fn(*obs);
            }
        };

        notify([](ISchedulerObserver& obs) { obs.on_simulation_start(); });

        std::vector<LevelRuntime> levels;
        std::vector<PendingProcess> pending;
        std::size_t order_counter = 0;

        for (const auto& level : mlq_data)
        {
            auto strategy_res = factory.create(level.policy, level.time_quantum);
            std::unique_ptr<ISchedulingStrategy> strategy =
                strategy_res.has_value() ? std::move(*strategy_res) : std::make_unique<FCFSStrategy>();

            levels.push_back(LevelRuntime{
                .priority = level.priority,
                .name = level.name,
                .strategy = std::move(strategy),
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
                    .pcb = std::move(snapshot),
                });
            }
        }

        if (pending.empty())
        {
            notify([](ISchedulerObserver& obs) { obs.on_simulation_end(0); });
            return SimulationResult{
                .gantt_chart = gantt_collector.take_segments(),
                .completed_processes = metrics_collector.take_completed_processes(),
                .metrics = metrics_collector.metrics(),
            };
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

        auto admit_arrivals = [&](const std::int64_t up_to_time)
        {
            while (next_pending_idx < pending.size() && pending[next_pending_idx].pcb.arrival_time <= up_to_time)
            {
                if (const std::size_t lvl_idx = find_level_index(pending[next_pending_idx].level_priority);
                    lvl_idx < levels.size())
                {
                    const auto lvl_prio = levels[lvl_idx].priority;
                    notify([&](ISchedulerObserver& obs)
                    {
                        obs.on_process_admitted(up_to_time, lvl_prio, pending[next_pending_idx].pcb);
                    });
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

        std::int64_t current_time = 0;
        std::size_t completed_count = 0;
        std::optional<RunningContext> running;

        while (completed_count < total_processes)
        {
            admit_arrivals(current_time);

            if (const auto ready_lvl = highest_ready_level_index();
                running.has_value() && ready_lvl.has_value() && *ready_lvl < running->level_index)
            {
                auto& old_level = levels[running->level_index];
                running->pcb.state = ProcessState::Ready;
                notify([&](ISchedulerObserver& obs)
                {
                    obs.on_process_preempted(current_time, old_level.priority, running->pcb, false);
                });
                if (old_level.strategy && old_level.strategy->requeue_on_preempt())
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
                        const auto& lvl = levels[*dispatch_lvl];
                        notify([&](ISchedulerObserver& obs)
                        {
                            obs.on_process_dispatched(current_time, lvl.priority, lvl.name, *picked);
                        });
                        running = RunningContext{
                            .level_index = *dispatch_lvl,
                            .pcb = std::move(*picked),
                            .quantum_used = 0,
                        };
                    }
                }
            }

            if (!running.has_value())
            {
                if (next_pending_idx < pending.size())
                {
                    const std::int64_t next_arrival = pending[next_pending_idx].pcb.arrival_time;
                    notify([&](ISchedulerObserver& obs) { obs.on_cpu_idle(current_time, next_arrival); });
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

            notify([&](ISchedulerObserver& obs)
            {
                obs.on_tick(current_time, active_level.priority, active_level.name, running->pcb);
            });

            --running->pcb.remaining_time;
            ++running->quantum_used;
            ++current_time;

            if (running->pcb.remaining_time <= 0)
            {
                running->pcb.completion_time = current_time;
                running->pcb.state = ProcessState::Terminated;
                notify([&](ISchedulerObserver& obs)
                {
                    obs.on_process_completed(current_time, active_level.priority, active_level.name, running->pcb);
                });
                ++completed_count;
                running.reset();
            }
            else if (active_level.strategy && active_level.strategy->is_quantum_expired(running->quantum_used))
            {
                admit_arrivals(current_time);
                running->pcb.state = ProcessState::Ready;
                notify([&](ISchedulerObserver& obs)
                {
                    obs.on_process_preempted(current_time, active_level.priority, running->pcb, true);
                });
                active_level.active_queue.enqueue(std::move(running->pcb));
                running.reset();
            }
        }

        notify([&](ISchedulerObserver& obs) { obs.on_simulation_end(current_time); });

        return SimulationResult{
            .gantt_chart = gantt_collector.take_segments(),
            .completed_processes = metrics_collector.take_completed_processes(),
            .metrics = metrics_collector.metrics(),
        };
    }

    SimulationResult MLQScheduler::simulate(const MultiLevelQueue& mlq_data)
    {
        return MLQScheduler().run(mlq_data);
    }

    std::string MLQScheduler::render_gantt_chart(const SimulationResult& result)
    {
        const AsciiSimulationReporter reporter;
        return reporter.render_gantt_chart(result);
    }

    std::string MLQScheduler::render_metrics_table(const SimulationResult& result)
    {
        const AsciiSimulationReporter reporter;
        return reporter.render_metrics_table(result);
    }

    void MLQScheduler::print_report(const SimulationResult& result, std::FILE* out)
    {
        const AsciiSimulationReporter reporter;
        print_report(result, reporter, out);
    }

    void MLQScheduler::print_report(const SimulationResult& result,
                                    const ISimulationReporter& reporter,
                                    std::FILE* out)
    {
        reporter.write_report(result, out);
    }
} // namespace mlq
