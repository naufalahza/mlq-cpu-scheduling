#pragma once

#include "mlq/pcb.hpp"

#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ostream>
#include <string_view>

namespace mlq {

struct ProcessNode {
    ProcessControlBlock pcb;
    std::unique_ptr<ProcessNode> next;

    explicit ProcessNode(ProcessControlBlock data)
        : pcb(std::move(data)), next(nullptr) {}
};

// ADT Queue implemented manually as a Singly Linked List using std::unique_ptr
// with a non-owning tail_ observer pointer for O(1) enqueue and dequeue.
class ReadyQueue {
public:
    class ConstIterator;

    class Iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = ProcessControlBlock;
        using pointer           = ProcessControlBlock*;
        using reference         = ProcessControlBlock&;

        Iterator() noexcept = default;
        explicit Iterator(ProcessNode* node) noexcept : current_(node) {}

        [[nodiscard]] reference operator*() const noexcept { return current_->pcb; }
        [[nodiscard]] pointer operator->() const noexcept { return &current_->pcb; }

        Iterator& operator++() noexcept {
            current_ = current_->next.get();
            return *this;
        }

        Iterator operator++(int) noexcept {
            Iterator temp = *this;
            ++(*this);
            return temp;
        }

        [[nodiscard]] bool operator==(const Iterator& other) const noexcept = default;

    private:
        friend class ConstIterator;
        ProcessNode* current_{nullptr};
    };

    class ConstIterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = ProcessControlBlock;
        using pointer           = const ProcessControlBlock*;
        using reference         = const ProcessControlBlock&;

        ConstIterator() noexcept = default;
        explicit ConstIterator(const ProcessNode* node) noexcept : current_(node) {}
        ConstIterator(Iterator it) noexcept : current_(it.current_) {}

        [[nodiscard]] reference operator*() const noexcept { return current_->pcb; }
        [[nodiscard]] pointer operator->() const noexcept { return &current_->pcb; }

        ConstIterator& operator++() noexcept {
            current_ = current_->next.get();
            return *this;
        }

        ConstIterator operator++(int) noexcept {
            ConstIterator temp = *this;
            ++(*this);
            return temp;
        }

        [[nodiscard]] bool operator==(const ConstIterator& other) const noexcept = default;

    private:
        const ProcessNode* current_{nullptr};
    };

    ReadyQueue() noexcept = default;
    ~ReadyQueue() noexcept;

    ReadyQueue(const ReadyQueue& other);
    ReadyQueue& operator=(const ReadyQueue& other);

    ReadyQueue(ReadyQueue&& other) noexcept;
    ReadyQueue& operator=(ReadyQueue&& other) noexcept;

    // Core Queue ADT operations (O(1))
    void enqueue(ProcessControlBlock pcb);
    [[nodiscard]] std::optional<ProcessControlBlock> dequeue();

    [[nodiscard]] ProcessControlBlock* front() noexcept;
    [[nodiscard]] const ProcessControlBlock* front() const noexcept;
    [[nodiscard]] ProcessControlBlock* back() noexcept;
    [[nodiscard]] const ProcessControlBlock* back() const noexcept;

    // MLQ-specific child operations (O(m))
    [[nodiscard]] std::optional<ProcessControlBlock> extract_process(int pid);
    [[nodiscard]] std::optional<ProcessControlBlock> extract_process(std::string_view name);
    bool remove_process(int pid);
    bool remove_process(std::string_view name);

    [[nodiscard]] ProcessControlBlock* find_process(int pid) noexcept;
    [[nodiscard]] const ProcessControlBlock* find_process(int pid) const noexcept;
    [[nodiscard]] ProcessControlBlock* find_process(std::string_view name) noexcept;
    [[nodiscard]] const ProcessControlBlock* find_process(std::string_view name) const noexcept;
    [[nodiscard]] bool contains_pid(int pid) const noexcept;

    // Capacity & lifecycle
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    void clear() noexcept;

    // Forward iteration (compatible with range-for and std::ranges)
    [[nodiscard]] Iterator begin() noexcept { return Iterator(head_.get()); }
    [[nodiscard]] Iterator end() noexcept { return Iterator(nullptr); }
    [[nodiscard]] ConstIterator begin() const noexcept { return ConstIterator(head_.get()); }
    [[nodiscard]] ConstIterator end() const noexcept { return ConstIterator(nullptr); }
    [[nodiscard]] ConstIterator cbegin() const noexcept { return ConstIterator(head_.get()); }
    [[nodiscard]] ConstIterator cend() const noexcept { return ConstIterator(nullptr); }

private:
    std::unique_ptr<ProcessNode> head_{nullptr};
    ProcessNode* tail_{nullptr};  // Non-owning observer pointer to the last node
    std::size_t size_{0};
};

}  // namespace mlq

template <>
inline constexpr std::range_format std::format_kind<mlq::ReadyQueue> = std::range_format::disabled;

// Supports:
//   {}   -> "   -> {PCBName}" per line (matches MLQ overview format; empty string if queue is empty)
//   {:d} -> "   -> {PCB default}" per line
//   {:v} -> "   -> {PCB verbose}" per line
template <>
struct std::formatter<mlq::ReadyQueue> {
    char presentation = 's';

    constexpr auto parse(std::format_parse_context& ctx) {
        auto it = ctx.begin();
        if (it != ctx.end() && *it != '}') {
            if (*it == 's' || *it == 'v' || *it == 'd') {
                presentation = *it++;
            } else {
                throw std::format_error("Invalid format specifier for ReadyQueue (expected '', 's', 'd', or 'v')");
            }
        }
        if (it != ctx.end() && *it != '}') {
            throw std::format_error("Unexpected trailing characters in format specifier for ReadyQueue");
        }
        return it;
    }

    auto format(const mlq::ReadyQueue& queue, std::format_context& ctx) const {
        auto out = ctx.out();
        bool first = true;
        for (const auto& pcb : queue) {
            if (!first) {
                out = std::format_to(out, "\n");
            }
            first = false;
            if (presentation == 'v') {
                out = std::format_to(out, "   -> {:v}", pcb);
            } else if (presentation == 'd') {
                out = std::format_to(out, "   -> {}", pcb);
            } else {
                out = std::format_to(out, "   -> {:s}", pcb);
            }
        }
        return out;
    }
};

namespace mlq {

inline std::ostream& operator<<(std::ostream& os, const ReadyQueue& queue) {
    return os << std::format("{}", queue);
}

}  // namespace mlq
