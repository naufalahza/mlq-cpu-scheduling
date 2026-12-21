#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"
#include "mlq/ready_queue.hpp"

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>

namespace mlq
{
    class ISchedulingStrategy
    {
    public:
        virtual ~ISchedulingStrategy() = default;

        [[nodiscard]] virtual SchedulingPolicy policy() const noexcept = 0;
        [[nodiscard]] virtual LevelTimeQuantum time_quantum() const noexcept { return std::nullopt; }

        [[nodiscard]] virtual std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const = 0;
        [[nodiscard]] virtual bool requeue_on_preempt() const noexcept = 0;
        [[nodiscard]] virtual bool is_quantum_expired(int quantum_used) const noexcept
        {
            (void)quantum_used;
            return false;
        }
    };

    class FCFSStrategy final : public ISchedulingStrategy
    {
    public:
        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::FCFS; }
        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override;
        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return false; }
    };

    class SJFStrategy final : public ISchedulingStrategy
    {
    public:
        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::SJF; }
        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override;
        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return false; }
    };

    class RoundRobinStrategy final : public ISchedulingStrategy
    {
    public:
        explicit RoundRobinStrategy(std::int64_t quantum) noexcept;

        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::RoundRobin; }
        [[nodiscard]] LevelTimeQuantum time_quantum() const noexcept override { return quantum_; }
        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override;
        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return true; }
        [[nodiscard]] bool is_quantum_expired(int quantum_used) const noexcept override;

    private:
        std::int64_t quantum_;
    };

    /**
     * @brief Abstract Creator (GoF Factory Method Pattern) for creating scheduling strategies.
     */
    class ISchedulingStrategyFactory
    {
    public:
        virtual ~ISchedulingStrategyFactory() = default;

        [[nodiscard]] virtual std::expected<std::unique_ptr<ISchedulingStrategy>, MlqError> create(
            SchedulingPolicy policy,
            LevelTimeQuantum time_quantum = std::nullopt) const = 0;
    };

    /**
     * @brief Concrete Creator that instantiates built-in RoundRobin, FCFS, and SJF strategies.
     */
    class DefaultSchedulingStrategyFactory final : public ISchedulingStrategyFactory
    {
    public:
        [[nodiscard]] std::expected<std::unique_ptr<ISchedulingStrategy>, MlqError> create(
            SchedulingPolicy policy,
            LevelTimeQuantum time_quantum = std::nullopt) const override;
    };
} // namespace mlq
