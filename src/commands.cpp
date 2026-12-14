#include "mlq/commands.hpp"

#include <utility>

namespace mlq
{
    std::expected<void, MlqError> CommandInvoker::execute(std::unique_ptr<ICommand> command)
    {
        if (!command)
        {
            return {};
        }
        auto res = command->execute();
        if (res.has_value() && command->can_undo())
        {
            history_.push_back(std::move(command));
        }
        return res;
    }

    std::expected<std::string, MlqError> CommandInvoker::undo_last()
    {
        if (history_.empty())
        {
            return std::unexpected(MlqError::QueueEmpty);
        }
        auto cmd = std::move(history_.back());
        history_.pop_back();

        std::string cmd_name(cmd->name());
        if (auto res = cmd->undo(); !res.has_value())
        {
            return std::unexpected(res.error());
        }
        return cmd_name;
    }

    AddQueueLevelCommand::AddQueueLevelCommand(MultiLevelQueue& mlq,
                                               const LevelPriority priority,
                                               std::string level_name,
                                               const SchedulingPolicy policy,
                                               const std::optional<int> time_quantum)
        : mlq_(mlq),
          priority_(priority),
          level_name_(std::move(level_name)),
          policy_(policy),
          time_quantum_(time_quantum)
    {
    }

    std::expected<void, MlqError> AddQueueLevelCommand::execute()
    {
        auto res = mlq_.add_queue_level(priority_, level_name_, policy_, time_quantum_);
        if (res.has_value())
        {
            executed_ = true;
        }
        return res;
    }

    std::expected<void, MlqError> AddQueueLevelCommand::undo()
    {
        if (!executed_)
        {
            return {};
        }
        auto res = mlq_.remove_queue_level(priority_);
        if (res.has_value())
        {
            executed_ = false;
        }
        return res;
    }

    RemoveQueueLevelCommand::RemoveQueueLevelCommand(MultiLevelQueue& mlq, const LevelPriority priority)
        : mlq_(mlq), priority_(priority)
    {
    }

    std::expected<void, MlqError> RemoveQueueLevelCommand::execute()
    {
        const auto* level = mlq_.find_queue_level(priority_);
        if (level == nullptr)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }

        LevelSnapshot snap{
            .priority = level->priority,
            .name = level->name,
            .policy = level->policy,
            .time_quantum = level->time_quantum,
            .processes = level->ready_queue,
        };

        auto res = mlq_.remove_queue_level(priority_);
        if (res.has_value())
        {
            snapshot_ = std::move(snap);
        }
        return res;
    }

    std::expected<void, MlqError> RemoveQueueLevelCommand::undo()
    {
        if (!snapshot_.has_value())
        {
            return {};
        }

        const std::optional<int> quantum = snapshot_->time_quantum.has_value()
                                               ? std::optional<int>(static_cast<int>(*snapshot_->time_quantum))
                                               : std::nullopt;
        if (auto add_res = mlq_.add_queue_level(snapshot_->priority, snapshot_->name, snapshot_->policy, quantum);
            !add_res.has_value())
        {
            return add_res;
        }

        for (const auto& pcb : snapshot_->processes)
        {
            if (auto enq_res = mlq_.enqueue_process(snapshot_->priority, pcb); !enq_res.has_value())
            {
                return enq_res;
            }
        }
        snapshot_.reset();
        return {};
    }

    EnqueueProcessCommand::EnqueueProcessCommand(MultiLevelQueue& mlq,
                                                 const LevelPriority level_priority,
                                                 ProcessControlBlock pcb)
        : mlq_(mlq), level_priority_(level_priority), pcb_(std::move(pcb))
    {
    }

    std::expected<void, MlqError> EnqueueProcessCommand::execute()
    {
        auto res = mlq_.enqueue_process(level_priority_, pcb_);
        if (res.has_value())
        {
            executed_ = true;
        }
        return res;
    }

    std::expected<void, MlqError> EnqueueProcessCommand::undo()
    {
        if (!executed_)
        {
            return {};
        }
        auto res = mlq_.terminate_process(level_priority_, pcb_.pid);
        if (!res.has_value())
        {
            return std::unexpected(res.error());
        }
        executed_ = false;
        return {};
    }

    DequeueProcessCommand::DequeueProcessCommand(MultiLevelQueue& mlq, const LevelPriority level_priority)
        : mlq_(mlq), level_priority_(level_priority)
    {
    }

    std::expected<void, MlqError> DequeueProcessCommand::execute()
    {
        auto res = mlq_.dequeue_process(level_priority_);
        if (!res.has_value())
        {
            return std::unexpected(res.error());
        }
        dequeued_ = std::move(*res);
        return {};
    }

    TerminateProcessCommand::TerminateProcessCommand(MultiLevelQueue& mlq,
                                                     const LevelPriority level_priority,
                                                     const ProcessId pid)
        : mlq_(mlq), level_priority_(level_priority), pid_(pid)
    {
    }

    std::expected<void, MlqError> TerminateProcessCommand::execute()
    {
        if (const auto* existing = mlq_.find_process_in_level(level_priority_, pid_); existing != nullptr)
        {
            previous_state_ = existing->state;
        }
        auto res = mlq_.terminate_process(level_priority_, pid_);
        if (!res.has_value())
        {
            return std::unexpected(res.error());
        }
        terminated_ = std::move(*res);
        return {};
    }

    std::expected<void, MlqError> TerminateProcessCommand::undo()
    {
        if (!terminated_.has_value())
        {
            return {};
        }
        ProcessControlBlock restored = *terminated_;
        restored.state = previous_state_;
        auto res = mlq_.enqueue_process(level_priority_, std::move(restored));
        if (res.has_value())
        {
            terminated_.reset();
        }
        return res;
    }

    RunSimulationCommand::RunSimulationCommand(const MultiLevelQueue& mlq,
                                               const ISimulationReporter& reporter,
                                               std::FILE* out)
        : mlq_(mlq), reporter_(reporter), out_(out)
    {
    }

    std::expected<void, MlqError> RunSimulationCommand::execute()
    {
        result_ = MLQScheduler::simulate(mlq_);
        if (out_ != nullptr)
        {
            MLQScheduler::print_report(*result_, reporter_, out_);
        }
        return {};
    }
} // namespace mlq
