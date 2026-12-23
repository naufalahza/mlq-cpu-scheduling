#include "mlq/ready_queue.hpp"

#include <utility>

namespace mlq
{
    namespace
    {
        template <typename Predicate>
        std::optional<ProcessControlBlock> extract_node_if(std::unique_ptr<ProcessNode>& head,
                                                           ProcessNode*& tail,
                                                           std::size_t& size,
                                                           Predicate&& pred)
        {
            ProcessNode* prev = nullptr;
            ProcessNode* curr = head.get();

            while (curr != nullptr)
            {
                if (pred(curr->pcb))
                {
                    std::unique_ptr<ProcessNode> removed;
                    if (prev == nullptr)
                    {
                        removed = std::move(head);
                        head = std::move(removed->next);
                        if (!head)
                        {
                            tail = nullptr;
                        }
                    }
                    else
                    {
                        removed = std::move(prev->next);
                        prev->next = std::move(removed->next);
                        if (!prev->next)
                        {
                            tail = prev;
                        }
                    }
                    --size;
                    return std::move(removed->pcb);
                }
                prev = curr;
                curr = curr->next.get();
            }
            return std::nullopt;
        }

        template <typename NodePtr, typename Predicate>
        auto* find_pcb_if(NodePtr head, Predicate&& pred) noexcept
        {
            for (auto* curr = head; curr != nullptr; curr = curr->next.get())
            {
                if (pred(curr->pcb))
                {
                    return &curr->pcb;
                }
            }
            return static_cast<decltype(&head->pcb)>(nullptr);
        }
    } // namespace

    ReadyQueue::~ReadyQueue() noexcept
    {
        clear();
    }

    ReadyQueue::ReadyQueue(const ReadyQueue& other)
    {
        for (const auto& pcb : other)
        {
            enqueue(pcb);
        }
    }

    ReadyQueue& ReadyQueue::operator=(const ReadyQueue& other)
    {
        if (this != &other)
        {
            ReadyQueue copy(other);
            *this = std::move(copy);
        }
        return *this;
    }

    ReadyQueue::ReadyQueue(ReadyQueue&& other) noexcept
        : head_(std::move(other.head_)),
          tail_(std::exchange(other.tail_, nullptr)),
          size_(std::exchange(other.size_, 0))
    {
    }

    ReadyQueue& ReadyQueue::operator=(ReadyQueue&& other) noexcept
    {
        if (this != &other)
        {
            clear();
            head_ = std::move(other.head_);
            tail_ = std::exchange(other.tail_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        return *this;
    }

    void ReadyQueue::enqueue(ProcessControlBlock pcb)
    {
        auto new_node = std::make_unique<ProcessNode>(std::move(pcb));
        ProcessNode* raw_tail = new_node.get();

        if (!head_)
        {
            head_ = std::move(new_node);
            tail_ = raw_tail;
        }
        else
        {
            tail_->next = std::move(new_node);
            tail_ = raw_tail;
        }
        ++size_;
    }

    std::optional<ProcessControlBlock> ReadyQueue::dequeue()
    {
        if (!head_)
        {
            return std::nullopt;
        }

        const auto removed = std::move(head_);
        head_ = std::move(removed->next);
        if (!head_)
        {
            tail_ = nullptr;
        }
        --size_;
        return std::move(removed->pcb);
    }

    ProcessControlBlock* ReadyQueue::front() noexcept
    {
        return head_ ? &head_->pcb : nullptr;
    }

    const ProcessControlBlock* ReadyQueue::front() const noexcept
    {
        return head_ ? &head_->pcb : nullptr;
    }

    ProcessControlBlock* ReadyQueue::back() noexcept
    {
        return tail_ ? &tail_->pcb : nullptr;
    }

    const ProcessControlBlock* ReadyQueue::back() const noexcept
    {
        return tail_ ? &tail_->pcb : nullptr;
    }

    std::optional<ProcessControlBlock> ReadyQueue::extract_process(const ProcessId pid)
    {
        return extract_node_if(head_, tail_, size_, [pid](const ProcessControlBlock& pcb) { return pcb.pid == pid; });
    }

    std::optional<ProcessControlBlock> ReadyQueue::extract_process(const std::string_view name)
    {
        return extract_node_if(head_, tail_, size_, [name](const ProcessControlBlock& pcb)
        {
            return pcb.name == name;
        });
    }

    bool ReadyQueue::remove_process(const ProcessId pid)
    {
        return extract_process(pid).has_value();
    }

    bool ReadyQueue::remove_process(const std::string_view name)
    {
        return extract_process(name).has_value();
    }

    ProcessControlBlock* ReadyQueue::find_process(const ProcessId pid) noexcept
    {
        return find_pcb_if(head_.get(), [pid](const ProcessControlBlock& pcb) { return pcb.pid == pid; });
    }

    const ProcessControlBlock* ReadyQueue::find_process(const ProcessId pid) const noexcept
    {
        return find_pcb_if(static_cast<const ProcessNode*>(head_.get()),
                           [pid](const ProcessControlBlock& pcb) { return pcb.pid == pid; });
    }

    ProcessControlBlock* ReadyQueue::find_process(const std::string_view name) noexcept
    {
        return find_pcb_if(head_.get(), [name](const ProcessControlBlock& pcb) { return pcb.name == name; });
    }

    const ProcessControlBlock* ReadyQueue::find_process(const std::string_view name) const noexcept
    {
        return find_pcb_if(static_cast<const ProcessNode*>(head_.get()),
                           [name](const ProcessControlBlock& pcb) { return pcb.name == name; });
    }

    bool ReadyQueue::contains_pid(const ProcessId pid) const noexcept
    {
        return find_process(pid) != nullptr;
    }

    void ReadyQueue::clear() noexcept
    {
        while (head_)
        {
            head_ = std::move(head_->next);
        }
        tail_ = nullptr;
        size_ = 0;
    }
} // namespace mlq
