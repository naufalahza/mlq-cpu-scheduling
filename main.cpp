#include "mlq/commands.hpp"
#include "mlq/mlq_builder.hpp"
#include "mlq/mlq_scheduler.hpp"
#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"
#include "mlq/simulation_reporter.hpp"

#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>

using namespace mlq;

namespace
{
    void require_ok(const std::expected<void, MlqError>& result, std::string_view action)
    {
        if (!result.has_value())
        {
            std::println(stderr, "Error {}: {}", action, result.error());
        }
    }

    MultiLevelQueue create_default_dataset()
    {
        auto built = MultiLevelQueueBuilder{}
                         .add_level(1, "System Process", SchedulingPolicy::RoundRobin, 2)
                         .with_process(101, "init_daemon", 0, 4)
                         .with_process(102, "kernel_irq", 1, 3)
                         .add_level(2, "Interactive Process", SchedulingPolicy::RoundRobin, 4)
                         .with_process(201, "text_editor", 1, 5)
                         .with_process(202, "web_browser", 2, 6)
                         .add_level(3, "Batch Process", SchedulingPolicy::FCFS)
                         .with_process(301, "log_archiver", 0, 4)
                         .with_process(302, "backup_worker", 3, 3)
                         .add_level(4, "Background Process", SchedulingPolicy::SJF)
                         .with_process(401, "disk_indexer", 2, 5)
                         .build();

        if (!built.has_value())
        {
            std::println(stderr, "Error create_default_dataset: {}", built.error());
            return {};
        }
        return std::move(*built);
    }

    void print_section(std::string_view title)
    {
        std::println("\n============================================================");
        std::println(" {}", title);
        std::println("============================================================");
    }

    void run_automated_demo()
    {
        print_section("1. Inisialisasi Dataset Contoh (4 Parent & 7 Child)");
        MultiLevelQueue mlq_data = create_default_dataset();
        mlq_data.print_all();

        print_section("2. Operasi Parent: Print & Search Queue Level");
        mlq_data.print_queue_levels();
        if (const auto* level = mlq_data.find_queue_level("Interactive Process"))
        {
            std::println("");
            std::println(R"(find_queue_level("Interactive Process") -> ditemukan: {})", *level);
        }

        print_section("3. Operasi Child: Find Lokal, Locate Global, Print per Level");
        if (const auto* pcb = mlq_data.find_process_in_level(2, "web_browser"))
        {
            std::println(R"(find_process_in_level(2, "web_browser") -> {})", *pcb);
        }
        if (const auto loc = mlq_data.locate_process(302))
        {
            std::println("locate_process(302) -> ditemukan di Level P{} ({}): {}",
                         loc->level_priority,
                         loc->level_name,
                         *loc->pcb);
        }
        std::println("");
        std::println(R"(print_level_processes("System Process"):)");
        require_ok(mlq_data.print_level_processes("System Process"), "print_level_processes");

        print_section("4. Simulasi MLQ CPU Scheduling (GANTT Chart & Metrik OS)");
        const SimulationResult sim_result = MLQScheduler::simulate(mlq_data);
        MLQScheduler::print_report(sim_result);

        print_section("5. Operasi Delete Child (Dequeue & Terminate) dan Delete Parent");
        if (const auto deq = mlq_data.dequeue_process(1); deq.has_value())
        {
            std::println("dequeue_process(1) -> dikeluarkan FIFO: {}", *deq);
        }
        if (const auto term = mlq_data.terminate_process("Batch Process", "backup_worker"); term.has_value())
        {
            std::println(R"(terminate_process("Batch Process", "backup_worker") -> dihentikan: {})", *term);
        }
        if (const auto rem = mlq_data.remove_queue_level(4); rem.has_value())
        {
            std::println("remove_queue_level(4) -> Level 4 (Background Process) beserta child dihapus.");
        }

        std::println("\nKondisi Akhir Struktur MLQ:");
        mlq_data.print_all();
    }

