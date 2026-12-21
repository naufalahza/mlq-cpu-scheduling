#include "mlq/simulation_reporter.hpp"

#include <format>
#include <print>
#include <sstream>
#include <string>

namespace mlq
{
    std::string SimulationReporter::render_gantt_chart(const SimulationResult& result)
    {
        if (result.gantt_chart.empty())
        {
            return "GANTT Chart: (no processes scheduled)";
        }

        std::ostringstream oss;
        oss << "GANTT Chart:";
        for (const auto& seg : result.gantt_chart)
        {
            const std::string label =
                seg.is_idle() ? "IDLE" : std::format("{} (P{})", seg.process_name, seg.level_priority);
            oss << std::format("\n[t = {} - {}] {}", seg.start_time, seg.end_time, label);
        }

        return oss.str();
    }

    std::string SimulationReporter::render_metrics_table(const SimulationResult& result)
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

    std::string SimulationReporter::render_report(const SimulationResult& result)
    {
        return std::format("{}\n\n{}", render_gantt_chart(result), render_metrics_table(result));
    }

    void SimulationReporter::print_report(const SimulationResult& result)
    {
        std::println("{}", render_report(result));
    }
} // namespace mlq
