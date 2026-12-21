#pragma once

#include "mlq/simulation_types.hpp"

#include <string>

namespace mlq
{
    class SimulationReporter
    {
    public:
        [[nodiscard]] static std::string render_gantt_chart(const SimulationResult& result);
        [[nodiscard]] static std::string render_metrics_table(const SimulationResult& result);
        [[nodiscard]] static std::string render_report(const SimulationResult& result);
        static void print_report(const SimulationResult& result);
    };
} // namespace mlq
