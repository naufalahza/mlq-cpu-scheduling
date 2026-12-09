#include "mlq/multi_level_queue.hpp"

#include <print>
#include <utility>

namespace mlq
{
    MultiLevelQueue::~MultiLevelQueue() noexcept
    {
        clear();
    }

    MultiLevelQueue::MultiLevelQueue(const MultiLevelQueue& other)
    {
        PriorityQueueLevel* tail = nullptr;
        for (const auto& level : other)
        {
            auto copy_node = std::make_unique<PriorityQueueLevel>(
                level.priority, level.name, level.policy, level.time_quantum);
            copy_node->ready_queue = level.ready_queue;

            PriorityQueueLevel* raw_ptr = copy_node.get();
            if (!head_)
            {
                head_ = std::move(copy_node);
                tail = raw_ptr;
            }
            else
            {
                tail->next = std::move(copy_node);
                tail = raw_ptr;
            }
            ++level_count_;
        }
    }

    MultiLevelQueue& MultiLevelQueue::operator=(const MultiLevelQueue& other)
    {
        if (this != &other)
        {
            MultiLevelQueue copy(other);
            *this = std::move(copy);
        }
        return *this;
    }

    MultiLevelQueue::MultiLevelQueue(MultiLevelQueue&& other) noexcept
        : head_(std::move(other.head_)),
          level_count_(std::exchange(other.level_count_, 0))
    {
    }

    MultiLevelQueue& MultiLevelQueue::operator=(MultiLevelQueue&& other) noexcept
    {
        if (this != &other)
        {
            clear();
            head_ = std::move(other.head_);
            level_count_ = std::exchange(other.level_count_, 0);
        }
        return *this;
    }

    std::expected<void, MlqError> MultiLevelQueue::add_queue_level(int priority,
                                                                   std::string name,
                                                                   SchedulingPolicy policy,
                                                                   std::optional<int> time_quantum)
    {
        if (priority < 1)
        {
            return std::unexpected(MlqError::InvalidPriority);
        }
        if (name.empty())
        {
            return std::unexpected(MlqError::InvalidLevelName);
        }
        if (policy == SchedulingPolicy::RoundRobin)
        {
            if (!time_quantum.has_value() || *time_quantum <= 0)
            {
                return std::unexpected(MlqError::InvalidQuantum);
            }
        }
        else
        {
            time_quantum = std::nullopt;
        }

        if (find_queue_level(priority) != nullptr)
        {
            return std::unexpected(MlqError::DuplicatePriority);
        }
        if (find_queue_level(name) != nullptr)
        {
            return std::unexpected(MlqError::DuplicateLevelName);
        }

        auto new_level = std::make_unique<PriorityQueueLevel>(priority, std::move(name), policy, time_quantum);

        if (!head_ || priority < head_->priority)
        {
            new_level->next = std::move(head_);
            head_ = std::move(new_level);
        }
        else
        {
            PriorityQueueLevel* curr = head_.get();
            while (curr->next && curr->next->priority < priority)
            {
                curr = curr->next.get();
            }
            new_level->next = std::move(curr->next);
            curr->next = std::move(new_level);
        }

        ++level_count_;
        return {};
    }

    std::expected<void, MlqError> MultiLevelQueue::remove_queue_level(const int priority)
    {
        PriorityQueueLevel* prev = nullptr;
        PriorityQueueLevel* curr = head_.get();

        while (curr != nullptr)
        {
            if (curr->priority == priority)
            {
                if (prev == nullptr)
                {
                    head_ = std::move(curr->next);
                }
                else
                {
                    prev->next = std::move(curr->next);
                }
                --level_count_;
                return {};
            }
            prev = curr;
            curr = curr->next.get();
        }

        return std::unexpected(MlqError::LevelNotFound);
    }

    std::expected<void, MlqError> MultiLevelQueue::remove_queue_level(const std::string_view name)
    {
        PriorityQueueLevel* prev = nullptr;
        PriorityQueueLevel* curr = head_.get();

        while (curr != nullptr)
        {
            if (curr->name == name)
            {
                if (prev == nullptr)
                {
                    head_ = std::move(curr->next);
                }
                else
                {
                    prev->next = std::move(curr->next);
                }
                --level_count_;
                return {};
            }
            prev = curr;
            curr = curr->next.get();
        }

        return std::unexpected(MlqError::LevelNotFound);
    }

    PriorityQueueLevel* MultiLevelQueue::find_queue_level(const LevelPriority priority) noexcept
    {
        for (PriorityQueueLevel* curr = head_.get(); curr != nullptr; curr = curr->next.get())
        {
            if (curr->priority == priority)
            {
                return curr;
            }
        }
        return nullptr;
    }

    const PriorityQueueLevel* MultiLevelQueue::find_queue_level(const LevelPriority priority) const noexcept
    {
        for (const PriorityQueueLevel* curr = head_.get(); curr != nullptr; curr = curr->next.get())
        {
            if (curr->priority == priority)
            {
                return curr;
            }
        }
        return nullptr;
    }

