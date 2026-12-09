#pragma once

#include "mlq/mlq_scheduler.hpp"
#include "mlq/multi_level_queue.hpp"

#include <nlohmann/json.hpp>

#include <expected>
#include <filesystem>
#include <string>

namespace mlq {

// In-memory JSON conversion
[[nodiscard]] nlohmann::json to_json(const MultiLevelQueue& mlq_data);
[[nodiscard]] nlohmann::json to_json(const SimulationResult& result);
[[nodiscard]] std::expected<MultiLevelQueue, std::string> from_json(const nlohmann::json& j);

// File-based JSON export & import
[[nodiscard]] std::expected<void, std::string> export_mlq_to_json(
    const MultiLevelQueue& mlq_data,
    const std::filesystem::path& file_path);

[[nodiscard]] std::expected<void, std::string> export_simulation_to_json(
    const MultiLevelQueue& mlq_data,
    const SimulationResult& result,
    const std::filesystem::path& file_path);

[[nodiscard]] std::expected<MultiLevelQueue, std::string> import_mlq_from_json(
    const std::filesystem::path& file_path);

}  // namespace mlq
