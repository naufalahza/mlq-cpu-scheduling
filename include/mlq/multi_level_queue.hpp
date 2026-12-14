#pragma once

#include "mlq/pcb.hpp"
#include "mlq/ready_queue.hpp"

#include <cstddef>
#include <cstdio>
#include <expected>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace mlq
{
    enum class MlqError
    {
        DuplicatePriority,
        DuplicateLevelName,
        DuplicateProcessId,
        InvalidPriority,
        InvalidLevelName,
        InvalidQuantum,
        InvalidProcessId,
        InvalidProcessName,
        InvalidArrivalTime,
        InvalidBurstTime,
        LevelNotFound,
        ProcessNotFound,
        QueueEmpty
    };

    [[nodiscard]] constexpr std::string_view to_string(const MlqError error) noexcept
    {
        switch (error)
        {
        case MlqError::DuplicatePriority: return "Level prioritas queue sudah ada";
        case MlqError::DuplicateLevelName: return "nama level queue sudah ada";
        case MlqError::DuplicateProcessId: return "Process ID sudah ada di MLQ";
        case MlqError::InvalidPriority: return "Level prioritas queue harus >= 1";
        case MlqError::InvalidLevelName: return "nama level queue tidak boleh kosong";
        case MlqError::InvalidQuantum: return "Round Robin policy requires time quantum > 0";
        case MlqError::InvalidProcessId: return "Process ID harus > 0";
        case MlqError::InvalidProcessName: return "Nama process tidak boleh kosong";
        case MlqError::InvalidArrivalTime: return "Arrival time must be >= 0";
        case MlqError::InvalidBurstTime: return "Burst time must be > 0";
        case MlqError::LevelNotFound: return "Queue level not found";
        case MlqError::ProcessNotFound: return "Process not found";
        case MlqError::QueueEmpty: return "Ready queue is empty";
        }
        return "Unknown MLQ error";
    }

    using LevelPriority = std::int16_t;
    using LevelName = std::string;
    using LevelTimeQuantum = std::optional<std::int64_t>;

    struct PriorityQueueLevel
    {
        LevelPriority priority{1};
        std::string name;
        SchedulingPolicy policy{SchedulingPolicy::FCFS};
        LevelTimeQuantum time_quantum;
        ReadyQueue ready_queue;
        std::unique_ptr<PriorityQueueLevel> next{nullptr};

        PriorityQueueLevel(const LevelPriority priority_val,
                           std::string name_val,
                           const SchedulingPolicy policy_val,
                           const LevelTimeQuantum quantum_val = std::nullopt)
            : priority(priority_val),
              name(std::move(name_val)),
              policy(policy_val),
              time_quantum(quantum_val)
        {
        }
    };

    struct ProcessLocation
    {
        LevelPriority level_priority{0};
        std::string level_name;
        ProcessControlBlock* pcb{nullptr};
    };

    struct ConstProcessLocation
    {
        LevelPriority level_priority{0};
        std::string level_name;
        const ProcessControlBlock* pcb{nullptr};
    };

    class MultiLevelQueue
    {
    public:
        class ConstIterator;

        class Iterator
        {
        public:
            using iterator_category = std::forward_iterator_tag;
            using difference_type = std::ptrdiff_t;
            using value_type = PriorityQueueLevel;
            using pointer = PriorityQueueLevel*;
            using reference = PriorityQueueLevel&;

            Iterator() noexcept = default;

            explicit Iterator(PriorityQueueLevel* node) noexcept : current_(node)
            {
            }

            [[nodiscard]] reference operator*() const noexcept { return *current_; }
            [[nodiscard]] pointer operator->() const noexcept { return current_; }

            Iterator& operator++() noexcept
            {
                current_ = current_->next.get();
                return *this;
            }

            Iterator operator++(int) noexcept
            {
                const Iterator temp = *this;
                ++(*this);
                return temp;
            }

            [[nodiscard]] bool operator==(const Iterator& other) const noexcept = default;

        private:
            friend class ConstIterator;
            PriorityQueueLevel* current_{nullptr};
        };

        class ConstIterator
        {
        public:
            using iterator_category = std::forward_iterator_tag;
            using difference_type = std::ptrdiff_t;
            using value_type = PriorityQueueLevel;
            using pointer = const PriorityQueueLevel*;
            using reference = const PriorityQueueLevel&;

            ConstIterator() noexcept = default;

            explicit ConstIterator(const PriorityQueueLevel* node) noexcept : current_(node)
            {
            }

            explicit ConstIterator(const Iterator it) noexcept : current_(it.current_)
            {
            }

            [[nodiscard]] reference operator*() const noexcept { return *current_; }
            [[nodiscard]] pointer operator->() const noexcept { return current_; }

            ConstIterator& operator++() noexcept
            {
                current_ = current_->next.get();
                return *this;
            }

            ConstIterator operator++(int) noexcept
            {
                const ConstIterator temp = *this;
                ++(*this);
                return temp;
            }

            [[nodiscard]] bool operator==(const ConstIterator& other) const noexcept = default;

        private:
            const PriorityQueueLevel* current_{nullptr};
        };

        MultiLevelQueue() noexcept = default;
        ~MultiLevelQueue() noexcept;

        MultiLevelQueue(const MultiLevelQueue& other);
        MultiLevelQueue& operator=(const MultiLevelQueue& other);

        MultiLevelQueue(MultiLevelQueue&& other) noexcept;
        MultiLevelQueue& operator=(MultiLevelQueue&& other) noexcept;

        [[nodiscard]] std::expected<void, MlqError> add_queue_level(
            int priority,
            std::string name,
            SchedulingPolicy policy = SchedulingPolicy::FCFS,
            std::optional<int> time_quantum = std::nullopt);

        [[nodiscard]] std::expected<void, MlqError> remove_queue_level(int priority);
        [[nodiscard]] std::expected<void, MlqError> remove_queue_level(std::string_view name);

        [[nodiscard]] PriorityQueueLevel* find_queue_level(LevelPriority priority) noexcept;
        [[nodiscard]] const PriorityQueueLevel* find_queue_level(LevelPriority priority) const noexcept;
        [[nodiscard]] PriorityQueueLevel* find_queue_level(std::string_view name) noexcept;
        [[nodiscard]] const PriorityQueueLevel* find_queue_level(std::string_view name) const noexcept;

        void print_queue_levels(std::FILE* out = stdout) const;

        [[nodiscard]] std::expected<void, MlqError> enqueue_process(LevelPriority level_priority,
                                                                    ProcessControlBlock pcb);
        [[nodiscard]] std::expected<void, MlqError> enqueue_process(std::string_view level_name,
                                                                    ProcessControlBlock pcb);

        [[nodiscard]] std::expected<ProcessControlBlock, MlqError> dequeue_process(LevelPriority level_priority);
        [[nodiscard]] std::expected<ProcessControlBlock, MlqError> dequeue_process(std::string_view level_name);

        [[nodiscard]] std::expected<ProcessControlBlock, MlqError> terminate_process(
            LevelPriority level_priority, ProcessId pid);
        [[nodiscard]] std::expected<ProcessControlBlock, MlqError> terminate_process(LevelPriority level_priority,
            std::string_view process_name);
        [[nodiscard]] std::expected<ProcessControlBlock, MlqError> terminate_process(
            std::string_view level_name, ProcessId pid);
        [[nodiscard]] std::expected<ProcessControlBlock, MlqError> terminate_process(std::string_view level_name,
            std::string_view process_name);

        [[nodiscard]] ProcessControlBlock* find_process_in_level(LevelPriority level_priority, ProcessId pid) noexcept;
        [[nodiscard]] const ProcessControlBlock* find_process_in_level(LevelPriority level_priority,
                                                                       ProcessId pid) const noexcept;
        [[nodiscard]] ProcessControlBlock* find_process_in_level(LevelPriority level_priority,
                                                                 std::string_view process_name) noexcept;
        [[nodiscard]] const ProcessControlBlock* find_process_in_level(LevelPriority level_priority,
                                                                       std::string_view process_name) const noexcept;
        [[nodiscard]] ProcessControlBlock* find_process_in_level(std::string_view level_name, ProcessId pid) noexcept;
        [[nodiscard]] const ProcessControlBlock* find_process_in_level(std::string_view level_name,
                                                                       ProcessId pid) const noexcept;
        [[nodiscard]] ProcessControlBlock* find_process_in_level(std::string_view level_name,
                                                                 std::string_view process_name) noexcept;
        [[nodiscard]] const ProcessControlBlock* find_process_in_level(std::string_view level_name,
                                                                       std::string_view process_name) const noexcept;

        [[nodiscard]] std::optional<ProcessLocation> locate_process(ProcessId pid) noexcept;
        [[nodiscard]] std::optional<ConstProcessLocation> locate_process(ProcessId pid) const noexcept;
        [[nodiscard]] std::optional<ProcessLocation> locate_process(std::string_view process_name) noexcept;
        [[nodiscard]] std::optional<ConstProcessLocation> locate_process(std::string_view process_name) const noexcept;

        [[nodiscard]] std::expected<void, MlqError> print_level_processes(LevelPriority level_priority,
                                                                          std::FILE* out = stdout) const;
        [[nodiscard]] std::expected<void, MlqError> print_level_processes(std::string_view level_name,
                                                                          std::FILE* out = stdout) const;

        void print_all(std::FILE* out = stdout) const;

        [[nodiscard]] bool empty() const noexcept { return level_count_ == 0; }
        [[nodiscard]] std::size_t level_count() const noexcept { return level_count_; }
        [[nodiscard]] std::size_t total_process_count() const noexcept;
        void clear() noexcept;

        [[nodiscard]] Iterator begin() noexcept { return Iterator(head_.get()); }
        [[nodiscard]] Iterator end() noexcept { return Iterator(nullptr); } // NOLINT(readability-convert-member-functions-to-static)
        [[nodiscard]] ConstIterator begin() const noexcept { return ConstIterator(head_.get()); }
        [[nodiscard]] ConstIterator end() const noexcept { return ConstIterator(nullptr); } // NOLINT(readability-convert-member-functions-to-static)
        [[nodiscard]] ConstIterator cbegin() const noexcept { return ConstIterator(head_.get()); }
        [[nodiscard]] static ConstIterator cend() noexcept { return ConstIterator(nullptr); }

    private:
        [[nodiscard]] std::expected<void, MlqError> enqueue_into_level(PriorityQueueLevel* level,
                                                                       ProcessControlBlock pcb);
        [[nodiscard]] static std::expected<ProcessControlBlock, MlqError> dequeue_from_level(PriorityQueueLevel* level);

        std::unique_ptr<PriorityQueueLevel> head_{nullptr};
        std::size_t level_count_{0};
    };
} // namespace mlq

