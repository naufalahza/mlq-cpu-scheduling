#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace mlq
{
    /**
     * @brief Fluent Builder (GoF Builder Pattern) for step-by-step construction of a MultiLevelQueue.
     *
     * Accumulates validation errors (keeping the first MlqError encountered) and returns
     * std::expected<MultiLevelQueue, MlqError> upon build().
     */
    class MultiLevelQueueBuilder
    {
    public:
        MultiLevelQueueBuilder& add_level(LevelPriority priority,
                                          std::string name,
                                          SchedulingPolicy policy = SchedulingPolicy::FCFS,
                                          std::optional<int> time_quantum = std::nullopt);

        MultiLevelQueueBuilder& add_process(LevelPriority level_priority,
                                            ProcessId pid,
                                            std::string name,
                                            ProcessArrivalTime arrival_time,
                                            ProcessBurstTime burst_time,
                                            ProcessState initial_state = ProcessState::Ready);

        MultiLevelQueueBuilder& add_process(std::string_view level_name,
                                            ProcessId pid,
                                            std::string name,
                                            ProcessArrivalTime arrival_time,
                                            ProcessBurstTime burst_time,
                                            ProcessState initial_state = ProcessState::Ready);

        /**
         * @brief Enqueues a process into the most recently added queue level.
         */
        MultiLevelQueueBuilder& with_process(ProcessId pid,
                                             std::string name,
                                             ProcessArrivalTime arrival_time,
                                             ProcessBurstTime burst_time,
                                             ProcessState initial_state = ProcessState::Ready);

        [[nodiscard]] std::expected<MultiLevelQueue, MlqError> build();

    private:
        MultiLevelQueue mlq_;
        std::optional<LevelPriority> last_level_priority_;
        std::optional<MlqError> error_;
    };
} // namespace mlq
