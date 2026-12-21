#pragma once

#include <cstdint>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace mlq
{
    enum class ProcessState
    {
        New,
        Ready,
        Running,
        Terminated
    };

    enum class SchedulingPolicy
    {
        RoundRobin,
        FCFS,
        SJF
    };

    [[nodiscard]] constexpr std::string_view to_string(const ProcessState state) noexcept
    {
        switch (state)
        {
        case ProcessState::New: return "New";
        case ProcessState::Ready: return "Ready";
        case ProcessState::Running: return "Running";
        case ProcessState::Terminated: return "Terminated";
        }
        return "Unknown";
    }

    [[nodiscard]] constexpr std::string_view to_string(const SchedulingPolicy policy) noexcept
    {
        switch (policy)
        {
        case SchedulingPolicy::RoundRobin: return "Round Robin";
        case SchedulingPolicy::FCFS: return "FCFS";
        case SchedulingPolicy::SJF: return "SJF";
        }
        return "Unknown";
    }

    using ProcessId = std::int64_t;
    using ProcessArrivalTime = std::int64_t;
    using ProcessBurstTime = std::int64_t;
    using ProcessRemainingTime = std::int64_t;

    using ProcessStartTime = std::optional<std::int64_t>;
    using ProcessCompletionTime = std::optional<std::int64_t>;

    struct ProcessControlBlock
    {
        ProcessId pid{};
        std::string name;
        ProcessArrivalTime arrival_time{};
        ProcessBurstTime burst_time{};
        ProcessRemainingTime remaining_time{};
        ProcessState state{ProcessState::New};
        ProcessStartTime start_time;
        ProcessCompletionTime completion_time;

        ProcessControlBlock() = default;

        ProcessControlBlock(const ProcessId pid_val,
                            std::string name_val,
                            const ProcessArrivalTime arrival_val,
                            const ProcessBurstTime burst_val,
                            const ProcessState initial_state = ProcessState::Ready)
            : pid(pid_val),
              name(std::move(name_val)),
              arrival_time(arrival_val),
              burst_time(burst_val),
              remaining_time(burst_val),
              state(initial_state)
        {
        }

        [[nodiscard]] bool is_completed() const noexcept
        {
            return remaining_time <= 0;
        }

        [[nodiscard]] std::optional<std::int64_t> turnaround_time() const noexcept
        {
            if (!completion_time.has_value())
            {
                return std::nullopt;
            }
            return *completion_time - arrival_time;
        }

        [[nodiscard]] std::optional<std::int64_t> waiting_time() const noexcept
        {
            const auto tat = turnaround_time();
            if (!tat.has_value())
            {
                return std::nullopt;
            }
            return *tat - burst_time;
        }

        [[nodiscard]] std::optional<std::int64_t> response_time() const noexcept
        {
            if (!start_time.has_value())
            {
                return std::nullopt;
            }
            return *start_time - arrival_time;
        }

        [[nodiscard]] bool operator==(const ProcessControlBlock&) const = default;
    };

    inline std::ostream& operator<<(std::ostream& os, const ProcessState state)
    {
        return os << to_string(state);
    }

    inline std::ostream& operator<<(std::ostream& os, const SchedulingPolicy policy)
    {
        return os << to_string(policy);
    }

    namespace detail
    {
        constexpr auto parse_presentation(const std::format_parse_context& ctx,
                                          char& presentation,
                                          const std::string_view allowed,
                                          const char* invalid_msg,
                                          const char* trailing_msg)
        {
            auto it = ctx.begin();
            if (it != ctx.end() && *it != '}')
            {
                if (allowed.find(*it) != std::string_view::npos)
                {
                    presentation = *it++;
                }
                else
                {
                    throw std::format_error(invalid_msg);
                }
            }
            if (it != ctx.end() && *it != '}')
            {
                throw std::format_error(trailing_msg);
            }
            return it;
        }
    } // namespace detail
} // namespace mlq

template <>
struct std::formatter<mlq::ProcessState> : std::formatter<std::string_view>
{
    auto format(const mlq::ProcessState state, std::format_context& ctx) const
    {
        return std::formatter<std::string_view>::format(mlq::to_string(state), ctx);
    }
};

template <>
struct std::formatter<mlq::SchedulingPolicy> : std::formatter<std::string_view>
{
    auto format(const mlq::SchedulingPolicy policy, std::format_context& ctx) const
    {
        return std::formatter<std::string_view>::format(mlq::to_string(policy), ctx);
    }
};

//   {}   -> "{name} (PID: {pid}, AT: {arrival}, BT: {burst}, State: {state})"
//   {:s} -> "{name}" (short/name-only, used in overview tree)
//   {:v} -> "{name} [PID={pid}, AT={arrival}, BT={burst}, Rem={remaining}, State={state}]"
template <>
struct std::formatter<mlq::ProcessControlBlock>
{
    char presentation = 'd';

    constexpr auto parse(const std::format_parse_context& ctx)
    {
        return mlq::detail::parse_presentation(
            ctx,
            presentation,
            "svd",
            "Invalid format specifier for ProcessControlBlock (expected '', 's', 'd', or 'v')",
            "Unexpected trailing characters in format specifier for ProcessControlBlock");
    }

    auto format(const mlq::ProcessControlBlock& pcb, std::format_context& ctx) const
    {
        if (presentation == 's')
        {
            return std::format_to(ctx.out(), "{}", pcb.name);
        }
        if (presentation == 'v')
        {
            return std::format_to(ctx.out(),
                                  "{} [PID={}, AT={}, BT={}, Rem={}, State={}]",
                                  pcb.name,
                                  pcb.pid,
                                  pcb.arrival_time,
                                  pcb.burst_time,
                                  pcb.remaining_time,
                                  pcb.state);
        }
        return std::format_to(ctx.out(),
                              "{} (PID: {}, AT: {}, BT: {}, State: {})",
                              pcb.name,
                              pcb.pid,
                              pcb.arrival_time,
                              pcb.burst_time,
                              pcb.state);
    }
};

namespace mlq
{
    inline std::ostream& operator<<(std::ostream& os, const ProcessControlBlock& pcb)
    {
        return os << std::format("{}", pcb);
    }
} // namespace mlq