template <>
struct std::formatter<mlq::MlqError> : std::formatter<std::string_view>
{
    auto format(const mlq::MlqError err, std::format_context& ctx) const
    {
        return std::formatter<std::string_view>::format(mlq::to_string(err), ctx);
    }
};

//   {}   -> "[P{priority}] {name} ({policy[, q=X]}, {count} processes)"
//   {:s} -> "{name}:"
//   {:v} -> detailed header followed by indented verbose children
template <>
struct std::formatter<mlq::PriorityQueueLevel>
{
    char presentation = 'd';

    constexpr auto parse(const std::format_parse_context& ctx)
    {
        auto it = ctx.begin();
        if (it != ctx.end() && *it != '}')
        {
            if (*it == 's' || *it == 'd' || *it == 'v')
            {
                presentation = *it++;
            }
            else
            {
                throw std::format_error(
                    "Invalid format specifier for PriorityQueueLevel (expected '', 's', 'd', or 'v')");
            }
        }
        if (it != ctx.end() && *it != '}')
        {
            throw std::format_error("Unexpected trailing characters in format specifier for PriorityQueueLevel");
        }
        return it;
    }

    auto format(const mlq::PriorityQueueLevel& level, std::format_context& ctx) const
    {
        auto out = ctx.out();
        if (presentation == 's')
        {
            return std::format_to(out, "{}:", level.name);
        }

        if (level.policy == mlq::SchedulingPolicy::RoundRobin && level.time_quantum.has_value())
        {
            out = std::format_to(out,
                                 "[P{}] {} ({}, q={}, {} process{})",
                                 level.priority,
                                 level.name,
                                 level.policy,
                                 *level.time_quantum,
                                 level.ready_queue.size(),
                                 level.ready_queue.size() == 1 ? "" : "es");
        }
        else
        {
            out = std::format_to(out,
                                 "[P{}] {} ({}, {} process{})",
                                 level.priority,
                                 level.name,
                                 level.policy,
                                 level.ready_queue.size(),
                                 level.ready_queue.size() == 1 ? "" : "es");
        }

        if (presentation == 'v' && !level.ready_queue.empty())
        {
            out = std::format_to(out, "\n{:v}", level.ready_queue);
        }
        return out;
    }
};

