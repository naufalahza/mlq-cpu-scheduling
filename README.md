# Multi-Level Queue (MLQ) CPU Scheduling

Dokumen ini menyajikan implementasi struktur data berorientasi objek Multi Linked List (MLL) untuk memodelkan algoritma penjadwalan CPU Multi-Level Queue (MLQ) pada sistem operasi. Implementasi dikembangkan menggunakan bahasa pemrograman C++23 dengan sistem kompilasi CMake, manajemen pustaka vcpkg melalui *git submodule*, serta kerangka pengujian GoogleTest.

## 1. Deskripsi Studi Kasus dan Diagram Struktur

Pada sistem operasi modern, setiap proses memiliki karakteristik dan kebutuhan waktu respons yang berbeda, mulai dari proses sistem, proses interaktif, proses *batch*, hingga proses latar belakang (*background*). Algoritma Multi-Level Queue (MLQ) CPU Scheduling mempartisi *ready queue* ke dalam beberapa antrean terpisah berdasarkan tingkat prioritas tetap (*fixed priority*).

Untuk merepresentasikan arsitektur tersebut, struktur data Multi Linked List dibagi menjadi dua tingkat senarai berantai (*linked list*). Tingkat pertama adalah *parent linked list* yang diimplementasikan oleh kelas `MultiLevelQueue` dengan simpul bertipe `PriorityQueueLevel`. Senarai ini tersusun secara terurut berdasarkan prioritas, dengan ketentuan nilai prioritas yang lebih kecil menunjukkan tingkat prioritas yang lebih tinggi. Setiap simpul *parent* menyimpan kebijakan penjadwalan internal (`Round Robin`, `FCFS`, atau `SJF`), nilai *time quantum*, serta satu antrean proses (*child queue*).

Tingkat kedua adalah *child linked list* yang diimplementasikan oleh kelas `ReadyQueue` dengan simpul bertipe `ProcessNode`. Kelas ini merupakan implementasi manual Abstract Data Type (ADT) Queue berbasis *singly linked list* yang memanfaatkan *smart pointer* (`std::unique_ptr`) serta *observer pointer* `tail_` agar operasi `enqueue()` dan `dequeue()` berjalan pada kompleksitas waktu $\mathcal{O}(1)$. Setiap simpul menyimpan struktur Process Control Block (`ProcessControlBlock`).

### 1.1 Diagram Struktur Multi Linked List

![Diagram Struktur Multi Linked List](screenshots/MLQ.png)

## 2. Implementasi Kode Program

### 2.1 Arsitektur Modul

Pembagian berkas sumber dan tanggung jawab masing-masing modul dalam proyek ini dirangkum pada tabel berikut.

