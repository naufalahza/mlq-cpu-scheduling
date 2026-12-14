#include "mlq/commands.hpp"
#include "mlq/mlq_builder.hpp"
#include "mlq/mlq_scheduler.hpp"
#include "mlq/scheduler_observer.hpp"
#include "mlq/scheduling_strategy.hpp"
#include "mlq/simulation_reporter.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>

using namespace mlq;

namespace
{
    // Custom strategy (Longest Job First) to verify Open/Closed extensibility via Strategy + Factory Method
    class LongestJobFirstStrategy final : public ISchedulingStrategy
    {
    public:
        [[nodiscard]] SchedulingPolicy policy() const noexcept override { return SchedulingPolicy::SJF; }
        [[nodiscard]] std::string_view name() const noexcept override { return "LJF"; }

        [[nodiscard]] std::optional<ProcessControlBlock> pick_next(ReadyQueue& queue) const override
        {
            if (queue.empty())
            {
                return std::nullopt;
            }
            const ProcessControlBlock* longest = nullptr;
            for (const auto& candidate : queue)
            {
                if (longest == nullptr || candidate.remaining_time > longest->remaining_time)
                {
                    longest = &candidate;
                }
            }
            return queue.extract_process(longest->pid);
        }

        [[nodiscard]] bool requeue_on_preempt() const noexcept override { return false; }

        [[nodiscard]] std::unique_ptr<ISchedulingStrategy> clone() const override
        {
            return std::make_unique<LongestJobFirstStrategy>(*this);
        }
    };

    class CustomLjfFactory final : public ISchedulingStrategyFactory
    {
    public:
        [[nodiscard]] std::expected<std::unique_ptr<ISchedulingStrategy>, MlqError> create(
            const SchedulingPolicy policy,
            const LevelTimeQuantum time_quantum) const override
        {
            if (policy == SchedulingPolicy::SJF)
            {
                return std::make_unique<LongestJobFirstStrategy>();
            }
            return DefaultSchedulingStrategyFactory{}.create(policy, time_quantum);
        }
    };
} // namespace

TEST(DesignPatternsTest, StrategyFactoryCreatesBuiltInAndValidatesQuantum)
{
    const DefaultSchedulingStrategyFactory factory;

    const auto rr = factory.create(SchedulingPolicy::RoundRobin, 3);
    ASSERT_TRUE(rr.has_value());
    EXPECT_EQ((*rr)->policy(), SchedulingPolicy::RoundRobin);
    EXPECT_EQ((*rr)->time_quantum(), 3);
    EXPECT_TRUE((*rr)->requeue_on_preempt());
    EXPECT_FALSE((*rr)->is_quantum_expired(2));
    EXPECT_TRUE((*rr)->is_quantum_expired(3));

    EXPECT_EQ(factory.create(SchedulingPolicy::RoundRobin, std::nullopt).error(), MlqError::InvalidQuantum);
    EXPECT_EQ(factory.create(SchedulingPolicy::RoundRobin, 0).error(), MlqError::InvalidQuantum);

    const auto fcfs = factory.create(SchedulingPolicy::FCFS);
    ASSERT_TRUE(fcfs.has_value());
    EXPECT_EQ((*fcfs)->policy(), SchedulingPolicy::FCFS);
    EXPECT_FALSE((*fcfs)->requeue_on_preempt());

    const auto sjf = factory.create(SchedulingPolicy::SJF);
    ASSERT_TRUE(sjf.has_value());
    EXPECT_EQ((*sjf)->policy(), SchedulingPolicy::SJF);
}

TEST(DesignPatternsTest, CustomStrategyFactoryInjectedIntoScheduler)
{
    auto built = MultiLevelQueueBuilder{}
                     .add_level(1, "Batch", SchedulingPolicy::SJF)
                     .with_process(1, "short_job", 0, 2)
                     .with_process(2, "long_job", 0, 6)
                     .build();
    ASSERT_TRUE(built.has_value());

    const CustomLjfFactory custom_factory;
    const MLQScheduler scheduler(&custom_factory);
    const auto result = scheduler.run(*built);

    ASSERT_EQ(result.gantt_chart.size(), 2u);
    EXPECT_EQ(result.gantt_chart[0].process_name, "long_job");
    EXPECT_EQ(result.gantt_chart[1].process_name, "short_job");
}

TEST(DesignPatternsTest, ObserverReceivesSimulationLifecycleEvents)
{
    auto built = MultiLevelQueueBuilder{}
                     .add_level(1, "System", SchedulingPolicy::RoundRobin, 2)
                     .with_process(1, "P1", 1, 3)
                     .with_process(2, "P2", 1, 2)
                     .build();
    ASSERT_TRUE(built.has_value());

    TraceLogObserver trace;
    MLQScheduler scheduler;
    scheduler.add_observer(&trace);

    const auto result = scheduler.run(*built);
    EXPECT_EQ(result.metrics.cpu_idle_time, 1);
    ASSERT_FALSE(trace.entries().empty());

    bool saw_idle = false;
    bool saw_admit = false;
    bool saw_preempt = false;
    bool saw_complete = false;
    for (const auto& entry : trace.entries())
    {
        if (entry.find("CPU IDLE") != std::string::npos) saw_idle = true;
        if (entry.find("ADMIT") != std::string::npos) saw_admit = true;
        if (entry.find("PREEMPT") != std::string::npos) saw_preempt = true;
        if (entry.find("COMPLETE") != std::string::npos) saw_complete = true;
    }
    EXPECT_TRUE(saw_idle);
    EXPECT_TRUE(saw_admit);
    EXPECT_TRUE(saw_preempt);
    EXPECT_TRUE(saw_complete);

    // Removing observer stops further collection
    scheduler.remove_observer(&trace);
    const auto prev_count = trace.entries().size();
    (void)scheduler.run(*built);
    EXPECT_EQ(trace.entries().size(), prev_count);
}

