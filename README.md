# Multi-Level Queue (MLQ) CPU Scheduling

Implementasi struktur data berorientasi objek **Multi Linked List (MLL)** untuk memodelkan algoritma **Multi-Level
Queue (MLQ) CPU
Scheduling** pada Sistem Operasi menggunakan **C++23**, **CMake**, **vcpkg** (git submodule), dan **GoogleTest**.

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

![MLQ](screenshots/multilevel-queue-schedueling-1.png)
![MLQ Start](screenshots/diagram.svg)

---

## 2. Implementasi Kode Program

### Arsitektur Modul

| File                                                                         | Peran                                                                                                                                                              |
|------------------------------------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `include/mlq/pcb.hpp`                                                        | Definisi `ProcessControlBlock`, `ProcessState`, `SchedulingPolicy`, metrik PCB, dan spesialisasi `std::formatter` (*Adapter*).                                     |
| `include/mlq/ready_queue.hpp`<br>`src/ready_queue.cpp`                       | ADT `ReadyQueue` berbasis Singly Linked List (`std::unique_ptr<ProcessNode>` + `tail_`), destruktor iteratif, *deep copy*, dan *forward iterator* (*Iterator*).    |
| `include/mlq/multi_level_queue.hpp`<br>`src/multi_level_queue.cpp`           | Struktur MLL `MultiLevelQueue` (*Facade*) beserta seluruh operasi Parent, Child, Pencarian Global, *Iterator*, dan `std::formatter` / `operator<<`.                |
| `include/mlq/scheduling_strategy.hpp`<br>`src/scheduling_strategy.cpp`       | *Strategy* (`ISchedulingStrategy`: `RoundRobinStrategy`, `FCFSStrategy`, `SJFStrategy`) dan *Factory Method* (`ISchedulingStrategyFactory`).                       |
| `include/mlq/simulation_types.hpp`                                           | Tipe data hasil simulasi (`GanttSegment`, `CompletedProcessRecord`, `SchedulingMetrics`, `SimulationResult`).                                                      |
| `include/mlq/scheduler_observer.hpp`<br>`src/scheduler_observer.cpp`         | *Observer* (`ISchedulerObserver`: `GanttChartCollector`, `MetricsCollector`, `TraceLogObserver`) untuk event siklus hidup simulasi.                                |
| `include/mlq/simulation_reporter.hpp`<br>`src/simulation_reporter.cpp`       | *Strategy* pelaporan (`ISimulationReporter`: `AsciiSimulationReporter`, `MarkdownSimulationReporter`, `CsvSimulationReporter`).                                    |
| `include/mlq/mlq_builder.hpp`<br>`src/mlq_builder.cpp`                       | *Builder* (`MultiLevelQueueBuilder`) dengan *fluent API* untuk konstruksi `MultiLevelQueue` secara deklaratif.                                                     |
| `include/mlq/mlq_scheduler.hpp`<br>`src/mlq_scheduler.cpp`                   | Simulator penjadwalan MLQ (*fixed-priority preemptive* antar-level) yang mengoordinasikan *Strategy*, *Factory Method*, *Observer*, dan *Reporter*.                |
| `include/mlq/commands.hpp`<br>`src/commands.cpp`                             | *Command* (`ICommand`, `CommandInvoker`, serta command konkret dengan dukungan *Undo* history).                                                                    |
| `main.cpp`                                                                   | CLI interaktif (16 menu berbasis *Command* & *Builder*) dan mode pengujian manual otomatis (`--demo`) dengan dataset default 4 Parent & 7 Child.                   |
| `tests/*.cpp`                                                                | 20 unit test otomatis menggunakan GoogleTest (`CTest`), termasuk suite `DesignPatternsTest`.                                                                       |

### Pemetaan Operasi MLL ke API Domain MLQ

* **Parent (`PriorityQueueLevel`)**: `add_queue_level`, `remove_queue_level`, `find_queue_level`, `print_queue_levels`,
  `std::formatter<PriorityQueueLevel>`.
* **Child (`ProcessControlBlock` / `ReadyQueue`)**: `enqueue_process`, `dequeue_process`, `terminate_process`,
  `find_process_in_level`, `locate_process` (pencarian global), `print_level_processes`.
* **Print Keseluruhan**: `print_all`, `std::formatter<MultiLevelQueue>`, dan `operator<<`.
* **Fitur Tambahan**: `MLQScheduler::simulate`, `render_gantt_chart`, dan `render_metrics_table`.

### Penerapan *Rule of Five* (*The Big Five*)