| Berkas | Peran |
|---|---|
| `include/mlq/pcb.hpp` | Definisi `ProcessControlBlock`, `ProcessState`, `SchedulingPolicy`, metrik PCB, dan spesialisasi `std::formatter` (pola *Adapter*). |
| `include/mlq/ready_queue.hpp`<br>`src/ready_queue.cpp` | ADT `ReadyQueue` berbasis *singly linked list* (`std::unique_ptr<ProcessNode>` dan `tail_`), destruktor iteratif, *deep copy*, serta *forward iterator* (pola *Iterator*). |
| `include/mlq/multi_level_queue.hpp`<br>`src/multi_level_queue.cpp` | Struktur MLL `MultiLevelQueue` (pola *Facade*) beserta seluruh operasi *parent*, *child*, pencarian global, *iterator*, serta `std::formatter` dan `operator<<`. |
| `include/mlq/scheduling_strategy.hpp`<br>`src/scheduling_strategy.cpp` | Pola *Strategy* (`ISchedulingStrategy`: `RoundRobinStrategy`, `FCFSStrategy`, `SJFStrategy`) dan *Factory Method* (`ISchedulingStrategyFactory`). |
| `include/mlq/simulation_types.hpp` | Definisi tipe data hasil simulasi (`GanttSegment`, `CompletedProcessRecord`, `SchedulingMetrics`, dan `SimulationResult`). |
| `include/mlq/scheduler_observer.hpp`<br>`src/scheduler_observer.cpp` | Pola *Observer* (`ISchedulerObserver`: `GanttChartCollector`, `MetricsCollector`, `TraceLogObserver`) untuk memantau siklus hidup simulasi. |
| `include/mlq/simulation_reporter.hpp`<br>`src/simulation_reporter.cpp` | Pola *Strategy* untuk pelaporan (`ISimulationReporter`: `AsciiSimulationReporter`, `MarkdownSimulationReporter`, `CsvSimulationReporter`). |
| `include/mlq/mlq_builder.hpp`<br>`src/mlq_builder.cpp` | Pola *Builder* (`MultiLevelQueueBuilder`) dengan *fluent API* untuk konstruksi `MultiLevelQueue` secara deklaratif. |
| `include/mlq/mlq_scheduler.hpp`<br>`src/mlq_scheduler.cpp` | Simulator penjadwalan MLQ (*fixed-priority preemptive* antar-level) yang mengoordinasikan *Strategy*, *Factory Method*, *Observer*, dan *Reporter*. |
| `include/mlq/commands.hpp`<br>`src/commands.cpp` | Pola *Command* (`ICommand`, `CommandInvoker`, serta perintah konkret dengan dukungan riwayat *undo*). |
| `main.cpp` | Antarmuka baris perintah (CLI) interaktif dengan 16 menu berbasis *Command* dan *Builder*, serta mode pengujian manual otomatis (`--demo`) menggunakan himpunan data bawaan sebanyak 4 *parent* dan 7 *child*. |
| `tests/*.cpp` | Sebanyak 20 pengujian unit otomatis menggunakan GoogleTest dan CTest, termasuk rangkaian `DesignPatternsTest`. |

### 2.2 Pemetaan Operasi MLL terhadap API Domain MLQ

Seluruh operasi dasar struktur data Multi Linked List dipetakan ke dalam antarmuka pemrograman domain penjadwalan MLQ sebagaimana tercantum pada tabel berikut.

| Kategori Operasi | Antarmuka dan Fungsi |
|---|---|
| Operasi *Parent* (`PriorityQueueLevel`) | `add_queue_level`, `remove_queue_level`, `find_queue_level`, `print_queue_levels`, `std::formatter<PriorityQueueLevel>` |
| Operasi *Child* (`ProcessControlBlock` dan `ReadyQueue`) | `enqueue_process`, `dequeue_process`, `terminate_process`, `find_process_in_level`, `locate_process` (pencarian global), `print_level_processes` |
| Pencetakan Keseluruhan | `print_all`, `std::formatter<MultiLevelQueue>`, `operator<<` |
| Fitur Simulasi dan Pelaporan | `MLQScheduler::simulate`, `render_gantt_chart`, `render_metrics_table` |

### 2.3 Penerapan *Rule of Five* (*The Big Five*)

Berdasarkan buku *Data Structures and Algorithm Analysis in C++* karya Mark Allen Weiss (Bab 1.5.5, *The Big Five*), kelas yang mengelola struktur *linked list* tidak dapat mengandalkan fungsi spesial bawaan kompilator. Penyalinan dangkal (*shallow copy*) hanya menyalin alamat *pointer* dan berisiko menimbulkan *dangling pointer*, *double free*, maupun *stack overflow* saat melakukan destruksi rantai `std::unique_ptr` yang panjang. Oleh karena itu, kedua struktur utama pada proyek ini, yaitu [`ReadyQueue`](include/mlq/ready_queue.hpp) (*child list*) dan [`MultiLevelQueue`](include/mlq/multi_level_queue.hpp) (*parent list*), mengimplementasikan kelima fungsi spesial secara eksplisit.

