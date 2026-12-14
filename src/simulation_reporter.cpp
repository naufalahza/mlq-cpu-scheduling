#include "mlq/simulation_reporter.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <print>
#include <sstream>
#include <string>

namespace mlq
{
    void ISimulationReporter::write_report(const SimulationResult& result, std::FILE* out) const
    {
        std::println(out, "{}", render_report(result));
    }

    std::string AsciiSimulationReporter::render_gantt_chart(const SimulationResult& result) const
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

    std::string AsciiSimulationReporter::render_metrics_table(const SimulationResult& result) const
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

    std::string AsciiSimulationReporter::render_report(const SimulationResult& result) const
    {
        return std::format("{}\n\n{}", render_gantt_chart(result), render_metrics_table(result));
    }

    std::string MarkdownSimulationReporter::render_gantt_chart(const SimulationResult& result) const
    {
        if (result.gantt_chart.empty())
        {
            return "### GANTT Chart\n\n*(no processes scheduled)*";
        }

        std::ostringstream oss;
        oss << "### GANTT Chart\n\n";
        oss << "| Start | End | Duration | Process | Priority |\n";
        oss << "|------:|----:|---------:|---------|---------:|\n";
        for (const auto& seg : result.gantt_chart)
        {
            if (seg.is_idle())
            {
                oss << std::format("| {} | {} | {} | IDLE | - |\n", seg.start_time, seg.end_time, seg.duration());
            }
            else
            {
                oss << std::format("| {} | {} | {} | {} (PID {}) | P{} |\n",
                                   seg.start_time,
                                   seg.end_time,
                                   seg.duration(),
                                   seg.process_name,
                                   seg.pid,
                                   seg.level_priority);
            }
        }
        return oss.str();
    }

    std::string MarkdownSimulationReporter::render_metrics_table(const SimulationResult& result) const
    {
        if (result.completed_processes.empty())
        {
            return "### Scheduling Metrics\n\n*(no completed processes)*";
        }

        std::ostringstream oss;
        oss << "### Scheduling Metrics\n\n";
        oss << "| PID | Process | Queue Level | AT | BT | ST | CT | TAT | WT | RT |\n";
        oss << "|----:|---------|-------------|--:|--:|--:|--:|---:|--:|--:|\n";
        for (const auto& rec : result.completed_processes)
        {
            const auto& p = rec.pcb;
            oss << std::format("| {} | {} | {} | {} | {} | {} | {} | {} | {} | {} |\n",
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
        oss << std::format(
            "\n- **Avg TAT**: {:.2f}\n"
            "- **Avg WT**: {:.2f}\n"
            "- **Avg RT**: {:.2f}\n"
            "- **CPU Utilization**: {:.2f}% ({}/{})\n"
            "- **Context Switches**: {}",
            result.metrics.avg_turnaround_time,
            result.metrics.avg_waiting_time,
            result.metrics.avg_response_time,
            result.metrics.cpu_utilization_percent,
            result.metrics.cpu_busy_time,
            result.metrics.total_time,
            result.metrics.context_switches);
        return oss.str();
    }

    std::string MarkdownSimulationReporter::render_report(const SimulationResult& result) const
    {
        return std::format("{}\n{}", render_gantt_chart(result), render_metrics_table(result));
    }

    std::string CsvSimulationReporter::render_gantt_chart(const SimulationResult& result) const
    {
        std::ostringstream oss;
        oss << "start_time,end_time,duration,pid,process_name,level_priority\n";
        for (const auto& seg : result.gantt_chart)
        {
            oss << std::format("{},{},{},{},{},{}\n",
                               seg.start_time,
                               seg.end_time,
                               seg.duration(),
                               seg.pid,
                               seg.process_name,
                               seg.level_priority);
        }
        return oss.str();
    }

    std::string CsvSimulationReporter::render_metrics_table(const SimulationResult& result) const
    {
        std::ostringstream oss;
        oss << "pid,process_name,level_priority,level_name,arrival_time,burst_time,start_time,completion_time,tat,wt,rt\n";
        for (const auto& rec : result.completed_processes)
        {
            const auto& p = rec.pcb;
            oss << std::format("{},{},{},{},{},{},{},{},{},{},{}\n",
                               p.pid,
                               p.name,
                               rec.level_priority,
                               rec.level_name,
                               p.arrival_time,
                               p.burst_time,
                               p.start_time.value_or(0),
                               p.completion_time.value_or(0),
                               p.turnaround_time().value_or(0),
                               p.waiting_time().value_or(0),
                               p.response_time().value_or(0));
        }
        return oss.str();
    }

    std::string CsvSimulationReporter::render_report(const SimulationResult& result) const
    {
        return std::format("# GANTT\n{}\n# METRICS\n{}", render_gantt_chart(result), render_metrics_table(result));
    }
} // namespace mlq
