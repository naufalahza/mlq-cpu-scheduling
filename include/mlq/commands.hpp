#pragma once

#include "mlq/mlq_scheduler.hpp"
#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"
#include "mlq/simulation_reporter.hpp"

#include <cstdio>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace mlq
{
    /**
     * @brief Command interface (GoF Command Pattern) encapsulating an MLQ operation.
     */
    class ICommand
    {
    public:
        virtual ~ICommand() = default;

        [[nodiscard]] virtual std::string_view name() const noexcept = 0;
        [[nodiscard]] virtual std::expected<void, MlqError> execute() = 0;
    };

    /**
     * @brief Invoker (GoF Command Pattern) that executes MLQ commands.
     */
    class CommandInvoker
    {
    public:
        [[nodiscard]] std::expected<void, MlqError> execute(ICommand& command) const;
        [[nodiscard]] std::expected<void, MlqError> execute(std::unique_ptr<ICommand> command) const;
    };

    class AddQueueLevelCommand final : public ICommand
    {
    public:
        AddQueueLevelCommand(MultiLevelQueue& mlq,
                             LevelPriority priority,
                             std::string level_name,
                             SchedulingPolicy policy,
                             std::optional<int> time_quantum = std::nullopt);

        [[nodiscard]] std::string_view name() const noexcept override { return "AddQueueLevel"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;

    private:
        MultiLevelQueue& mlq_;
        LevelPriority priority_;
        std::string level_name_;
        SchedulingPolicy policy_;
        std::optional<int> time_quantum_;
    };

    class RemoveQueueLevelCommand final : public ICommand
    {
    public:
        RemoveQueueLevelCommand(MultiLevelQueue& mlq, LevelPriority priority);

        [[nodiscard]] std::string_view name() const noexcept override { return "RemoveQueueLevel"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;

    private:
        MultiLevelQueue& mlq_;
        LevelPriority priority_;
    };

    class EnqueueProcessCommand final : public ICommand
    {
    public:
        EnqueueProcessCommand(MultiLevelQueue& mlq, LevelPriority level_priority, ProcessControlBlock pcb);

        [[nodiscard]] std::string_view name() const noexcept override { return "EnqueueProcess"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;

    private:
        MultiLevelQueue& mlq_;
        LevelPriority level_priority_;
        ProcessControlBlock pcb_;
    };

    class DequeueProcessCommand final : public ICommand
    {
    public:
        DequeueProcessCommand(MultiLevelQueue& mlq, LevelPriority level_priority);

        [[nodiscard]] std::string_view name() const noexcept override { return "DequeueProcess"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;
        [[nodiscard]] const std::optional<ProcessControlBlock>& dequeued_process() const noexcept { return dequeued_; }

    private:
        MultiLevelQueue& mlq_;
        LevelPriority level_priority_;
        std::optional<ProcessControlBlock> dequeued_;
    };

    class TerminateProcessCommand final : public ICommand
    {
    public:
        TerminateProcessCommand(MultiLevelQueue& mlq, LevelPriority level_priority, ProcessId pid);

        [[nodiscard]] std::string_view name() const noexcept override { return "TerminateProcess"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;
        [[nodiscard]] const std::optional<ProcessControlBlock>& terminated_process() const noexcept
        {
            return terminated_;
        }

    private:
        MultiLevelQueue& mlq_;
        LevelPriority level_priority_;
        ProcessId pid_;
        std::optional<ProcessControlBlock> terminated_;
    };

    class RunSimulationCommand final : public ICommand
    {
    public:
        RunSimulationCommand(const MultiLevelQueue& mlq,
                             const ISimulationReporter& reporter,
                             std::FILE* out = stdout);

        [[nodiscard]] std::string_view name() const noexcept override { return "RunSimulation"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;
        [[nodiscard]] const std::optional<SimulationResult>& result() const noexcept { return result_; }

    private:
        const MultiLevelQueue& mlq_;
        const ISimulationReporter& reporter_;
        std::FILE* out_;
        std::optional<SimulationResult> result_;
    };
} // namespace mlq