1. Destruktor (`~ReadyQueue()` dan `~MultiLevelQueue()`) memanggil `clear()` untuk melepaskan seluruh simpul secara iteratif satu per satu. Pendekatan ini menghindari rekursi *call-stack* yang terjadi apabila mengandalkan destruktor bawaan pada rantai `std::unique_ptr`.
2. *Copy constructor* (`ReadyQueue(const ReadyQueue&)` dan `MultiLevelQueue(const MultiLevelQueue&)`) melakukan penyalinan mendalam (*deep copy*) dengan mengalokasikan simpul baru untuk setiap elemen. Pada `ReadyQueue`, setiap `pcb` dimasukkan kembali melalui operasi `enqueue` disertai pembaruan *observer pointer* `tail_` dan `size_`. Pada `MultiLevelQueue`, setiap `PriorityQueueLevel` disalin termasuk `ready_queue` di dalamnya. Mekanisme ini turut dimanfaatkan oleh `MLQScheduler::simulate` agar eksekusi simulasi tidak memodifikasi struktur MLQ asli.
3. *Copy assignment* (`operator=(const ReadyQueue&)` dan `operator=(const MultiLevelQueue&)`) menerapkan idiom *copy-and-move* dengan memeriksa *self-assignment* (`this != &other`), membuat salinan lokal `copy(other)`, lalu memindahkannya melalui `*this = std::move(copy)` sehingga aman dari kebocoran memori.
4. *Move constructor* (`ReadyQueue(ReadyQueue&&) noexcept` dan `MultiLevelQueue(MultiLevelQueue&&) noexcept`) memindahkan kepemilikan `head_` menggunakan `std::move` serta mengatur ulang atribut sumber (`tail_` menjadi `nullptr`, serta `size_` atau `level_count_` menjadi `0` melalui `std::exchange`) pada kompleksitas waktu $\mathcal{O}(1)$ tanpa menyalin simpul.
5. *Move assignment* (`operator=(ReadyQueue&&) noexcept` dan `operator=(MultiLevelQueue&&) noexcept`) memeriksa *self-assignment*, memanggil `clear()` untuk membebaskan simpul lama, kemudian memindahkan `head_` dan mengatur ulang objek sumber.

### 2.4 Penerapan *Design Patterns* (Gang of Four)

Untuk memastikan arsitektur kode bersifat *reusable*, mudah diperluas sesuai prinsip *Open/Closed*, serta dapat diuji secara terisolasi, proyek ini mengimplementasikan delapan pola desain dari buku *Design Patterns: Elements of Reusable Object-Oriented Software* (Gamma dkk., 1994).

| Pola Desain | Kategori GoF | Komponen dan Berkas Utama | Tujuan dan Manfaat |
|---|---|---|---|
| Strategy | Behavioral | `ISchedulingStrategy` (`RoundRobinStrategy`, `FCFSStrategy`, `SJFStrategy`) pada [`scheduling_strategy.hpp`](include/mlq/scheduling_strategy.hpp); `ISimulationReporter` (`AsciiSimulationReporter`, `MarkdownSimulationReporter`, `CsvSimulationReporter`) pada [`simulation_reporter.hpp`](include/mlq/simulation_reporter.hpp) | Mengenkapsulasi algoritma penjadwalan intra-level dan format pelaporan sehingga kebijakan baru (misalnya SRTF atau LJF) maupun format ekspor baru dapat ditambahkan tanpa mengubah `MLQScheduler`. |
| Factory Method | Creational | `ISchedulingStrategyFactory`, `DefaultSchedulingStrategyFactory` pada [`scheduling_strategy.hpp`](include/mlq/scheduling_strategy.hpp) | Memusatkan validasi dan instansiasi objek `ISchedulingStrategy` serta memungkinkan injeksi *factory* kustom ke dalam `MLQScheduler`. |
| Observer | Behavioral | `ISchedulerObserver` (`GanttChartCollector`, `MetricsCollector`, `TraceLogObserver`) pada [`scheduler_observer.hpp`](include/mlq/scheduler_observer.hpp) | Memisahkan perulangan inti simulasi dari pencatatan diagram Gantt, perhitungan metrik sistem operasi, dan *execution trace* sehingga *observer* kustom dapat dipasang atau dilepas secara dinamis. |
| Command | Behavioral | `ICommand`, `CommandInvoker`, `AddQueueLevelCommand`, `RemoveQueueLevelCommand`, `EnqueueProcessCommand`, `DequeueProcessCommand`, `TerminateProcessCommand`, `RunSimulationCommand` pada [`commands.hpp`](include/mlq/commands.hpp) | Membungkus operasi MLQ menjadi objek mandiri yang dapat digunakan ulang lintas antarmuka (CLI, skrip, dan pengujian) serta mendukung tumpukan riwayat *undo*. |
| Builder | Creational | `MultiLevelQueueBuilder` pada [`mlq_builder.hpp`](include/mlq/mlq_builder.hpp) | Menyediakan *fluent API* (`.add_level(...).with_process(...).build()`) untuk menyusun skenario `MultiLevelQueue` secara deklaratif dengan akumulasi validasi `std::expected`. |
| Iterator | Behavioral | `ReadyQueue::Iterator` dan `ConstIterator` pada [`ready_queue.hpp`](include/mlq/ready_queue.hpp); `MultiLevelQueue::Iterator` dan `ConstIterator` pada [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp) | Menyediakan penelusuran standar (`std::forward_iterator`, `std::ranges`) tanpa mengekspos detail internal *pointer* simpul *linked list*. |
| Facade | Structural | `MultiLevelQueue` pada [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp) dan `MLQScheduler::print_report` pada [`mlq_scheduler.hpp`](include/mlq/mlq_scheduler.hpp) | Menyediakan antarmuka tingkat tinggi yang menyederhanakan koordinasi *parent/child linked list*, validasi, dan subsistem pelaporan. |
| Adapter | Structural | Spesialisasi `std::formatter<T>` dan `operator<<` pada [`pcb.hpp`](include/mlq/pcb.hpp), [`ready_queue.hpp`](include/mlq/ready_queue.hpp), [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp), dan [`simulation_types.hpp`](include/mlq/simulation_types.hpp) | Mengadaptasi tipe domain MLQ agar kompatibel langsung dengan antarmuka standar C++23 (`std::format`, `std::println`, dan `std::ostream`). |

