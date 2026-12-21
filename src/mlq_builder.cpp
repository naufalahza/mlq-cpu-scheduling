#include "mlq/mlq_builder.hpp"

#include <utility>

namespace mlq
{
    namespace
    {
        template <typename LevelKey>
        void enqueue_into_builder(MultiLevelQueue& mlq,
                                  std::optional<MlqError>& error,
                                  LevelKey&& level_key,
                                  const ProcessId pid,
                                  std::string name,
                                  const ProcessArrivalTime arrival_time,
                                  const ProcessBurstTime burst_time,
                                  const ProcessState initial_state)
        {
            if (error.has_value())
            {
                return;
            }
            ProcessControlBlock pcb(pid, std::move(name), arrival_time, burst_time, initial_state);
            if (const auto res = mlq.enqueue_process(std::forward<LevelKey>(level_key), std::move(pcb));
                !res.has_value())
            {
                error = res.error();
            }
        }
    } // namespace

    MultiLevelQueueBuilder& MultiLevelQueueBuilder::add_level(const LevelPriority priority,
                                                              std::string name,
                                                              const SchedulingPolicy policy,
                                                              const std::optional<int> time_quantum)
    {
        if (error_.has_value())
        {
            return *this;
        }
        if (const auto res = mlq_.add_queue_level(priority, std::move(name), policy, time_quantum); !res.has_value())
        {
            error_ = res.error();
            return *this;
        }
        last_level_priority_ = priority;
        return *this;
    }

    MultiLevelQueueBuilder& MultiLevelQueueBuilder::add_process(const LevelPriority level_priority,
                                                                const ProcessId pid,
                                                                std::string name,
                                                                const ProcessArrivalTime arrival_time,
                                                                const ProcessBurstTime burst_time,
                                                                const ProcessState initial_state)
    {
        enqueue_into_builder(mlq_, error_, level_priority, pid, std::move(name), arrival_time, burst_time,
                             initial_state);
        return *this;
    }

    MultiLevelQueueBuilder& MultiLevelQueueBuilder::add_process(const std::string_view level_name,
                                                                const ProcessId pid,
                                                                std::string name,
                                                                const ProcessArrivalTime arrival_time,
                                                                const ProcessBurstTime burst_time,
                                                                const ProcessState initial_state)
    {
        enqueue_into_builder(mlq_, error_, level_name, pid, std::move(name), arrival_time, burst_time, initial_state);
        return *this;
    }

    MultiLevelQueueBuilder& MultiLevelQueueBuilder::with_process(const ProcessId pid,
                                                                 std::string name,
                                                                 const ProcessArrivalTime arrival_time,
                                                                 const ProcessBurstTime burst_time,
                                                                 const ProcessState initial_state)
    {
        if (error_.has_value())
        {
            return *this;
        }
        if (!last_level_priority_.has_value())
        {
            error_ = MlqError::LevelNotFound;
            return *this;
        }
        return add_process(*last_level_priority_, pid, std::move(name), arrival_time, burst_time, initial_state);
    }

    std::expected<MultiLevelQueue, MlqError> MultiLevelQueueBuilder::build()
    {
        if (error_.has_value())
        {
            return std::unexpected(*error_);
        }
        return std::move(mlq_);
    }
} // namespace mlq
