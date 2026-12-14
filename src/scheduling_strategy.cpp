#include "mlq/scheduling_strategy.hpp"

#include <memory>

namespace mlq
{
    std::optional<ProcessControlBlock> FCFSStrategy::pick_next(ReadyQueue& queue) const
    {
        return queue.dequeue();
    }

    std::unique_ptr<ISchedulingStrategy> FCFSStrategy::clone() const
    {
        return std::make_unique<FCFSStrategy>(*this);
    }

    std::optional<ProcessControlBlock> SJFStrategy::pick_next(ReadyQueue& queue) const
    {
        if (queue.empty())
        {
            return std::nullopt;
        }

        const ProcessControlBlock* best = nullptr;
        for (const auto& candidate : queue)
        {
            if (best == nullptr || candidate.remaining_time < best->remaining_time ||
                (candidate.remaining_time == best->remaining_time && candidate.arrival_time < best->arrival_time))
            {
                best = &candidate;
            }
        }
        return queue.extract_process(best->pid);
    }

    std::unique_ptr<ISchedulingStrategy> SJFStrategy::clone() const
    {
        return std::make_unique<SJFStrategy>(*this);
    }

    RoundRobinStrategy::RoundRobinStrategy(const std::int64_t quantum) noexcept
        : quantum_(quantum)
    {
    }

    std::optional<ProcessControlBlock> RoundRobinStrategy::pick_next(ReadyQueue& queue) const
    {
        return queue.dequeue();
    }

    bool RoundRobinStrategy::is_quantum_expired(const int quantum_used) const noexcept
    {
        return quantum_used >= quantum_;
    }

    std::unique_ptr<ISchedulingStrategy> RoundRobinStrategy::clone() const
    {
        return std::make_unique<RoundRobinStrategy>(*this);
    }

    std::expected<std::unique_ptr<ISchedulingStrategy>, MlqError> DefaultSchedulingStrategyFactory::create(
        const SchedulingPolicy policy,
        const LevelTimeQuantum time_quantum) const
    {
        switch (policy)
        {
        case SchedulingPolicy::RoundRobin:
            if (!time_quantum.has_value() || *time_quantum <= 0)
            {
                return std::unexpected(MlqError::InvalidQuantum);
            }
            return std::make_unique<RoundRobinStrategy>(*time_quantum);

        case SchedulingPolicy::FCFS:
            return std::make_unique<FCFSStrategy>();

        case SchedulingPolicy::SJF:
            return std::make_unique<SJFStrategy>();
        }

        return std::unexpected(MlqError::InvalidQuantum);
    }
} // namespace mlq