### 2.5 Panduan Kompilasi dan Eksekusi

Proyek dapat dikompilasi dan dijalankan menggunakan perintah PowerShell berikut.

```powershell
# 1. Inisialisasi submodule vcpkg apabila repositori baru diunduh
git submodule update --init --recursive
.\external\vcpkg\bootstrap-vcpkg.bat -disableMetrics

# 2. Konfigurasi dan kompilasi proyek (MinGW, Ninja, dan vcpkg)
cmake --preset mingw-debug
cmake --build --preset mingw-debug

# 3. Eksekusi pengujian unit otomatis (GoogleTest dan CTest)
ctest --preset mingw-debug --output-on-failure

# 4. Eksekusi mode demonstrasi pengujian manual otomatis
.\build\mingw-debug\tubes.exe --demo

# 5. Eksekusi antarmuka baris perintah (CLI) interaktif
.\build\mingw-debug\tubes.exe
```

## 3. Hasil Pengujian dan Analisis

### 3.1 Hasil Pengujian Otomatis

Eksekusi pengujian otomatis melalui perintah `ctest --preset mingw-debug` menunjukkan bahwa seluruh 20 pengujian unit pada rangkaian `ProcessControlBlockTest`, `ReadyQueueTest`, `MultiLevelQueueTest`, `MLQSchedulerTest`, dan `DesignPatternsTest` berhasil lulus tanpa peringatan kompilator (`-Wall -Wextra -Wpedantic`).

### 3.2 Hasil Pengujian Manual

Pengujian manual otomatis dijalankan melalui perintah `tubes.exe --demo` dengan skenario bawaan yang terdiri atas empat tingkat antrean (*parent*) dan tujuh proses (*child*).

#### 3.2.1 Tampilan Struktur Awal

Struktur awal antrean proses sebelum simulasi dijalankan ditampilkan sebagai berikut.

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

#### 3.2.2 Simulasi Penjadwalan CPU MLQ

Visualisasi diagram Gantt beserta hasil perhitungan metrik sistem operasi dari simulasi ditampilkan pada gambar berikut.

![Hasil Simulasi MLQ CPU Scheduling](screenshots/mlq_simulation.png)

#### 3.2.3 Verifikasi Operasi Penghapusan