    std::optional<int> read_int(std::string_view prompt)
    {
        std::print("{}", prompt);
        int value = 0;
        if (!(std::cin >> value))
        {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return std::nullopt;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        return value;
    }

    std::string read_line(std::string_view prompt)
    {
        std::print("{}", prompt);
        std::string line;
        std::getline(std::cin, line);
        return line;
    }

    std::optional<SchedulingPolicy> prompt_policy()
    {
        std::println("Pilih Kebijakan Penjadwalan:");
        std::println("  1. Round Robin");
        std::println("  2. FCFS");
        std::println("  3. SJF");
        const auto choice = read_int("Pilihan (1-3): ");
        if (!choice.has_value())
        {
            return std::nullopt;
        }
        switch (*choice)
        {
        case 1: return SchedulingPolicy::RoundRobin;
        case 2: return SchedulingPolicy::FCFS;
        case 3: return SchedulingPolicy::SJF;
        default: return std::nullopt;
        }
    }

    void print_menu(const std::size_t undo_depth)
    {
        std::println("\n==================== MLQ CPU SCHEDULER (MLL) ====================");
        std::println(" [A. Parent — Queue Level]");
        std::println("  1. Tambah Queue Level (add_queue_level)");
        std::println("  2. Hapus Queue Level  (remove_queue_level)");
        std::println("  3. Cari Queue Level   (find_queue_level)");
        std::println("  4. Tampilkan Daftar Queue Level (print_queue_levels)");
        std::println(" [B. Child — Process / PCB]");
        std::println("  5. Enqueue Proses ke Level (enqueue_process)");
        std::println("  6. Dequeue Proses FIFO     (dequeue_process)");
        std::println("  7. Terminate Proses        (terminate_process)");
        std::println("  8. Cari Proses di Level    (find_process_in_level)");
        std::println("  9. Cari Proses Global      (locate_process)");
        std::println(" 10. Tampilkan Proses per Level (print_level_processes)");
        std::println(" [C. Print, Simulasi & Design Patterns]");
        std::println(" 11. Tampilkan Keseluruhan MLQ (Ringkas / Detail)");
        std::println(" 12. Jalankan Simulasi MLQ + GANTT Chart + Metrik OS (ASCII)");
        std::println(" 13. Muat Ulang Dataset Contoh (Builder: 4 Parent, 7 Child)");
        std::println(" 14. Jalankan Demo Pengujian Manual Otomatis");
        std::println(" 15. Undo Operasi Terakhir (Command History: {})", undo_depth);
        std::println(" 16. Export Laporan Simulasi (Markdown / CSV)");
        std::println("  0. Keluar");
        std::println("=================================================================");
    }

    void run_interactive_cli()
    {
        MultiLevelQueue mlq_data = create_default_dataset();
        CommandInvoker invoker;
        const AsciiSimulationReporter ascii_reporter;
        const MarkdownSimulationReporter markdown_reporter;
        const CsvSimulationReporter csv_reporter;

        std::println("Dataset awal dimuat: {} queue level, {} proses.",
                     mlq_data.level_count(),
                     mlq_data.total_process_count());

        while (true)
        {
            print_menu(invoker.history_size());
            const auto choice_opt = read_int("Pilih menu: ");
            if (!choice_opt.has_value())
            {
                if (std::cin.eof())
                {
                    break;
                }
                std::println("Input tidak valid. Masukkan angka menu.");
                continue;
            }

            const int choice = *choice_opt;
            if (choice == 0)
            {
                std::println("Keluar dari program.");
                break;
            }

            switch (choice)
            {
            case 1:
                {
                    const auto prio = read_int("Prioritas level (>= 1, makin kecil makin tinggi): ");
                    if (!prio.has_value())
                    {
                        std::println("Prioritas tidak valid.");
                        break;
                    }
                    const std::string name = read_line("Nama queue level: ");
                    const auto policy = prompt_policy();
                    if (!policy.has_value())
                    {
                        std::println("Kebijakan tidak valid.");
                        break;
                    }
                    std::optional<int> quantum;
                    if (*policy == SchedulingPolicy::RoundRobin)
                    {
                        quantum = read_int("Time quantum (> 0): ");
                    }
                    auto cmd = std::make_unique<AddQueueLevelCommand>(
                        mlq_data, static_cast<LevelPriority>(*prio), name, *policy, quantum);
                    if (const auto res = invoker.execute(std::move(cmd)); res.has_value())
                    {
                        std::println("Queue level '{}' (P{}) berhasil ditambahkan.", name, *prio);
                    }
                    else
                    {
                        std::println("Gagal menambahkan queue level: {}", res.error());
                    }
                    break;
                }
            case 2:
                {
                    const auto prio = read_int("Prioritas level yang akan dihapus: ");
                    if (!prio.has_value())
                    {
                        std::println("Input tidak valid.");
                        break;
                    }
                    auto cmd = std::make_unique<RemoveQueueLevelCommand>(mlq_data, static_cast<LevelPriority>(*prio));
                    if (const auto res = invoker.execute(std::move(cmd)); res.has_value())
                    {
                        std::println("Queue level P{} beserta seluruh prosesnya berhasil dihapus.", *prio);
                    }
                    else
                    {
                        std::println("Gagal menghapus queue level: {}", res.error());
                    }
                    break;
                }
            case 3:
                {
                    const std::string key = read_line("Masukkan nama queue level: ");
                    if (const auto* level = mlq_data.find_queue_level(key))
                    {
                        std::println("Ditemukan: {:v}", *level);
                    }
                    else
                    {
                        std::println("Queue level '{}' tidak ditemukan.", key);
                    }
                    break;
                }
            case 4:
                {
                    mlq_data.print_queue_levels();
                    break;
                }
            case 5:
                {
                    const auto prio = read_int("Prioritas level tujuan: ");
                    const auto pid = read_int("PID proses (> 0): ");
                    const std::string name = read_line("Nama proses (PCB): ");
                    const auto arrival = read_int("Arrival Time (>= 0): ");
                    const auto burst = read_int("Burst Time (> 0): ");
                    if (!prio || !pid || !arrival || !burst)
                    {
                        std::println("Input angka tidak valid.");
                        break;
                    }
                    ProcessControlBlock pcb(*pid, name, *arrival, *burst);
                    auto cmd = std::make_unique<EnqueueProcessCommand>(
                        mlq_data, static_cast<LevelPriority>(*prio), std::move(pcb));
                    if (const auto res = invoker.execute(std::move(cmd)); res.has_value())
                    {
                        std::println("Proses '{}' (PID {}) berhasil dimasukkan ke Level P{}.", name, *pid, *prio);
                    }
                    else
                    {
                        std::println("Gagal enqueue proses: {}", res.error());
                    }
                    break;
                }
            case 6:
                {
                    const auto prio = read_int("Prioritas level untuk dequeue FIFO: ");
                    if (!prio)
                    {
                        std::println("Input tidak valid.");
                        break;
                    }
                    DequeueProcessCommand cmd(mlq_data, static_cast<LevelPriority>(*prio));
                    if (const auto res = cmd.execute(); res.has_value())
                    {
                        std::println("Proses dikeluarkan (FIFO): {}", *cmd.dequeued_process());
                    }
                    else
                    {
                        std::println("Gagal dequeue: {}", res.error());
                    }
                    break;
                }
            case 7:
                {
                    const auto prio = read_int("Prioritas level: ");
                    const auto pid = read_int("PID proses yang akan dihentikan: ");
                    if (!prio || !pid)
                    {
                        std::println("Input tidak valid.");
                        break;
                    }
                    auto cmd =
                        std::make_unique<TerminateProcessCommand>(mlq_data, static_cast<LevelPriority>(*prio), *pid);
                    const auto* raw_cmd = cmd.get();
                    if (const auto res = invoker.execute(std::move(cmd)); res.has_value())
                    {
                        std::println("Proses dihentikan: {}", *raw_cmd->terminated_process());
                    }
                    else
                    {
                        std::println("Gagal terminate proses: {}", res.error());
                    }
                    break;
                }
            case 8:
                {
                    const auto prio = read_int("Prioritas level: ");
                    const auto pid = read_int("PID proses yang dicari: ");
                    if (!prio || !pid)
                    {
                        std::println("Input tidak valid.");
                        break;
                    }
                    if (const auto* pcb = mlq_data.find_process_in_level(static_cast<LevelPriority>(*prio), *pid))
                    {
                        std::println("Ditemukan di Level P{}: {:v}", *prio, *pcb);
                    }
                    else
                    {
                        std::println("Proses PID {} tidak ditemukan di Level P{}.", *pid, *prio);
                    }
                    break;
                }
            case 9:
                {
                    const std::string proc_name = read_line("Nama proses yang dicari (global): ");
                    if (const auto loc = mlq_data.locate_process(proc_name))
                    {
                        std::println("Ditemukan di Level P{} ({}): {:v}",
                                     loc->level_priority,
                                     loc->level_name,
                                     *loc->pcb);
                    }
                    else
                    {
                        std::println("Proses '{}' tidak ditemukan di struktur MLQ.", proc_name);
                    }
                    break;
                }
            case 10:
                {
                    const auto prio = read_int("Prioritas level yang akan ditampilkan: ");
                    if (!prio)
                    {
                        std::println("Input tidak valid.");
                        break;
                    }
                    if (const auto res = mlq_data.print_level_processes(static_cast<LevelPriority>(*prio));
                        !res.has_value())
                    {
                        std::println("Gagal: {}", res.error());
                    }
                    break;
                }
            case 11:
                {
                    std::println("\n--- Tampilan Ringkas ---");
                    mlq_data.print_all();
                    std::println("\n--- Tampilan Detail ---");
                    std::println("{:v}", mlq_data);
                    break;
                }
            case 12:
                {
                    auto cmd = std::make_unique<RunSimulationCommand>(mlq_data, ascii_reporter);
                    require_ok(invoker.execute(std::move(cmd)), "RunSimulation");
                    break;
                }
            case 13:
                {
                    mlq_data = create_default_dataset();
                    invoker.clear_history();
                    std::println("Dataset contoh (4 Parent, 7 Child) berhasil dimuat ulang.");
                    mlq_data.print_all();
                    break;
                }
            case 14:
                {
                    run_automated_demo();
                    break;
                }
            case 15:
                {
                    if (const auto undone = invoker.undo_last(); undone.has_value())
                    {
                        std::println("Berhasil undo perintah: {}", *undone);
                    }
                    else
                    {
                        std::println("Tidak ada operasi yang bisa di-undo.");
                    }
                    break;
                }
            case 16:
                {
                    std::println("Pilih Format Laporan:\n  1. Markdown\n  2. CSV");
                    const auto fmt_choice = read_int("Pilihan (1-2): ");
                    if (!fmt_choice.has_value() || (*fmt_choice != 1 && *fmt_choice != 2))
                    {
                        std::println("Format tidak valid.");
                        break;
                    }
                    const ISimulationReporter& reporter = (*fmt_choice == 1)
                                                              ? static_cast<const ISimulationReporter&>(markdown_reporter)
                                                              : static_cast<const ISimulationReporter&>(csv_reporter);
                    auto cmd = std::make_unique<RunSimulationCommand>(mlq_data, reporter);
                    require_ok(invoker.execute(std::move(cmd)), "ExportSimulation");
                    break;
                }
            default:
                std::println("Pilihan menu {} tidak dikenal.", choice);
                break;
            }
        }
    }
} // namespace

int main(const int argc, char* argv[])
{
    if (argc > 1 && std::string_view(argv[1]) == "--demo")
    {
        run_automated_demo();
        return 0;
    }

    run_interactive_cli();
    return 0;
}
