#include "mlq/commands.hpp"

#include <utility>

namespace mlq
{
    std::expected<void, MlqError> CommandInvoker::execute(ICommand& command) const
    {
        return command.execute();
    }

    std::expected<void, MlqError> CommandInvoker::execute(std::unique_ptr<ICommand> command) const
    {
        if (!command)
        {
            return {};
        }
        return command->execute();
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
        return mlq_.add_queue_level(priority_, level_name_, policy_, time_quantum_);
    }

    RemoveQueueLevelCommand::RemoveQueueLevelCommand(MultiLevelQueue& mlq, const LevelPriority priority)
        : mlq_(mlq), priority_(priority)
    {
    }

    std::expected<void, MlqError> RemoveQueueLevelCommand::execute()
    {
        return mlq_.remove_queue_level(priority_);
    }

    EnqueueProcessCommand::EnqueueProcessCommand(MultiLevelQueue& mlq,
                                                 const LevelPriority level_priority,
                                                 ProcessControlBlock pcb)
        : mlq_(mlq), level_priority_(level_priority), pcb_(std::move(pcb))
    {
    }

    std::expected<void, MlqError> EnqueueProcessCommand::execute()
    {
        return mlq_.enqueue_process(level_priority_, pcb_);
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
        auto res = mlq_.terminate_process(level_priority_, pid_);
        if (!res.has_value())
        {
            return std::unexpected(res.error());
        }
        terminated_ = std::move(*res);
        return {};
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
