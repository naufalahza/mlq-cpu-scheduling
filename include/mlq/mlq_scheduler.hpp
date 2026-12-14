#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/scheduler_observer.hpp"
#include "mlq/scheduling_strategy.hpp"
#include "mlq/simulation_reporter.hpp"
#include "mlq/simulation_types.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace mlq
{
    /**
     * @brief MLQ CPU Scheduling Simulator.
     *
     * Coordinates GoF Strategy (ISchedulingStrategy), Factory Method (ISchedulingStrategyFactory),
     * Observer (ISchedulerObserver), and Reporter Strategy (ISimulationReporter).
     */
    class MLQScheduler
    {
    public:
        explicit MLQScheduler(const ISchedulingStrategyFactory* strategy_factory = nullptr) noexcept;

        void add_observer(ISchedulerObserver* observer);
        void remove_observer(ISchedulerObserver* observer);

        [[nodiscard]] SimulationResult run(const MultiLevelQueue& mlq_data) const;

        [[nodiscard]] static SimulationResult simulate(const MultiLevelQueue& mlq_data);

        [[nodiscard]] static std::string render_gantt_chart(const SimulationResult& result);
        [[nodiscard]] static std::string render_metrics_table(const SimulationResult& result);
        static void print_report(const SimulationResult& result, std::FILE* out = stdout);
        static void print_report(const SimulationResult& result,
                                 const ISimulationReporter& reporter,
                                 std::FILE* out = stdout);

    private:
        const ISchedulingStrategyFactory* strategy_factory_{nullptr};
        std::vector<ISchedulerObserver*> observers_;
    };
} // namespace mlq