template <>
inline constexpr auto std::format_kind<mlq::MultiLevelQueue> = std::range_format::disabled;

//   {}   -> matches spec overview format ("Process Queue:\n\n1. System Process:\n   -> ...")
//   {:v} -> includes priority, scheduling policy, quantum, and verbose PCB details
template <>
struct std::formatter<mlq::MultiLevelQueue>
{
    char presentation = 's';

    constexpr auto parse(const std::format_parse_context& ctx)
    {
        auto it = ctx.begin();
        if (it != ctx.end() && *it != '}')
        {
            if (*it == 's' || *it == 'v')
            {
                presentation = *it++;
            }
            else
            {
                throw std::format_error("Invalid format specifier for MultiLevelQueue (expected '', 's', or 'v')");
            }
        }
        if (it != ctx.end() && *it != '}')
        {
            throw std::format_error("Unexpected trailing characters in format specifier for MultiLevelQueue");
        }
        return it;
    }

    auto format(const mlq::MultiLevelQueue& mlq_data, std::format_context& ctx) const
    {
        auto out = std::format_to(ctx.out(), "Process Queue:\n");
        if (mlq_data.empty())
        {
            return std::format_to(out, "\n(no queue levels)");
        }

        std::size_t index = 1;
        for (const auto& level : mlq_data)
        {
            if (presentation == 'v')
            {
                out = std::format_to(out, "\n{}. {:v}", index++, level);
            }
            else
            {
                out = std::format_to(out, "\n{}. {:s}", index++, level);
                if (!level.ready_queue.empty())
                {
                    out = std::format_to(out, "\n{}", level.ready_queue);
                }
            }
        }
        return out;
    }
};

namespace mlq
{
    inline std::ostream& operator<<(std::ostream& os, const MlqError err)
    {
        return os << to_string(err);
    }

    inline std::ostream& operator<<(std::ostream& os, const PriorityQueueLevel& level)
    {
        return os << std::format("{}", level);
    }

    inline std::ostream& operator<<(std::ostream& os, const MultiLevelQueue& mlq_data)
    {
        return os << std::format("{}", mlq_data);
    }
} // namespace mlq
