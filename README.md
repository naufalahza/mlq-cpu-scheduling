# Multi-Level Queue (MLQ) CPU Scheduling

Implementasi struktur data **Multi Linked List (MLL)** untuk memodelkan algoritma **Multi-Level Queue (MLQ) CPU
Scheduling** pada Sistem Operasi menggunakan **C++23**, **CMake**, **vcpkg** (git submodule), **nlohmann-json**, dan
**GoogleTest**.

---

## 1. Deskripsi Studi Kasus & Diagram Struktur

Pada Sistem Operasi modern, proses memiliki karakteristik kebutuhan respons yang berbeda (proses sistem, interaktif,
batch, hingga background). **Multi-Level Queue (MLQ) CPU Scheduling** mempartisi *ready queue* menjadi beberapa antrian
terpisah berdasarkan tingkat prioritas tetap (*fixed priority*):

* **Parent Linked List (`MultiLevelQueue` → `PriorityQueueLevel`)**: Linked list terurut berdasarkan prioritas (nilai
  prioritas lebih kecil = prioritas lebih tinggi). Setiap node parent menyimpan kebijakan penjadwalan internal
  (`Round Robin`, `FCFS`, atau `SJF`), *time quantum*, serta satu *child queue*.
* **Child Linked List (`ReadyQueue` → `ProcessNode`)**: Implementasi manual **ADT Queue berbasis Singly Linked List**
  menggunakan smart pointer (`std::unique_ptr`) dengan *observer pointer* `tail_` untuk menjaga operasi `enqueue()` dan
  `dequeue()` pada kompleksitas $\mathcal{O}(1)$. Setiap node menyimpan **Process Control Block (
  `ProcessControlBlock`)**.

### Diagram Struktur Multi Linked List

```mermaid
flowchart LR
    Head["MultiLevelQueue::head_"] --> P1

    subgraph ParentList["Parent Linked List (PriorityQueueLevel, terurut prioritas)"]
        direction TB
        P1["P1: System Process\n(Round Robin, q=2)"]
        P2["P2: Interactive Process\n(Round Robin, q=4)"]
        P3["P3: Batch Process\n(FCFS)"]
        P4["P4: Background Process\n(SJF)"]
        P1 -->|next_| P2 -->|next_| P3 -->|next_| P4 -->|next_| PNull["nullptr"]
    end

    subgraph Child1["ReadyQueue P1 (ADT Queue)"]
        C11["init_daemon\nPID=101, AT=0, BT=4"] -->|next| C12["kernel_irq\nPID=102, AT=1, BT=3"] -->|next| N1["nullptr"]
    end

    subgraph Child2["ReadyQueue P2 (ADT Queue)"]
        C21["text_editor\nPID=201, AT=1, BT=5"] -->|next| C22["web_browser\nPID=202, AT=2, BT=6"] -->|next| N2["nullptr"]
    end

    subgraph Child3["ReadyQueue P3 (ADT Queue)"]
        C31["log_archiver\nPID=301, AT=0, BT=4"] -->|next| C32["backup_worker\nPID=302, AT=3, BT=3"] -->|next| N3["nullptr"]
    end

    subgraph Child4["ReadyQueue P4 (ADT Queue)"]
        C41["disk_indexer\nPID=401, AT=2, BT=5"] -->|next| N4["nullptr"]
    end

    P1 -.->|ready_queue . head_| C11
    P2 -.->|ready_queue . head_| C21
    P3 -.->|ready_queue . head_| C31
    P4 -.->|ready_queue . head_| C41
```

---

## 2. Implementasi Kode Program

### Arsitektur Modul

