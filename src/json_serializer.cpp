#include "mlq/json_serializer.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

namespace mlq
{
    namespace
    {
        [[nodiscard]] std::string to_lower_copy(std::string_view input)
        {
            std::string out(input);
            std::ranges::transform(out, out.begin(), [](unsigned char ch)
            {
                return static_cast<char>(std::tolower(ch));
            });
            return out;
        }

        [[nodiscard]] std::optional<SchedulingPolicy> parse_policy(std::string_view raw)
        {
            const std::string lower = to_lower_copy(raw);
            if (lower == "round robin" || lower == "roundrobin" || lower == "round_robin" || lower == "rr")
            {
                return SchedulingPolicy::RoundRobin;
            }
            if (lower == "fcfs" || lower == "fifo")
            {
                return SchedulingPolicy::FCFS;
            }
            if (lower == "sjf")
            {
                return SchedulingPolicy::SJF;
            }
            return std::nullopt;
        }

        [[nodiscard]] std::optional<ProcessState> parse_state(std::string_view raw)
        {
            const std::string lower = to_lower_copy(raw);
            if (lower == "new")
            {
                return ProcessState::New;
            }
            if (lower == "ready")
            {
                return ProcessState::Ready;
            }
            if (lower == "running")
            {
                return ProcessState::Running;
            }
            if (lower == "terminated")
            {
                return ProcessState::Terminated;
            }
            return std::nullopt;
        }

        [[nodiscard]] nlohmann::json pcb_to_json(const ProcessControlBlock& pcb)
        {
            nlohmann::json obj = {
                {"pid", pcb.pid},
                {"name", pcb.name},
                {"arrival_time", pcb.arrival_time},
                {"burst_time", pcb.burst_time},
                {"remaining_time", pcb.remaining_time},
                {"state", std::string(to_string(pcb.state))},
            };
            if (pcb.start_time.has_value())
            {
                obj["start_time"] = *pcb.start_time;
            }
            if (pcb.completion_time.has_value())
            {
                obj["completion_time"] = *pcb.completion_time;
            }
            if (const auto tat = pcb.turnaround_time(); tat.has_value())
            {
                obj["turnaround_time"] = *tat;
            }
            if (const auto wt = pcb.waiting_time(); wt.has_value())
            {
                obj["waiting_time"] = *wt;
            }
            if (const auto rt = pcb.response_time(); rt.has_value())
            {
                obj["response_time"] = *rt;
            }
            return obj;
        }

        [[nodiscard]] std::expected<void, std::string> write_json_file(const nlohmann::json& payload,
                                                                       const std::filesystem::path& file_path)
        {
            try
            {
                if (file_path.has_parent_path())
                {
                    std::error_code ec;
                    std::filesystem::create_directories(file_path.parent_path(), ec);
                    if (ec)
                    {
                        return std::unexpected(std::format("Failed to create directory '{}': {}",
                                                           file_path.parent_path().string(),
                                                           ec.message()));
                    }
                }

                std::ofstream ofs(file_path);
                if (!ofs.is_open())
                {
                    return std::unexpected(std::format("Failed to open file for writing: '{}'", file_path.string()));
                }
                ofs << payload.dump(2) << '\n';
                if (!ofs.good())
                {
                    return std::unexpected(std::format("Write error while saving JSON to '{}'", file_path.string()));
                }
                return {};
            }
            catch (const std::exception& ex)
            {
                return std::unexpected(std::format("JSON export failed: {}", ex.what()));
            }
        }
    } // namespace

    nlohmann::json to_json(const MultiLevelQueue& mlq_data)
    {
        nlohmann::json levels_json = nlohmann::json::array();

        for (const auto& level : mlq_data)
        {
            nlohmann::json processes_json = nlohmann::json::array();
            for (const auto& pcb : level.ready_queue)
            {
                processes_json.push_back(pcb_to_json(pcb));
            }

            nlohmann::json level_obj = {
                {"priority", level.priority},
                {"name", level.name},
                {"scheduling_policy", std::string(to_string(level.policy))},
                {
                    "time_quantum",
                    level.time_quantum.has_value() ? nlohmann::json(*level.time_quantum) : nlohmann::json(nullptr)
                },
                {"processes", std::move(processes_json)},
            };
            levels_json.push_back(std::move(level_obj));
        }

        return nlohmann::json{
            {"level_count", mlq_data.level_count()},
            {"total_process_count", mlq_data.total_process_count()},
            {"queue_levels", std::move(levels_json)},
        };
    }