Setelah dilakukan operasi `dequeue_process(1)` terhadap `init_daemon`, `terminate_process("Batch Process", "backup_worker")`, dan `remove_queue_level(4)` terhadap `Background Process`, struktur akhir menyisakan tiga tingkat antrean dengan empat proses secara konsisten tanpa kebocoran memori (*memory leak*).

### 3.3 Analisis Hasil

Berdasarkan keluaran simulasi dan pengujian yang telah dilakukan, diperoleh tiga temuan utama sebagai berikut.

1. Penegakan prioritas tetap antar-level berjalan sesuai rancangan. Meskipun `log_archiver` (P3) telah tiba pada `t = 0`, CPU tetap mendahulukan seluruh proses pada `System Process` (`t = 0..7`) dan `Interactive Process` (`t = 7..18`). Mekanisme ini menghasilkan *response time* yang sangat rendah pada proses sistem (`RT = 0` dan `1`).
2. Penjadwalan intra-level mengikuti kebijakan masing-masing tingkat antrean. Pada P1 (`q = 2`) dan P2 (`q = 4`), proses dieksekusi secara bergantian dengan algoritma Round Robin sehingga menghasilkan 10 kali *context switch*. Sebaliknya, pada P3 yang menggunakan kebijakan FCFS, `log_archiver` dan `backup_worker` berjalan hingga selesai tanpa *preemption* internal.
3. Risiko *starvation* pada algoritma MLQ klasik terlihat dari peningkatan *waiting time* yang signifikan pada tingkat prioritas rendah (`WT = 18..23` pada P3 dan P4). Apabila proses pada P1 terus berdatangan secara berkelanjutan, proses pada P3 dan P4 berpotensi mengalami *starvation*. Keterbatasan ini menjadi landasan pengembangan algoritma Multi-Level Feedback Queue (MLFQ) maupun penerapan mekanisme *aging*.

## 4. Kompleksitas Algoritma

Analisis kompleksitas waktu dan ruang menggunakan notasi variabel berikut.

* $p$ menyatakan jumlah *parent* (`PriorityQueueLevel`).
* $m$ menyatakan jumlah *child* (`ProcessControlBlock`) pada satu tingkat antrean tertentu.
* $N = \sum_{i=1}^{p} m_i$ menyatakan jumlah keseluruhan proses pada struktur MLQ.
* $T$ menyatakan total satuan waktu (*ticks*) eksekusi simulasi CPU.

| Kategori | Operasi atau Metode | Kompleksitas Waktu | Kompleksitas Ruang | Keterangan |
|---|---|---:|---:|---|
| ADT Queue | `ReadyQueue::enqueue` | $\mathcal{O}(1)$ | $\mathcal{O}(1)$ | Penyisipan langsung melalui *observer pointer* `tail_` |
| ADT Queue | `ReadyQueue::dequeue` | $\mathcal{O}(1)$ | $\mathcal{O}(1)$ | Pengambilan langsung dari `head_` |
| ADT Queue | `ReadyQueue::find_process`, `extract_process` | $\mathcal{O}(m)$ | $\mathcal{O}(1)$ | Penelusuran linear pada *singly linked list* *child* |
| ADT Queue | `ReadyQueue::clear` (destruktor iteratif) | $\mathcal{O}(m)$ | $\mathcal{O}(1)$ | Dealokasi iteratif tanpa rekursi *call-stack* |
| MLL Parent | `add_queue_level` | $\mathcal{O}(p)$ | $\mathcal{O}(1)$ | Pemeriksaan duplikasi dan penyisipan terurut berdasarkan prioritas |
| MLL Parent | `remove_queue_level` | $\mathcal{O}(p + m)$ | $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan *cascade clear* *child* $\mathcal{O}(m)$ |
| MLL Parent | `find_queue_level` | $\mathcal{O}(p)$ | $\mathcal{O}(1)$ | Pencarian linear berdasarkan prioritas atau nama |
| MLL Parent | `print_queue_levels` | $\mathcal{O}(p)$ | $\mathcal{O}(1)$ | Penelusuran seluruh simpul *parent* |
| MLL Child | `enqueue_process` | $\mathcal{O}(p + N)$ | $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$, validasi keunikan PID global $\mathcal{O}(N)$, dan *enqueue* $\mathcal{O}(1)$ |
| MLL Child | `dequeue_process` | $\mathcal{O}(p)$ | $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan *dequeue* FIFO $\mathcal{O}(1)$ |
| MLL Child | `terminate_process` | $\mathcal{O}(p + m)$ | $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan penghapusan *child* spesifik $\mathcal{O}(m)$ |
| MLL Child | `find_process_in_level` | $\mathcal{O}(p + m)$ | $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan pencarian *child* lokal $\mathcal{O}(m)$ |
| MLL Child | `locate_process` (global) | $\mathcal{O}(p + N)$ | $\mathcal{O}(1)$ | Penelusuran seluruh tingkat antrean hingga PID atau nama ditemukan |
| MLL Child | `print_level_processes` | $\mathcal{O}(p + m)$ | $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan pencetakan seluruh *child* $\mathcal{O}(m)$ |
| MLL Print | `print_all`, `std::format("{}", mlq)` | $\mathcal{O}(p + N)$ | $\mathcal{O}(p + N)$ | Kunjungan setiap *parent* dan *child* tepat satu kali |
| Fitur OS | `MLQScheduler::simulate` | $\mathcal{O}(N \log N + T \cdot p)$ | $\mathcal{O}(p + N + T)$ | Pengurutan waktu kedatangan dan simulasi per satuan waktu (kebijakan SJF menambah $\mathcal{O}(m)$ saat *dispatch*) |

