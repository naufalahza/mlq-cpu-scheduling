#pragma once

#include "mlq/simulation_types.hpp"

#include <cstdio>
#include <string>

namespace mlq
{
    /**
     * @brief Strategy interface (GoF Strategy Pattern) for formatting and exporting simulation results.
     */
    class ISimulationReporter
    {
    public:
        virtual ~ISimulationReporter() = default;

        [[nodiscard]] virtual std::string render_gantt_chart(const SimulationResult& result) const = 0;
        [[nodiscard]] virtual std::string render_metrics_table(const SimulationResult& result) const = 0;
        [[nodiscard]] virtual std::string render_report(const SimulationResult& result) const = 0;

        virtual void write_report(const SimulationResult& result, std::FILE* out = stdout) const;
    };

    /**
     * @brief Concrete Reporter Strategy producing ASCII box Gantt chart and formatted console table.
     */
    class AsciiSimulationReporter final : public ISimulationReporter
    {
    public:
        [[nodiscard]] std::string render_gantt_chart(const SimulationResult& result) const override;
        [[nodiscard]] std::string render_metrics_table(const SimulationResult& result) const override;
        [[nodiscard]] std::string render_report(const SimulationResult& result) const override;
    };

    /**
     * @brief Concrete Reporter Strategy producing Markdown tables for documentation and reports.
     */
    class MarkdownSimulationReporter final : public ISimulationReporter
    {
    public:
        [[nodiscard]] std::string render_gantt_chart(const SimulationResult& result) const override;
        [[nodiscard]] std::string render_metrics_table(const SimulationResult& result) const override;
        [[nodiscard]] std::string render_report(const SimulationResult& result) const override;
    };

    /**
     * @brief Concrete Reporter Strategy producing CSV output for spreadsheets and data pipelines.
     */
    class CsvSimulationReporter final : public ISimulationReporter
    {
    public:
        [[nodiscard]] std::string render_gantt_chart(const SimulationResult& result) const override;
        [[nodiscard]] std::string render_metrics_table(const SimulationResult& result) const override;
        [[nodiscard]] std::string render_report(const SimulationResult& result) const override;
    };
} // namespace mlq