Berdasarkan buku *Data Structures and Algorithm Analysis in C++* (Mark Allen Weiss, Bab 1.5.5 *The Big Five*), kelas
yang
mengelola struktur *linked list* tidak cukup mengandalkan fungsi spesial bawaan kompiler (*shallow copy* hanya menyalin
pointer dan berisiko menyebabkan *dangling pointer*, *double free*, atau *stack overflow* saat destruksi rantai
`std::unique_ptr` yang panjang). Kedua struktur utama pada proyek ini—[`ReadyQueue`](include/mlq/ready_queue.hpp)
(*child list*) dan [`MultiLevelQueue`](include/mlq/multi_level_queue.hpp) (*parent list*)—mengimplementasikan kelima
fungsi spesial secara eksplisit:

1. **Destructor (`~ReadyQueue()`, `~MultiLevelQueue()`)**: Memanggil `clear()` untuk melepaskan seluruh node secara
   iteratif satu per satu, menghindari rekursi *call-stack* yang terjadi jika mengandalkan destruktor *default* pada
   rantai
   `std::unique_ptr`.
2. **Copy Constructor (`ReadyQueue(const ReadyQueue&)`, `MultiLevelQueue(const MultiLevelQueue&)`)**: Melakukan *deep
   copy* dengan mengalokasikan node baru untuk setiap elemen. Pada `ReadyQueue`, setiap `pcb` di-`enqueue` ulang beserta
   pembaruan *observer pointer* `tail_` dan `size_`. Pada `MultiLevelQueue`, setiap `PriorityQueueLevel` disalin
   termasuk `ready_queue` di dalamnya. Fitur ini juga dimanfaatkan oleh `MLQScheduler::simulate` agar simulasi tidak
   merusak struktur MLQ asli.
3. **Copy Assignment (`operator=(const ReadyQueue&)`, `operator=(const MultiLevelQueue&)`)**: Menggunakan idiom
   *copy-and-move* (memeriksa *self-assignment* `this != &other`, membuat salinan lokal `copy(other)`, lalu
   memindahkannya
   dengan `*this = std::move(copy)`) sehingga aman dari kebocoran memori.
4. **Move Constructor (`ReadyQueue(ReadyQueue&&) noexcept`, `MultiLevelQueue(MultiLevelQueue&&) noexcept`)**:
   Memindahkan kepemilikan `head_` dengan `std::move` dan mereset atribut sumber (`tail_` menjadi `nullptr`, serta
   `size_` /
   `level_count_` menjadi `0` melalui `std::exchange`) pada kompleksitas $\mathcal{O}(1)$ tanpa menyalin node.
5. **Move Assignment (`operator=(ReadyQueue&&) noexcept`, `operator=(MultiLevelQueue&&) noexcept`)**: Memeriksa
   *self-assignment*, memanggil `clear()` untuk membebaskan node lama, lalu memindahkan `head_` dan mereset sumbernya.

### Penerapan *Design Patterns* (Gang of Four / GoF)

Untuk memastikan arsitektur kode bersifat *reusable*, *extensible* (*Open/Closed Principle*), dan mudah diuji secara
terpisah, proyek ini mengimplementasikan delapan pola desain dari buku klasik *Design Patterns: Elements of Reusable
Object-Oriented Software* (Gamma dkk., 1994):

