#pragma once

#include "mlq/pcb.hpp"

#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ostream>
#include <string_view>
#include <type_traits>

namespace mlq
{
    struct ProcessNode
    {
        ProcessControlBlock pcb;
        std::unique_ptr<ProcessNode> next;

        explicit ProcessNode(ProcessControlBlock data)
            : pcb(std::move(data)), next(nullptr)
        {
        }
    };

    class ReadyQueue
    {
    public:
        template <bool IsConst>
        class IteratorImpl
        {
        public:
            using iterator_category = std::forward_iterator_tag;
            using difference_type = std::ptrdiff_t;
            using value_type = ProcessControlBlock;
            using pointer = std::conditional_t<IsConst, const ProcessControlBlock*, ProcessControlBlock*>;
            using reference = std::conditional_t<IsConst, const ProcessControlBlock&, ProcessControlBlock&>;

            IteratorImpl() noexcept = default;

            explicit IteratorImpl(std::conditional_t<IsConst, const ProcessNode*, ProcessNode*> node) noexcept
                : current_(node)
            {
            }

            template <bool OtherConst>
                requires (IsConst && !OtherConst)
            explicit IteratorImpl(const IteratorImpl<OtherConst>& other) noexcept
                : current_(other.current_)
            {
            }

            [[nodiscard]] reference operator*() const noexcept { return current_->pcb; }
            [[nodiscard]] pointer operator->() const noexcept { return &current_->pcb; }

            IteratorImpl& operator++() noexcept
            {
                current_ = current_->next.get();
                return *this;
            }

            IteratorImpl operator++(int) noexcept
            {
                const IteratorImpl temp = *this;
                ++(*this);
                return temp;
            }

            [[nodiscard]] bool operator==(const IteratorImpl& other) const noexcept = default;

        private:
            friend class IteratorImpl<true>;
            std::conditional_t<IsConst, const ProcessNode*, ProcessNode*> current_{nullptr};
        };

        using Iterator = IteratorImpl<false>;
        using ConstIterator = IteratorImpl<true>;

        ReadyQueue() noexcept = default;
        ~ReadyQueue() noexcept;

        ReadyQueue(const ReadyQueue& other);
        ReadyQueue& operator=(const ReadyQueue& other);

        ReadyQueue(ReadyQueue&& other) noexcept;
        ReadyQueue& operator=(ReadyQueue&& other) noexcept;

        void enqueue(ProcessControlBlock pcb);
        [[nodiscard]] std::optional<ProcessControlBlock> dequeue();

        [[nodiscard]] ProcessControlBlock* front() noexcept;
        [[nodiscard]] const ProcessControlBlock* front() const noexcept;
        [[nodiscard]] ProcessControlBlock* back() noexcept;
        [[nodiscard]] const ProcessControlBlock* back() const noexcept;

        [[nodiscard]] std::optional<ProcessControlBlock> extract_process(ProcessId pid);
        [[nodiscard]] std::optional<ProcessControlBlock> extract_process(std::string_view name);
        bool remove_process(ProcessId pid);
        bool remove_process(std::string_view name);

        [[nodiscard]] ProcessControlBlock* find_process(ProcessId pid) noexcept;
        [[nodiscard]] const ProcessControlBlock* find_process(ProcessId pid) const noexcept;
        [[nodiscard]] ProcessControlBlock* find_process(std::string_view name) noexcept;
        [[nodiscard]] const ProcessControlBlock* find_process(std::string_view name) const noexcept;
        [[nodiscard]] bool contains_pid(ProcessId pid) const noexcept;

        [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
        [[nodiscard]] std::size_t size() const noexcept { return size_; }
        void clear() noexcept;

        [[nodiscard]] Iterator begin() noexcept { return Iterator(head_.get()); }
        [[nodiscard]] Iterator end() noexcept { return Iterator(nullptr); } // NOLINT(readability-convert-member-functions-to-static)
        [[nodiscard]] ConstIterator begin() const noexcept { return ConstIterator(head_.get()); }
        [[nodiscard]] ConstIterator end() const noexcept { return ConstIterator(nullptr); } // NOLINT(readability-convert-member-functions-to-static)
        [[nodiscard]] ConstIterator cbegin() const noexcept { return ConstIterator(head_.get()); }
        [[nodiscard]] ConstIterator cend() const noexcept { return ConstIterator(nullptr); } // NOLINT(readability-convert-member-functions-to-static)

    private:
        std::unique_ptr<ProcessNode> head_{nullptr};
        ProcessNode* tail_{nullptr};
        std::size_t size_{0};
    };
} // namespace mlq

template <>
inline constexpr auto std::format_kind<mlq::ReadyQueue> = std::range_format::disabled;

//   {}   -> "   -> {PCBName}" per line (matches MLQ overview format; empty string if queue is empty)
//   {:d} -> "   -> {PCB default}" per line
//   {:v} -> "   -> {PCB verbose}" per line
template <>
struct std::formatter<mlq::ReadyQueue>
{
    char presentation = 's';

    constexpr auto parse(const std::format_parse_context& ctx)
    {
        return mlq::detail::parse_presentation(
            ctx,
            presentation,
            "svd",
            "Invalid format specifier for ReadyQueue (expected '', 's', 'd', or 'v')",
            "Unexpected trailing characters in format specifier for ReadyQueue");
    }

    auto format(const mlq::ReadyQueue& queue, std::format_context& ctx) const
    {
        auto out = ctx.out();
        bool first = true;
        for (const auto& pcb : queue)
        {
            if (!first)
            {
                out = std::format_to(out, "\n");
            }
            first = false;
            if (presentation == 'v')
            {
                out = std::format_to(out, "   -> {:v}", pcb);
            }
            else if (presentation == 'd')
            {
                out = std::format_to(out, "   -> {}", pcb);
            }
            else
            {
                out = std::format_to(out, "   -> {:s}", pcb);
            }
        }
        return out;
    }
};

namespace mlq
{
    inline std::ostream& operator<<(std::ostream& os, const ReadyQueue& queue)
    {
        return os << std::format("{}", queue);
    }
} // namespace mlq