| File                                                               | Peran                                                                                                                                                              |
|--------------------------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `include/mlq/pcb.hpp`                                              | Definisi `ProcessControlBlock`, `ProcessState`, `SchedulingPolicy`, metrik PCB, dan spesialisasi `std::formatter`.                                                 |
| `include/mlq/ready_queue.hpp`<br>`src/ready_queue.cpp`             | ADT `ReadyQueue` berbasis Singly Linked List (`std::unique_ptr<ProcessNode>` + `tail_`), destruktor iteratif, *deep copy*, dan *forward iterator* (`std::ranges`). |
| `include/mlq/multi_level_queue.hpp`<br>`src/multi_level_queue.cpp` | Struktur MLL `MultiLevelQueue` beserta seluruh operasi Parent, Child, Pencarian Global, dan `std::formatter` / `operator<<`.                                       |
| `include/mlq/mlq_scheduler.hpp`<br>`src/mlq_scheduler.cpp`         | Simulator penjadwalan MLQ (*fixed-priority preemptive* antar-level + RR/FCFS/SJF intra-level), renderer ASCII GANTT Chart, dan tabel metrik OS.                    |
| `include/mlq/json_serializer.hpp`<br>`src/json_serializer.cpp`     | Export & Import JSON (`nlohmann-json`) untuk struktur MLL dan laporan simulasi.                                                                                    |
| `main.cpp`                                                         | CLI interaktif (16 menu) dan mode pengujian manual otomatis (`--demo`) dengan dataset default 4 Parent & 7 Child.                                                  |
| `tests/*.cpp`                                                      | 16 unit test otomatis menggunakan GoogleTest (`CTest`).                                                                                                            |

### Pemetaan Operasi MLL ke API Domain MLQ

* **Parent (`PriorityQueueLevel`)**: `add_queue_level`, `remove_queue_level`, `find_queue_level`, `print_queue_levels`,
  `std::formatter<PriorityQueueLevel>`.
* **Child (`ProcessControlBlock` / `ReadyQueue`)**: `enqueue_process`, `dequeue_process`, `terminate_process`,
  `find_process_in_level`, `locate_process` (pencarian global), `print_level_processes`.
* **Print Keseluruhan**: `print_all`, `std::formatter<MultiLevelQueue>`, dan `operator<<`.
* **Fitur Tambahan OS**: `MLQScheduler::simulate`, `render_gantt_chart`, `render_metrics_table`, `export_mlq_to_json`,
  `export_simulation_to_json`, dan `import_mlq_from_json`.

### Fitur Modern C++23 yang Digunakan

* `std::print` / `std::println` dan kustomisasi `std::formatter` (`parse()` dengan specifier `{:s}`, `{:d}`, `{:v}`,
  serta `std::format_kind<T> = std::range_format::disabled`).
* `std::expected<T, E>` untuk penanganan error eksplisit tanpa exception pada operasi MLL dan JSON I/O.
* `std::optional`, `std::string_view`, `std::unique_ptr` (dengan destruktor iteratif anti-*stack overflow*),
  `[[nodiscard]]`, `constexpr`, dan `std::ranges`.

### Cara Build & Menjalankan

```powershell
# 1. Pastikan submodule vcpkg siap (jika baru clone)
git submodule update --init --recursive
.\external\vcpkg\bootstrap-vcpkg.bat -disableMetrics

# 2. Konfigurasi & build (MinGW + Ninja + vcpkg)
cmake --preset mingw-debug
cmake --build --preset mingw-debug

# 3. Jalankan unit test otomatis (GoogleTest / CTest)
ctest --preset mingw-debug --output-on-failure

# 4. Jalankan mode demo pengujian manual otomatis
.\build\mingw-debug\tubes.exe --demo

# 5. Atau jalankan menu interaktif CLI
.\build\mingw-debug\tubes.exe
```

---

## 3. Hasil Output & Analisis

### A. Output Pengujian Otomatis (`ctest --preset mingw-debug`)

Seluruh **16/16** unit test pada suite `ProcessControlBlockTest`, `ReadyQueueTest`, `MultiLevelQueueTest`,
`MLQSchedulerTest`, dan `JsonSerializerTest` lulus dalam `0.26s` tanpa warning (`-Wall -Wextra -Wpedantic`).

### B. Output Pengujian Manual (`tubes.exe --demo`)

**1. Tampilan Struktur Awal (4 Parent & 7 Child):**

```text
Process Queue:

1. System Process:
   -> init_daemon
   -> kernel_irq
2. Interactive Process:
   -> text_editor
   -> web_browser
3. Batch Process:
   -> log_archiver
   -> backup_worker
4. Background Process:
   -> disk_indexer
```

**2. Simulasi MLQ CPU Scheduling — GANTT Chart & Metrik OS:**