| Design Pattern | Kategori GoF | Komponen & File Utama | Tujuan & Manfaat *Reusability* |
|---|---|---|---|
| **Strategy** | Behavioral | `ISchedulingStrategy` (`RoundRobinStrategy`, `FCFSStrategy`, `SJFStrategy`) di [`scheduling_strategy.hpp`](include/mlq/scheduling_strategy.hpp); `ISimulationReporter` (`AsciiSimulationReporter`, `MarkdownSimulationReporter`, `CsvSimulationReporter`) di [`simulation_reporter.hpp`](include/mlq/simulation_reporter.hpp) | Mengenkapsulasi algoritma penjadwalan intra-level dan format pelaporan sehingga kebijakan baru (misal *SRTF*/*LJF*) atau format export baru dapat ditambahkan tanpa mengubah `MLQScheduler`. |
| **Factory Method** | Creational | `ISchedulingStrategyFactory`, `DefaultSchedulingStrategyFactory` di [`scheduling_strategy.hpp`](include/mlq/scheduling_strategy.hpp) | Memusatkan validasi dan instansiasi objek `ISchedulingStrategy` serta memungkinkan injeksi factory kustom ke `MLQScheduler`. |
| **Observer** | Behavioral | `ISchedulerObserver` (`GanttChartCollector`, `MetricsCollector`, `TraceLogObserver`) di [`scheduler_observer.hpp`](include/mlq/scheduler_observer.hpp) | Memisahkan loop inti simulasi dari pencatatan GANTT chart, kalkulasi metrik OS, dan *execution trace* sehingga observer kustom dapat dipasang/dilepas secara dinamis. |
| **Command** | Behavioral | `ICommand`, `CommandInvoker`, `AddQueueLevelCommand`, `RemoveQueueLevelCommand`, `EnqueueProcessCommand`, `DequeueProcessCommand`, `TerminateProcessCommand`, `RunSimulationCommand` di [`commands.hpp`](include/mlq/commands.hpp) | Membungkus operasi MLQ menjadi objek mandiri yang dapat digunakan ulang lintas antarmuka (CLI, skrip, pengujian) serta mendukung *undo history stack*. |
| **Builder** | Creational | `MultiLevelQueueBuilder` di [`mlq_builder.hpp`](include/mlq/mlq_builder.hpp) | Menyediakan *fluent API* (`.add_level(...).with_process(...).build()`) untuk membangun skenario `MultiLevelQueue` secara bersih dengan akumulasi validasi `std::expected`. |
| **Iterator** | Behavioral | `ReadyQueue::Iterator` / `ConstIterator` di [`ready_queue.hpp`](include/mlq/ready_queue.hpp), `MultiLevelQueue::Iterator` / `ConstIterator` di [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp) | Menyediakan traversal standar (`std::forward_iterator`, `std::ranges`) tanpa mengekspos detail internal pointer node linked list. |
| **Facade** | Structural | `MultiLevelQueue` di [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp) dan `MLQScheduler::print_report` di [`mlq_scheduler.hpp`](include/mlq/mlq_scheduler.hpp) | Menyediakan antarmuka tingkat tinggi yang menyederhanakan koordinasi *parent/child linked list*, validasi, dan subsistem pelaporan. |
| **Adapter** | Structural | Spesialisasi `std::formatter<T>` dan `operator<<` di [`pcb.hpp`](include/mlq/pcb.hpp), [`ready_queue.hpp`](include/mlq/ready_queue.hpp), [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp), [`simulation_types.hpp`](include/mlq/simulation_types.hpp) | Mengadaptasi tipe domain MLQ agar kompatibel langsung dengan antarmuka standar C++23 (`std::format`, `std::println`, `std::ostream`). |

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

Seluruh **20/20** unit test pada suite `ProcessControlBlockTest`, `ReadyQueueTest`, `MultiLevelQueueTest`,
`MLQSchedulerTest`, dan `DesignPatternsTest` lulus tanpa warning (`-Wall -Wextra -Wpedantic`).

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

**3. Verifikasi Operasi Delete:**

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

---

## 5. Kesimpulan

1. Struktur data **Multi Linked List (MLL)** secara alami merepresentasikan arsitektur **Multi-Level Queue (MLQ) CPU
   Scheduling**, di mana *parent list* menjaga hierarki prioritas dan *child list* mengimplementasikan ADT Queue
   berbasis Linked List dengan operasi FIFO $\mathcal{O}(1)$.
2. Penggunaan **C++23** (`std::unique_ptr`, `std::expected`, `std::optional`, `std::formatter`, `std::println`, dan
   `std::ranges`) bersama delapan pola **Design Patterns (GoF)** (*Strategy*, *Factory Method*, *Observer*, *Command*,
   *Builder*, *Iterator*, *Facade*, dan *Adapter*) menghasilkan implementasi yang *reusable*, aman dari *memory leak*,
   serta tervalidasi ketat melalui 20 unit test otomatis GoogleTest.
3. Penambahan fitur simulator MLQ, visualisasi GANTT Chart, dan kalkulasi metrik OS memperlihatkan
   langsung cara kerja dan *trade-off* (responsivitas tinggi vs potensi *starvation*) dari MLQ dalam Sistem Operasi
   nyata.

---

## Referensi

* Erich Gamma, Richard Helm, Ralph Johnson, & John Vlissides — *Design Patterns: Elements of Reusable Object-Oriented
  Software* (Addison-Wesley Professional, 1994, ISBN 978-0201633610):
  * *Creational Patterns*: Factory Method (hal. 107), Builder (hal. 97).
  * *Structural Patterns*: Adapter (hal. 139), Facade (hal. 185).
  * *Behavioral Patterns*: Command (hal. 233), Iterator (hal. 257), Observer (hal. 293), Strategy (hal. 315).
* Mark Allen Weiss — *Data Structures and Algorithm Analysis in C++* (4th Edition, Pearson, 2014), Bab 1 (*The Big
  Five*)
  dan Bab 3 (*Lists, Stacks, and Queues*).
* GeeksforGeeks — *Multilevel Queue (MLQ) CPU
  Scheduling*: https://www.geeksforgeeks.org/operating-systems/multilevel-queue-mlq-cpu-scheduling/
* GitHub Reference — *OS Scheduling Algorithms*: https://github.com/mayank9804/OS-scheduling-algorithms
