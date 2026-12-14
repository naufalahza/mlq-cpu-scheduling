#pragma once

#include "mlq/mlq_scheduler.hpp"
#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"
#include "mlq/simulation_reporter.hpp"

#include <cstddef>
#include <cstdio>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mlq
{
    /**
     * @brief Command interface (GoF Command Pattern) encapsulating an MLQ operation with optional Undo support.
     */
    class ICommand
    {
    public:
        virtual ~ICommand() = default;

        [[nodiscard]] virtual std::string_view name() const noexcept = 0;
        [[nodiscard]] virtual std::expected<void, MlqError> execute() = 0;
        [[nodiscard]] virtual bool can_undo() const noexcept { return false; }
        [[nodiscard]] virtual std::expected<void, MlqError> undo() { return {}; }
    };

    /**
     * @brief Invoker (GoF Command Pattern) that executes commands and maintains an undo history stack.
     */
    class CommandInvoker
    {
    public:
        [[nodiscard]] std::expected<void, MlqError> execute(std::unique_ptr<ICommand> command);
        [[nodiscard]] bool can_undo() const noexcept { return !history_.empty(); }
        [[nodiscard]] std::expected<std::string, MlqError> undo_last();
        [[nodiscard]] std::size_t history_size() const noexcept { return history_.size(); }
        void clear_history() noexcept { history_.clear(); }

    private:
        std::vector<std::unique_ptr<ICommand>> history_;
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
        [[nodiscard]] bool can_undo() const noexcept override { return executed_; }
        [[nodiscard]] std::expected<void, MlqError> undo() override;

    private:
        MultiLevelQueue& mlq_;
        LevelPriority priority_;
        std::string level_name_;
        SchedulingPolicy policy_;
        std::optional<int> time_quantum_;
        bool executed_{false};
    };

    class RemoveQueueLevelCommand final : public ICommand
    {
    public:
        RemoveQueueLevelCommand(MultiLevelQueue& mlq, LevelPriority priority);

        [[nodiscard]] std::string_view name() const noexcept override { return "RemoveQueueLevel"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;
        [[nodiscard]] bool can_undo() const noexcept override { return snapshot_.has_value(); }
        [[nodiscard]] std::expected<void, MlqError> undo() override;

    private:
        struct LevelSnapshot
        {
            LevelPriority priority{};
            std::string name;
            SchedulingPolicy policy{SchedulingPolicy::FCFS};
            LevelTimeQuantum time_quantum;
            ReadyQueue processes;
        };

        MultiLevelQueue& mlq_;
        LevelPriority priority_;
        std::optional<LevelSnapshot> snapshot_;
    };

    class EnqueueProcessCommand final : public ICommand
    {
    public:
        EnqueueProcessCommand(MultiLevelQueue& mlq, LevelPriority level_priority, ProcessControlBlock pcb);

        [[nodiscard]] std::string_view name() const noexcept override { return "EnqueueProcess"; }
        [[nodiscard]] std::expected<void, MlqError> execute() override;
        [[nodiscard]] bool can_undo() const noexcept override { return executed_; }
        [[nodiscard]] std::expected<void, MlqError> undo() override;

    private:
        MultiLevelQueue& mlq_;
        LevelPriority level_priority_;
        ProcessControlBlock pcb_;
        bool executed_{false};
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
        [[nodiscard]] bool can_undo() const noexcept override { return terminated_.has_value(); }
        [[nodiscard]] std::expected<void, MlqError> undo() override;
        [[nodiscard]] const std::optional<ProcessControlBlock>& terminated_process() const noexcept
        {
            return terminated_;
        }

    private:
        MultiLevelQueue& mlq_;
        LevelPriority level_priority_;
        ProcessId pid_;
        std::optional<ProcessControlBlock> terminated_;
        ProcessState previous_state_{ProcessState::Ready};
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