    PriorityQueueLevel* MultiLevelQueue::find_queue_level(const std::string_view name) noexcept
    {
        for (PriorityQueueLevel* curr = head_.get(); curr != nullptr; curr = curr->next.get())
        {
            if (curr->name == name)
            {
                return curr;
            }
        }
        return nullptr;
    }

    const PriorityQueueLevel* MultiLevelQueue::find_queue_level(const std::string_view name) const noexcept
    {
        for (const PriorityQueueLevel* curr = head_.get(); curr != nullptr; curr = curr->next.get())
        {
            if (curr->name == name)
            {
                return curr;
            }
        }
        return nullptr;
    }

    void MultiLevelQueue::print_queue_levels(std::FILE* out) const
    {
        std::println(out, "Queue Levels ({} total):", level_count_);
        if (empty())
        {
            std::println(out, "  (none)");
            return;
        }
        std::size_t idx = 1;
        for (const auto& level : *this)
        {
            std::println(out, "  {}. {}", idx++, level);
        }
    }

    std::expected<void, MlqError> MultiLevelQueue::enqueue_into_level(PriorityQueueLevel* level,
                                                                      ProcessControlBlock pcb)
    {
        if (level == nullptr)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        if (pcb.pid <= 0)
        {
            return std::unexpected(MlqError::InvalidProcessId);
        }
        if (pcb.name.empty())
        {
            return std::unexpected(MlqError::InvalidProcessName);
        }
        if (pcb.arrival_time < 0)
        {
            return std::unexpected(MlqError::InvalidArrivalTime);
        }
        if (pcb.burst_time <= 0)
        {
            return std::unexpected(MlqError::InvalidBurstTime);
        }
        if (locate_process(pcb.pid).has_value())
        {
            return std::unexpected(MlqError::DuplicateProcessId);
        }

        if (pcb.remaining_time <= 0)
        {
            pcb.remaining_time = pcb.burst_time;
        }
        if (pcb.state == ProcessState::New)
        {
            pcb.state = ProcessState::Ready;
        }

        level->ready_queue.enqueue(std::move(pcb));
        return {};
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::dequeue_from_level(PriorityQueueLevel* level)
    {
        if (level == nullptr)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        auto popped = level->ready_queue.dequeue();
        if (!popped.has_value())
        {
            return std::unexpected(MlqError::QueueEmpty);
        }
        return std::move(*popped);
    }

    std::expected<void, MlqError> MultiLevelQueue::enqueue_process(const LevelPriority level_priority,
                                                                   ProcessControlBlock pcb)
    {
        return enqueue_into_level(find_queue_level(level_priority), std::move(pcb));
    }

    std::expected<void, MlqError> MultiLevelQueue::enqueue_process(const std::string_view level_name,
                                                                   ProcessControlBlock pcb)
    {
        return enqueue_into_level(find_queue_level(level_name), std::move(pcb));
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::dequeue_process(const LevelPriority level_priority)
    {
        return dequeue_from_level(find_queue_level(level_priority));
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::dequeue_process(const std::string_view level_name)
    {
        return dequeue_from_level(find_queue_level(level_name));
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::terminate_process(
        const LevelPriority level_priority, const ProcessId pid)
    {
        auto* level = find_queue_level(level_priority);
        if (!level)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        auto extracted = level->ready_queue.extract_process(pid);
        if (!extracted.has_value())
        {
            return std::unexpected(MlqError::ProcessNotFound);
        }
        extracted->state = ProcessState::Terminated;
        return std::move(*extracted);
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::terminate_process(const LevelPriority level_priority,
        const std::string_view process_name)
    {
        auto* level = find_queue_level(level_priority);
        if (!level)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        auto extracted = level->ready_queue.extract_process(process_name);
        if (!extracted.has_value())
        {
            return std::unexpected(MlqError::ProcessNotFound);
        }
        extracted->state = ProcessState::Terminated;
        return std::move(*extracted);
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::terminate_process(const std::string_view level_name,
        const ProcessId pid)
    {
        auto* level = find_queue_level(level_name);
        if (!level)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        auto extracted = level->ready_queue.extract_process(pid);
        if (!extracted.has_value())
        {
            return std::unexpected(MlqError::ProcessNotFound);
        }
        extracted->state = ProcessState::Terminated;
        return std::move(*extracted);
    }

    std::expected<ProcessControlBlock, MlqError> MultiLevelQueue::terminate_process(const std::string_view level_name,
        const std::string_view process_name)
    {
        auto* level = find_queue_level(level_name);
        if (!level)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        auto extracted = level->ready_queue.extract_process(process_name);
        if (!extracted.has_value())
        {
            return std::unexpected(MlqError::ProcessNotFound);
        }
        extracted->state = ProcessState::Terminated;
        return std::move(*extracted);
    }

    ProcessControlBlock* MultiLevelQueue::find_process_in_level(const LevelPriority level_priority,
                                                                const ProcessId pid) noexcept
    {
        auto* level = find_queue_level(level_priority);
        return level ? level->ready_queue.find_process(pid) : nullptr;
    }

    const ProcessControlBlock* MultiLevelQueue::find_process_in_level(const LevelPriority level_priority,
                                                                      const ProcessId pid) const noexcept
    {
        const auto* level = find_queue_level(level_priority);
        return level ? level->ready_queue.find_process(pid) : nullptr;
    }

    ProcessControlBlock* MultiLevelQueue::find_process_in_level(const LevelPriority level_priority,
                                                                const std::string_view process_name) noexcept
    {
        auto* level = find_queue_level(level_priority);
        return level ? level->ready_queue.find_process(process_name) : nullptr;
    }

    const ProcessControlBlock* MultiLevelQueue::find_process_in_level(const LevelPriority level_priority,
                                                                      const std::string_view process_name) const
        noexcept
    {
        const auto* level = find_queue_level(level_priority);
        return level ? level->ready_queue.find_process(process_name) : nullptr;
    }

    ProcessControlBlock* MultiLevelQueue::find_process_in_level(const std::string_view level_name,
                                                                const ProcessId pid) noexcept
    {
        auto* level = find_queue_level(level_name);
        return level ? level->ready_queue.find_process(pid) : nullptr;
    }

    const ProcessControlBlock* MultiLevelQueue::find_process_in_level(const std::string_view level_name,
                                                                      const ProcessId pid) const noexcept
    {
        const auto* level = find_queue_level(level_name);
        return level ? level->ready_queue.find_process(pid) : nullptr;
    }

    ProcessControlBlock* MultiLevelQueue::find_process_in_level(const std::string_view level_name,
                                                                const std::string_view process_name) noexcept
    {
        auto* level = find_queue_level(level_name);
        return level ? level->ready_queue.find_process(process_name) : nullptr;
    }

    const ProcessControlBlock* MultiLevelQueue::find_process_in_level(const std::string_view level_name,
                                                                      const std::string_view process_name) const
        noexcept
    {
        const auto* level = find_queue_level(level_name);
        return level ? level->ready_queue.find_process(process_name) : nullptr;
    }

    std::optional<ProcessLocation> MultiLevelQueue::locate_process(const ProcessId pid) noexcept
    {
        for (auto& level : *this)
        {
            if (auto* pcb = level.ready_queue.find_process(pid); pcb != nullptr)
            {
                return ProcessLocation{.level_priority = level.priority, .level_name = level.name, .pcb = pcb};
            }
        }
        return std::nullopt;
    }

    std::optional<ConstProcessLocation> MultiLevelQueue::locate_process(const ProcessId pid) const noexcept
    {
        for (const auto& level : *this)
        {
            if (const auto* pcb = level.ready_queue.find_process(pid); pcb != nullptr)
            {
                return ConstProcessLocation{.level_priority = level.priority, .level_name = level.name, .pcb = pcb};
            }
        }
        return std::nullopt;
    }

    std::optional<ProcessLocation> MultiLevelQueue::locate_process(const std::string_view process_name) noexcept
    {
        for (auto& level : *this)
        {
            if (auto* pcb = level.ready_queue.find_process(process_name); pcb != nullptr)
            {
                return ProcessLocation{.level_priority = level.priority, .level_name = level.name, .pcb = pcb};
            }
        }
        return std::nullopt;
    }

    std::optional<ConstProcessLocation> MultiLevelQueue::locate_process(
        const std::string_view process_name) const noexcept
    {
        for (const auto& level : *this)
        {
            if (const auto* pcb = level.ready_queue.find_process(process_name); pcb != nullptr)
            {
                return ConstProcessLocation{.level_priority = level.priority, .level_name = level.name, .pcb = pcb};
            }
        }
        return std::nullopt;
    }

    std::expected<void, MlqError> MultiLevelQueue::print_level_processes(
        const LevelPriority level_priority, std::FILE* out) const
    {
        const auto* level = find_queue_level(level_priority);
        if (!level)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        std::println(out, "{}", *level);
        if (level->ready_queue.empty())
        {
            std::println(out, "   (empty)");
        }
        else
        {
            std::println(out, "{:v}", level->ready_queue);
        }
        return {};
    }

    std::expected<void, MlqError> MultiLevelQueue::print_level_processes(const std::string_view level_name,
                                                                         std::FILE* out) const
    {
        const auto* level = find_queue_level(level_name);
        if (!level)
        {
            return std::unexpected(MlqError::LevelNotFound);
        }
        std::println(out, "{}", *level);
        if (level->ready_queue.empty())
        {
            std::println(out, "   (empty)");
        }
        else
        {
            std::println(out, "{:v}", level->ready_queue);
        }
        return {};
    }

    void MultiLevelQueue::print_all(std::FILE* out) const
    {
        std::println(out, "{}", *this);
    }

    std::size_t MultiLevelQueue::total_process_count() const noexcept
    {
        std::size_t total = 0;
        for (const auto& level : *this)
        {
            total += level.ready_queue.size();
        }
        return total;
    }

    void MultiLevelQueue::clear() noexcept
    {
        while (head_)
        {
            head_ = std::move(head_->next);
        }
        level_count_ = 0;
    }
} // namespace mlq
