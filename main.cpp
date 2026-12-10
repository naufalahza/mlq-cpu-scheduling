#include "mlq/json_serializer.hpp"
#include "mlq/mlq_scheduler.hpp"
#include "mlq/multi_level_queue.hpp"
#include "mlq/pcb.hpp"

#include <filesystem>
#include <iostream>
#include <limits>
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
        MultiLevelQueue mlq_data;

        require_ok(mlq_data.add_queue_level(1, "System Process", SchedulingPolicy::RoundRobin, 2),
                   "add_queue_level P1");
        require_ok(mlq_data.add_queue_level(2, "Interactive Process", SchedulingPolicy::RoundRobin, 4),
                   "add_queue_level P2");
        require_ok(mlq_data.add_queue_level(3, "Batch Process", SchedulingPolicy::FCFS), "add_queue_level P3");
        require_ok(mlq_data.add_queue_level(4, "Background Process", SchedulingPolicy::SJF), "add_queue_level P4");

        require_ok(mlq_data.enqueue_process(1, ProcessControlBlock(101, "init_daemon", 0, 4)), "enqueue PID 101");
        require_ok(mlq_data.enqueue_process(1, ProcessControlBlock(102, "kernel_irq", 1, 3)), "enqueue PID 102");
        require_ok(mlq_data.enqueue_process(2, ProcessControlBlock(201, "text_editor", 1, 5)), "enqueue PID 201");
        require_ok(mlq_data.enqueue_process(2, ProcessControlBlock(202, "web_browser", 2, 6)), "enqueue PID 202");
        require_ok(mlq_data.enqueue_process(3, ProcessControlBlock(301, "log_archiver", 0, 4)), "enqueue PID 301");
        require_ok(mlq_data.enqueue_process(3, ProcessControlBlock(302, "backup_worker", 3, 3)), "enqueue PID 302");
        require_ok(mlq_data.enqueue_process(4, ProcessControlBlock(401, "disk_indexer", 2, 5)), "enqueue PID 401");

        return mlq_data;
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

        print_section("5. Export & Import JSON");
        const std::filesystem::path export_path = "output/mlq_simulation_report.json";
        if (const auto exp_res = export_simulation_to_json(mlq_data, sim_result, export_path); exp_res.has_value())
        {
            std::println("Export JSON berhasil -> {}", export_path.string());
        }
        else
        {
            std::println("Export JSON gagal: {}", exp_res.error());
        }

        if (const auto imp_res = import_mlq_from_json(export_path); imp_res.has_value())
        {
            std::println("Import JSON kembali berhasil ({} level, {} proses).",
                         imp_res->level_count(),
                         imp_res->total_process_count());
        }
        else
        {
            std::println("Import JSON gagal: {}", imp_res.error());
        }

        print_section("6. Operasi Delete Child (Dequeue & Terminate) dan Delete Parent");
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

    void print_menu()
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
        std::println(" [C. Print & Fitur OS]");
        std::println(" 11. Tampilkan Keseluruhan MLQ (Ringkas / Detail)");
        std::println(" 12. Jalankan Simulasi MLQ + GANTT Chart + Metrik OS");
        std::println(" 13. Export MLQ & Simulasi ke JSON");
        std::println(" 14. Import MLQ dari JSON");
        std::println(" 15. Muat Ulang Dataset Contoh (4 Parent, 7 Child)");
        std::println(" 16. Jalankan Demo Pengujian Manual Otomatis");
        std::println("  0. Keluar");
        std::println("=================================================================");
    }

    void run_interactive_cli()
    {
        MultiLevelQueue mlq_data = create_default_dataset();
        std::println("Dataset awal dimuat: {} queue level, {} proses.",
                     mlq_data.level_count(),
                     mlq_data.total_process_count());

        while (true)
        {
            print_menu();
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
                    if (const auto res = mlq_data.add_queue_level(*prio, name, *policy, quantum); res.has_value())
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
                    if (const auto res = mlq_data.remove_queue_level(*prio); res.has_value())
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
                    if (const auto res = mlq_data.enqueue_process(*prio, std::move(pcb)); res.has_value())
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
                    if (const auto res = mlq_data.dequeue_process(*prio); res.has_value())
                    {
                        std::println("Proses dikeluarkan (FIFO): {}", *res);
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
                    if (const auto res = mlq_data.terminate_process(*prio, *pid); res.has_value())
                    {
                        std::println("Proses dihentikan: {}", *res);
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
                    if (const auto* pcb = mlq_data.find_process_in_level(*prio, *pid))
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
                    if (const auto res = mlq_data.print_level_processes(*prio); !res.has_value())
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
                    const auto result = MLQScheduler::simulate(mlq_data);
                    MLQScheduler::print_report(result);
                    break;
                }
            case 13:
                {
                    const std::string path = read_line("Path file output JSON (default: output/mlq_export.json): ");
                    const std::filesystem::path target = path.empty() ? "output/mlq_export.json" : path;
                    const auto result = MLQScheduler::simulate(mlq_data);
                    if (const auto res = export_simulation_to_json(mlq_data, result, target); res.has_value())
                    {
                        std::println("Data MLQ & hasil simulasi berhasil diekspor ke '{}'.", target.string());
                    }
                    else
                    {
                        std::println("Export gagal: {}", res.error());
                    }
                    break;
                }
            case 14:
                {
                    const std::string path = read_line("Path file input JSON (default: data/sample_mlq.json): ");
                    const std::filesystem::path source = path.empty() ? "data/sample_mlq.json" : path;
                    if (auto res = import_mlq_from_json(source); res.has_value())
                    {
                        mlq_data = std::move(*res);
                        std::println("Import JSON berhasil! ({} level, {} proses).",
                                     mlq_data.level_count(),
                                     mlq_data.total_process_count());
                        mlq_data.print_all();
                    }
                    else
                    {
                        std::println("Import gagal: {}", res.error());
                    }
                    break;
                }
            case 15:
                {
                    mlq_data = create_default_dataset();
                    std::println("Dataset contoh (4 Parent, 7 Child) berhasil dimuat ulang.");
                    mlq_data.print_all();
                    break;
                }
            case 16:
                {
                    run_automated_demo();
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