```text
GANTT Chart:
+------------------+-----------------+------------------+-----------------+------------------+------------------+------------------+------------------+-------------------+--------------------+-------------------+
| init_daemon (P1) | kernel_irq (P1) | init_daemon (P1) | kernel_irq (P1) | text_editor (P2) | web_browser (P2) | text_editor (P2) | web_browser (P2) | log_archiver (P3) | backup_worker (P3) | disk_indexer (P4) |
+------------------+-----------------+------------------+-----------------+------------------+------------------+------------------+------------------+-------------------+--------------------+-------------------+
0                  2                 4                  6                 7                  11                 15                 16                 18                  22                   25                  30

PID    Process            Queue Level            AT   BT   ST   CT  TAT   WT   RT
--------------------------------------------------------------------------------------
101    init_daemon        System Process          0    4    0    6    6    2    0
102    kernel_irq         System Process          1    3    2    7    6    3    1
201    text_editor        Interactive Process     1    5    7   16   15   10    6
202    web_browser        Interactive Process     2    6   11   18   16   10    9
301    log_archiver       Batch Process           0    4   18   22   22   18   18
302    backup_worker      Batch Process           3    3   22   25   22   19   19
401    disk_indexer       Background Process      2    5   25   30   28   23   23
--------------------------------------------------------------------------------------
Summary:
  Average Turnaround Time (TAT) : 16.43
  Average Waiting Time (WT)     : 12.14
  Average Response Time (RT)    : 10.86
  Total Execution Time          : 30 (Busy: 30, Idle: 0)
  CPU Utilization               : 100.00%
  Context Switches              : 10
```

**3. Verifikasi Operasi Delete & Round-Trip JSON:**

* `export_simulation_to_json` → `output/mlq_simulation_report.json` dan `import_mlq_from_json` berhasil memulihkan
  `4 level, 7 proses` secara identik.
* Setelah `dequeue_process(1)` (`init_daemon`), `terminate_process("Batch Process", "backup_worker")`, dan
  `remove_queue_level(4)` (`Background Process`), struktur akhir menyisakan 3 level dengan 4 proses secara konsisten
  tanpa *memory leak*.

### C. Analisis Hasil

1. **Prioritas Tetap Antar-Level**: Meskipun `log_archiver` (P3) tiba pada `t = 0`, CPU tetap memprioritaskan seluruh
   proses pada `System Process` (`t = 0..7`) dan `Interactive Process` (`t = 7..18`). Hal ini memastikan *response time*
   sangat rendah pada proses sistem (`RT = 0` dan `1`).
2. **Penjadwalan Intra-Level**: Pada P1 (`q = 2`) dan P2 (`q = 4`), proses bergantian secara adil sesuai Round Robin
   sehingga menghasilkan `10` context switch. Pada P3 (`FCFS`), `log_archiver` dan `backup_worker` berjalan hingga
   selesai tanpa preemption internal.
3. **Risiko Starvation pada MLQ Klasik**: Terlihat jelas bahwa *waiting time* meningkat signifikan di level rendah
   (`WT = 18..23` pada P3 & P4). Jika proses P1 terus datang, proses P3/P4 berpotensi mengalami *starvation*—fenomena
   klasik MLQ yang menjadi motivasi pengembangan *Multi-Level Feedback Queue (MLFQ)* atau mekanisme *aging*.

---

## 4. Tabel Kompleksitas Algoritma

Notasi variabel:

* $p$ = jumlah Parent (`PriorityQueueLevel`)
* $m$ = jumlah Child (`ProcessControlBlock`) pada satu level tertentu
* $N = \sum_{i=1}^{p} m_i$ = total seluruh proses pada struktur MLQ
* $T$ = total satuan waktu (*ticks*) eksekusi simulasi CPU