TEST(DesignPatternsTest, ReporterStrategiesRenderMultipleFormats)
{
    auto built = MultiLevelQueueBuilder{}
                     .add_level(1, "System", SchedulingPolicy::FCFS)
                     .with_process(10, "init", 0, 4)
                     .build();
    ASSERT_TRUE(built.has_value());

    const auto result = MLQScheduler::simulate(*built);

    const AsciiSimulationReporter ascii;
    const MarkdownSimulationReporter markdown;
    const CsvSimulationReporter csv;

    EXPECT_NE(ascii.render_report(result).find("GANTT Chart:"), std::string::npos);
    EXPECT_NE(markdown.render_report(result).find("| PID | Process |"), std::string::npos);
    EXPECT_NE(csv.render_report(result).find("pid,process_name,level_priority"), std::string::npos);
    EXPECT_NE(csv.render_metrics_table(result).find("10,init,1,System,0,4,0,4,4,0,0"), std::string::npos);
}

TEST(DesignPatternsTest, BuilderConstructsValidMlqAndPropagatesFirstError)
{
    auto ok = MultiLevelQueueBuilder{}
                  .add_level(1, "System", SchedulingPolicy::RoundRobin, 2)
                  .with_process(1, "init", 0, 3)
                  .add_level(2, "Batch", SchedulingPolicy::FCFS)
                  .add_process("Batch", 2, "worker", 1, 5)
                  .build();
    ASSERT_TRUE(ok.has_value());
    EXPECT_EQ(ok->level_count(), 2u);
    EXPECT_EQ(ok->total_process_count(), 2u);

    auto err_no_level = MultiLevelQueueBuilder{}
                            .with_process(1, "orphan", 0, 3)
                            .build();
    ASSERT_FALSE(err_no_level.has_value());
    EXPECT_EQ(err_no_level.error(), MlqError::LevelNotFound);

    auto err_bad_quantum = MultiLevelQueueBuilder{}
                               .add_level(1, "BadRR", SchedulingPolicy::RoundRobin, 0)
                               .with_process(1, "p1", 0, 3)
                               .build();
    ASSERT_FALSE(err_bad_quantum.has_value());
    EXPECT_EQ(err_bad_quantum.error(), MlqError::InvalidQuantum);
}

TEST(DesignPatternsTest, CommandPatternExecutesAndUndoesOperations)
{
    MultiLevelQueue mlq_data;
    CommandInvoker invoker;

    ASSERT_TRUE(invoker.execute(
        std::make_unique<AddQueueLevelCommand>(mlq_data, 1, "System", SchedulingPolicy::RoundRobin, 2)).has_value());
    ASSERT_TRUE(invoker.execute(
        std::make_unique<EnqueueProcessCommand>(mlq_data, 1, ProcessControlBlock(101, "init", 0, 4))).has_value());
    ASSERT_TRUE(invoker.execute(
        std::make_unique<TerminateProcessCommand>(mlq_data, 1, 101)).has_value());

    EXPECT_EQ(mlq_data.total_process_count(), 0u);
    EXPECT_EQ(invoker.history_size(), 3u);

    // Undo terminate -> restores PID 101
    auto u1 = invoker.undo_last();
    ASSERT_TRUE(u1.has_value());
    EXPECT_EQ(*u1, "TerminateProcess");
    EXPECT_EQ(mlq_data.total_process_count(), 1u);
    ASSERT_NE(mlq_data.find_process_in_level(1, 101), nullptr);

    // Remove level -> then undo restores level and its process
    ASSERT_TRUE(invoker.execute(std::make_unique<RemoveQueueLevelCommand>(mlq_data, 1)).has_value());
    EXPECT_EQ(mlq_data.level_count(), 0u);

    auto u2 = invoker.undo_last();
    ASSERT_TRUE(u2.has_value());
    EXPECT_EQ(*u2, "RemoveQueueLevel");
    EXPECT_EQ(mlq_data.level_count(), 1u);
    EXPECT_EQ(mlq_data.total_process_count(), 1u);

    // Undo enqueue -> removes PID 101
    ASSERT_TRUE(invoker.undo_last().has_value());
    EXPECT_EQ(mlq_data.total_process_count(), 0u);

    // Undo add level -> removes level 1
    ASSERT_TRUE(invoker.undo_last().has_value());
    EXPECT_EQ(mlq_data.level_count(), 0u);
    EXPECT_FALSE(invoker.can_undo());
}
