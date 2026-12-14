#pragma once

#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"
#include "mlq/ready_queue.hpp"

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string_view>

namespace mlq
{
    /**
     * @brief Strategy interface (GoF Strategy Pattern) for intra-level CPU scheduling policies.
     *
     * Encapsulates how a queue level selects the next process, handles preemption,
     * and checks time-quantum expiration.
     */
    class ISchedulingStrategy
    {
    public:
        virtual ~ISchedulingStrategy() = default;

        [[nodiscard]] virtual SchedulingPolicy policy() const noexcept = 0;
        [[nodiscard]] virtual std::string_view name() const noexcept = 0;
        [[nodiscard]] virtual LevelTimeQuantum time_quantum() const noexcept { return std::nullopt; }

        [[nodiscard]] virtual std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const = 0;
        [[nodiscard]] virtual bool requeue_on_preempt() const noexcept = 0;
        [[nodiscard]] virtual bool is_quantum_expired(int quantum_used) const noexcept
        {
            (void)quantum_used;
            return false;
        }

        [[nodiscard]] virtual std::unique_ptr<ISchedulingStrategy> clone() const = 0;
    };

    class FCFSStrategy final : public ISchedulingStrategy
    {
    public:
        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::FCFS; }
        [[nodiscard]] std::string_view name() const noexcept override { return "FCFS"; }
        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override;
        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return false; }
        [[nodiscard]] std::unique_ptr<ISchedulingStrategy> clone() const override;
    };

    class SJFStrategy final : public ISchedulingStrategy
    {
    public:
        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::SJF; }
        [[nodiscard]] std::string_view name() const noexcept override { return "SJF"; }
        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override;
        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return false; }
        [[nodiscard]] std::unique_ptr<ISchedulingStrategy> clone() const override;
    };

    class RoundRobinStrategy final : public ISchedulingStrategy
    {
    public:
        explicit RoundRobinStrategy(std::int64_t quantum) noexcept;

        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::RoundRobin; }
        [[nodiscard]] std::string_view name() const noexcept override { return "Round Robin"; }
        [[nodiscard]] LevelTimeQuantum time_quantum() const noexcept override { return quantum_; }
        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override;
        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return true; }
        [[nodiscard]] bool is_quantum_expired(int quantum_used) const noexcept override;
        [[nodiscard]] std::unique_ptr<ISchedulingStrategy> clone() const override;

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