    nlohmann::json to_json(const SimulationResult& result)
    {
        nlohmann::json gantt_json = nlohmann::json::array();
        for (const auto& seg : result.gantt_chart)
        {
            gantt_json.push_back({
                {"pid", seg.pid},
                {"process_name", seg.process_name},
                {"level_priority", seg.level_priority},
                {"level_name", seg.level_name},
                {"start_time", seg.start_time},
                {"end_time", seg.end_time},
                {"duration", seg.duration()},
                {"is_idle", seg.is_idle()},
            });
        }

        nlohmann::json completed_json = nlohmann::json::array();
        for (const auto& rec : result.completed_processes)
        {
            nlohmann::json item = pcb_to_json(rec.pcb);
            item["level_priority"] = rec.level_priority;
            item["level_name"] = rec.level_name;
            completed_json.push_back(std::move(item));
        }

        return nlohmann::json{
            {"gantt_chart", std::move(gantt_json)},
            {"completed_processes", std::move(completed_json)},
            {
                "metrics",
                {
                    {"total_time", result.metrics.total_time},
                    {"cpu_busy_time", result.metrics.cpu_busy_time},
                    {"cpu_idle_time", result.metrics.cpu_idle_time},
                    {"context_switches", result.metrics.context_switches},
                    {"avg_turnaround_time", result.metrics.avg_turnaround_time},
                    {"avg_waiting_time", result.metrics.avg_waiting_time},
                    {"avg_response_time", result.metrics.avg_response_time},
                    {"cpu_utilization_percent", result.metrics.cpu_utilization_percent},
                }
            },
        };
    }