## 5. Kesimpulan

1. Struktur data Multi Linked List (MLL) secara alami merepresentasikan arsitektur penjadwalan CPU Multi-Level Queue (MLQ), di mana *parent list* menjaga hierarki prioritas dan *child list* mengimplementasikan ADT Queue berbasis *linked list* dengan operasi FIFO pada kompleksitas $\mathcal{O}(1)$.
2. Pemanfaatan fitur C++23 (`std::unique_ptr`, `std::expected`, `std::optional`, `std::formatter`, `std::println`, dan `std::ranges`) bersama delapan pola desain Gang of Four (*Strategy*, *Factory Method*, *Observer*, *Command*, *Builder*, *Iterator*, *Facade*, dan *Adapter*) menghasilkan implementasi yang *reusable*, aman dari kebocoran memori, serta tervalidasi melalui 20 pengujian unit otomatis GoogleTest.
3. Penambahan fitur simulator MLQ, visualisasi diagram Gantt, dan perhitungan metrik sistem operasi memperlihatkan secara langsung mekanisme kerja serta kompromi (*trade-off*) antara tingkat responsivitas tinggi dan potensi *starvation* pada algoritma MLQ dalam sistem operasi.

## Referensi

1. Gamma, E., Helm, R., Johnson, R., & Vlissides, J. (1994). *Design Patterns: Elements of Reusable Object-Oriented Software*. Addison-Wesley Professional. ISBN 978-0201633610. (Pola *Creational*: Builder, hlm. 97; Factory Method, hlm. 107. Pola *Structural*: Adapter, hlm. 139; Facade, hlm. 185. Pola *Behavioral*: Command, hlm. 233; Iterator, hlm. 257; Observer, hlm. 293; Strategy, hlm. 315.)
2. Weiss, M. A. (2014). *Data Structures and Algorithm Analysis in C++* (Edisi ke-4). Pearson. (Bab 1: *The Big Five*, dan Bab 3: *Lists, Stacks, and Queues*.)
3. GeeksforGeeks. *Multilevel Queue (MLQ) CPU Scheduling*. Tersedia pada: [https://www.geeksforgeeks.org/operating-systems/multilevel-queue-mlq-cpu-scheduling/](https://www.geeksforgeeks.org/operating-systems/multilevel-queue-mlq-cpu-scheduling/).
4. Mayank9804. *OS Scheduling Algorithms*. Repositori GitHub. Tersedia pada: [https://github.com/mayank9804/OS-scheduling-algorithms](https://github.com/mayank9804/OS-scheduling-algorithms).