| Kategori       | Operasi / Method                               |                  Kompleksitas Waktu |       Kompleksitas Ruang | Keterangan                                                                                              |
|----------------|------------------------------------------------|------------------------------------:|-------------------------:|---------------------------------------------------------------------------------------------------------|
| **ADT Queue**  | `ReadyQueue::enqueue`                          |                    $\mathcal{O}(1)$ |         $\mathcal{O}(1)$ | Insert langsung melalui observer pointer `tail_`                                                        |
|                | `ReadyQueue::dequeue`                          |                    $\mathcal{O}(1)$ |         $\mathcal{O}(1)$ | Pop langsung dari `head_`                                                                               |
|                | `ReadyQueue::find_process` / `extract_process` |                    $\mathcal{O}(m)$ |         $\mathcal{O}(1)$ | Traversal linear singly linked list child                                                               |
|                | `ReadyQueue::clear` (destruktor iteratif)      |                    $\mathcal{O}(m)$ |         $\mathcal{O}(1)$ | Dealokasi iteratif (tanpa *call-stack recursion*)                                                       |
| **MLL Parent** | `add_queue_level`                              |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Cek duplikasi + penyisipan terurut prioritas                                                            |
|                | `remove_queue_level`                           |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Cari parent $\mathcal{O}(p)$ + *cascade clear* child $\mathcal{O}(m)$                                   |
|                | `find_queue_level`                             |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Pencarian linear berdasarkan prioritas atau nama                                                        |
|                | `print_queue_levels`                           |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Traversal seluruh parent node                                                                           |
| **MLL Child**  | `enqueue_process`                              |                $\mathcal{O}(p + N)$ |         $\mathcal{O}(1)$ | Cari parent $\mathcal{O}(p)$ + validasi keunikan PID global $\mathcal{O}(N)$ + enqueue $\mathcal{O}(1)$ |
|                | `dequeue_process`                              |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Cari parent $\mathcal{O}(p)$ + dequeue FIFO $\mathcal{O}(1)$                                            |
|                | `terminate_process`                            |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Cari parent $\mathcal{O}(p)$ + hapus child spesifik $\mathcal{O}(m)$                                    |
|                | `find_process_in_level`                        |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Cari parent $\mathcal{O}(p)$ + cari child lokal $\mathcal{O}(m)$                                        |
|                | `locate_process` (global)                      |                $\mathcal{O}(p + N)$ |         $\mathcal{O}(1)$ | Traversal seluruh level hingga PID/nama ditemukan                                                       |
|                | `print_level_processes`                        |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Cari parent $\mathcal{O}(p)$ + cetak seluruh child $\mathcal{O}(m)$                                     |
| **MLL Print**  | `print_all` / `std::format("{}", mlq)`         |                $\mathcal{O}(p + N)$ |     $\mathcal{O}(p + N)$ | Kunjungi setiap parent dan child tepat satu kali                                                        |
| **Fitur OS**   | `MLQScheduler::simulate`                       | $\mathcal{O}(N \log N + T \cdot p)$ | $\mathcal{O}(p + N + T)$ | Sorting arrival + simulasi tick-by-tick (SJF menambah $\mathcal{O}(m)$ saat dispatch)                   |
|                | `export_simulation_to_json`                    |            $\mathcal{O}(p + N + G)$ | $\mathcal{O}(p + N + G)$ | $G$ = jumlah segmen GANTT Chart                                                                         |
|                | `import_mlq_from_json`                         |            $\mathcal{O}(p^2 + N^2)$ |     $\mathcal{O}(p + N)$ | Validasi ulang keunikan prioritas & PID tiap entri                                                      |

---

## 5. Kesimpulan

1. Struktur data **Multi Linked List (MLL)** secara alami merepresentasikan arsitektur **Multi-Level Queue (MLQ) CPU
   Scheduling**, di mana *parent list* menjaga hierarki prioritas dan *child list* mengimplementasikan ADT Queue
   berbasis Linked List dengan operasi FIFO $\mathcal{O}(1)$.
2. Penggunaan **C++23** (`std::unique_ptr`, `std::expected`, `std::optional`, `std::formatter`, `std::println`, dan
   `std::ranges`) menghasilkan implementasi yang aman dari *memory leak*, ekspresif, serta tervalidasi ketat melalui 16
   unit test otomatis GoogleTest.
3. Penambahan fitur simulator MLQ, visualisasi GANTT Chart, kalkulasi metrik OS, serta Export/Import JSON memperlihatkan
   langsung cara kerja dan *trade-off* (responsivitas tinggi vs potensi *starvation*) dari MLQ dalam Sistem Operasi
   nyata.

---

## Referensi

* GeeksforGeeks — *Multilevel Queue (MLQ) CPU
  Scheduling*: https://www.geeksforgeeks.org/operating-systems/multilevel-queue-mlq-cpu-scheduling/
* GitHub Reference — *OS Scheduling Algorithms*: https://github.com/mayank9804/OS-scheduling-algorithms