    std::expected<MultiLevelQueue, std::string> from_json(const nlohmann::json& j)
    {
        try
        {
            if (!j.is_object())
            {
                return std::unexpected("Root JSON value must be an object");
            }

            const nlohmann::json* mlq_root = &j;
            if (j.contains("mlq") && j.at("mlq").is_object())
            {
                mlq_root = &j.at("mlq");
            }

            if (!mlq_root->contains("queue_levels") || !mlq_root->at("queue_levels").is_array())
            {
                return std::unexpected("Missing or invalid 'queue_levels' array in JSON");
            }

            MultiLevelQueue mlq_data;
            const auto& levels_arr = mlq_root->at("queue_levels");

            for (std::size_t idx = 0; idx < levels_arr.size(); ++idx)
            {
                const auto& lvl = levels_arr[idx];
                if (!lvl.is_object())
                {
                    return std::unexpected(std::format("queue_levels[{}] must be an object", idx));
                }
                if (!lvl.contains("priority") || !lvl.at("priority").is_number_integer())
                {
                    return std::unexpected(std::format("queue_levels[{}] missing integer 'priority'", idx));
                }
                if (!lvl.contains("name") || !lvl.at("name").is_string())
                {
                    return std::unexpected(std::format("queue_levels[{}] missing string 'name'", idx));
                }

                const int priority = lvl.at("priority").get<int>();
                const std::string name = lvl.at("name").get<std::string>();

                SchedulingPolicy policy = SchedulingPolicy::FCFS;
                if (lvl.contains("scheduling_policy"))
                {
                    if (!lvl.at("scheduling_policy").is_string())
                    {
                        return std::unexpected(
                            std::format("queue_levels[{}] 'scheduling_policy' must be a string", idx));
                    }
                    const auto parsed = parse_policy(lvl.at("scheduling_policy").get<std::string>());
                    if (!parsed.has_value())
                    {
                        return std::unexpected(std::format("queue_levels[{}] unknown scheduling_policy '{}'",
                                                           idx,
                                                           lvl.at("scheduling_policy").get<std::string>()));
                    }
                    policy = *parsed;
                }

                std::optional<int> quantum;
                if (lvl.contains("time_quantum") && !lvl.at("time_quantum").is_null())
                {
                    if (!lvl.at("time_quantum").is_number_integer())
                    {
                        return std::unexpected(std::format("queue_levels[{}] 'time_quantum' must be an integer or null",
                                                           idx));
                    }
                    quantum = lvl.at("time_quantum").get<int>();
                }

                if (auto res = mlq_data.add_queue_level(priority, name, policy, quantum); !res.has_value())
                {
                    return std::unexpected(std::format("queue_levels[{}] ('{}'): {}", idx, name, res.error()));
                }

                if (lvl.contains("processes"))
                {
                    if (!lvl.at("processes").is_array())
                    {
                        return std::unexpected(std::format("queue_levels[{}] 'processes' must be an array", idx));
                    }
                    const auto& procs = lvl.at("processes");
                    for (std::size_t p_idx = 0; p_idx < procs.size(); ++p_idx)
                    {
                        const auto& proc = procs[p_idx];
                        if (!proc.is_object())
                        {
                            return std::unexpected(
                                std::format("queue_levels[{}].processes[{}] must be an object", idx, p_idx));
                        }
                        if (!proc.contains("pid") || !proc.at("pid").is_number_integer() ||
                            !proc.contains("name") || !proc.at("name").is_string() ||
                            !proc.contains("burst_time") || !proc.at("burst_time").is_number_integer())
                        {
                            return std::unexpected(std::format(
                                "queue_levels[{}].processes[{}] requires integer 'pid', string 'name', and integer 'burst_time'",
                                idx,
                                p_idx));
                        }

                        const int pid = proc.at("pid").get<int>();
                        const std::string proc_name = proc.at("name").get<std::string>();
                        const int arrival_time = proc.value("arrival_time", 0);
                        const int burst_time = proc.at("burst_time").get<int>();

                        ProcessState state = ProcessState::Ready;
                        if (proc.contains("state") && proc.at("state").is_string())
                        {
                            if (const auto parsed_state = parse_state(proc.at("state").get<std::string>());
                                parsed_state.has_value())
                            {
                                state = *parsed_state;
                            }
                        }

                        ProcessControlBlock pcb(pid, proc_name, arrival_time, burst_time, state);
                        if (proc.contains("remaining_time") && proc.at("remaining_time").is_number_integer())
                        {
                            pcb.remaining_time = proc.at("remaining_time").get<int>();
                        }

                        if (auto enq = mlq_data.enqueue_process(priority, std::move(pcb)); !enq.has_value())
                        {
                            return std::unexpected(std::format(
                                "queue_levels[{}].processes[{}] ('{}'): {}", idx, p_idx, proc_name, enq.error()));
                        }
                    }
                }
            }

            return mlq_data;
        }
        catch (const std::exception& ex)
        {
            return std::unexpected(std::format("JSON parse error: {}", ex.what()));
        }
    }

    std::expected<void, std::string> export_mlq_to_json(const MultiLevelQueue& mlq_data,
                                                        const std::filesystem::path& file_path)
    {
        return write_json_file(to_json(mlq_data), file_path);
    }

    std::expected<void, std::string> export_simulation_to_json(const MultiLevelQueue& mlq_data,
                                                               const SimulationResult& result,
                                                               const std::filesystem::path& file_path)
    {
        nlohmann::json combined = {
            {"mlq", to_json(mlq_data)},
            {"simulation", to_json(result)},
        };
        return write_json_file(combined, file_path);
    }

    std::expected<MultiLevelQueue, std::string> import_mlq_from_json(const std::filesystem::path& file_path)
    {
        std::ifstream ifs(file_path);
        if (!ifs.is_open())
        {
            return std::unexpected(std::format("Failed to open JSON file for reading: '{}'", file_path.string()));
        }

        try
        {
            nlohmann::json parsed;
            ifs >> parsed;
            return from_json(parsed);
        }
        catch (const std::exception& ex)
        {
            return std::unexpected(std::format("Failed to parse JSON file '{}': {}", file_path.string(), ex.what()));
        }
    }
} // namespace mlq
