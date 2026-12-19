# Multi-Level Queue (MLQ) CPU Scheduling

Dokumen ini menyajikan perancangan, implementasi, pengujian, dan analisis struktur data berorientasi objek Multi-Linked
List (MLL) untuk memodelkan algoritma penjadwalan CPU Multi-Level Queue (MLQ) pada sistem operasi. Sistem ini
dikembangkan menggunakan bahasa pemrograman C++23 dengan sistem kompilasi CMake, manajemen pustaka vcpkg melalui *git
submodule*, serta kerangka pengujian unit GoogleTest.

## 1. Tujuan

Penyusunan dan implementasi proyek ini bertujuan untuk mencapai beberapa sasaran utama berikut:

1. Merancang dan mengimplementasikan struktur data Multi-Linked List (MLL) dua tingkat secara berorientasi objek dalam
   bahasa pemrograman C++23 untuk memodelkan mekanisme penjadwalan CPU Multi-Level Queue (MLQ).
2. Mengimplementasikan Abstract Data Type (ADT) Queue berbasis *singly linked list* secara manual dengan manajemen
   memori yang aman menggunakan *smart pointer* serta penerapan penuh *Rule of Five* (*The Big Five*).
3. Menerapkan prinsip rekayasa perangkat lunak modern melalui pola desain Gang of Four (*Design Patterns*) guna
   menghasilkan arsitektur program yang modular, dapat diperluas, serta dapat diuji secara terisolasi.
4. Memvalidasi kebenaran seluruh operasi struktur data dan menganalisis kinerja algoritma penjadwalan MLQ, termasuk
   metrik penjadwalan sistem operasi serta kompleksitas waktu dan ruangnya, melalui pengujian unit otomatis dan
   simulasi.

## 2. Deskripsi Studi Kasus dan Struktur Data

Pada sistem operasi modern, setiap proses memiliki karakteristik eksekusi dan kebutuhan waktu respons yang berbeda,
mulai dari proses sistem, proses interaktif, proses *batch*, hingga proses latar belakang (*background*). Algoritma
Multi-Level Queue (MLQ) CPU Scheduling menangani keberagaman tersebut dengan mempartisi *ready queue* ke dalam beberapa
antrean terpisah berdasarkan tingkat prioritas tetap (*fixed priority*).

Untuk merepresentasikan arsitektur tersebut secara akurat, struktur data Multi-Linked List dibagi menjadi dua tingkat
senarai berantai (*linked list*). Tingkat pertama merupakan *parent linked list* yang diimplementasikan oleh kelas
`MultiLevelQueue` dengan simpul bertipe `PriorityQueueLevel`. Senarai ini tersusun secara terurut menaik berdasarkan
nilai prioritas, dengan ketentuan nilai prioritas yang lebih kecil menunjukkan tingkat prioritas yang lebih tinggi.
Setiap simpul *parent* menyimpan identitas tingkat prioritas, nama antrean, kebijakan penjadwalan internal
(`Round Robin`, `FCFS`, atau `SJF`), nilai *time quantum* opsional, serta satu instans antrean proses (*child queue*).

Tingkat kedua merupakan *child linked list* yang diimplementasikan oleh kelas `ReadyQueue` dengan simpul bertipe
`ProcessNode`. Kelas ini merupakan implementasi manual ADT Queue berbasis *singly linked list* yang memanfaatkan *smart
pointer* (`std::unique_ptr`) sebagai penunjuk kepemilikan simpul berikutnya serta *observer pointer* `tail_` agar
operasi `enqueue()` dan `dequeue()` berjalan pada kompleksitas waktu $\mathcal{O}(1)$. Setiap simpul *child* menyimpan
struktur Process Control Block (`ProcessControlBlock`) yang memuat atribut proses seperti PID, nama proses, waktu
kedatangan, waktu eksekusi (*burst time*), sisa waktu eksekusi, serta status proses.

### 2.1 Diagram Struktur Multi-Linked List

Representasi visual dari hubungan antara *parent linked list* (`MultiLevelQueue`) dan *child linked list* (`ReadyQueue`)
pada himpunan data bawaan ditunjukkan pada diagram berikut. Garis penuh menunjukkan kepemilikan langsung melalui
`std::unique_ptr` atau komposisi objek `ready_queue`, sedangkan garis putus-putus menunjukkan *observer pointer* `tail_`
pada `ReadyQueue`.

![MLQ](screenshots/MLQ.png)

## 3. Implementasi Kode Program

### 3.1 Arsitektur Modul

Struktur kode sumber disusun secara modular dengan pemisahan antarmuka (*header*) pada direktori `include/mlq/` dan
implementasi pada direktori `src/`. Pembagian berkas sumber beserta tanggung jawab masing-masing modul dirangkum pada
tabel berikut.

| Berkas Sumber                                                           | Tanggung Jawab Modul                                                                                                                                                                                                    |
|-------------------------------------------------------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `include/mlq/pcb.hpp`                                                   | Mendefinisikan struktur `ProcessControlBlock`, enumerasi `ProcessState` dan `SchedulingPolicy`, fungsi perhitungan metrik proses, serta spesialisasi `std::formatter` (pola *Adapter*).                                 |
| `include/mlq/ready_queue.hpp` dan `src/ready_queue.cpp`                 | Mengimplementasikan ADT `ReadyQueue` berbasis *singly linked list* (`std::unique_ptr<ProcessNode>` dan `tail_`), destruktor iteratif, penyalinan mendalam (*deep copy*), serta *forward iterator* (pola *Iterator*).    |
| `include/mlq/multi_level_queue.hpp` dan `src/multi_level_queue.cpp`     | Mengimplementasikan struktur MLL `MultiLevelQueue` (pola *Facade*) yang mencakup operasi *parent*, operasi *child*, pencarian global, *iterator*, serta spesialisasi `std::formatter` dan `operator<<`.                 |
| `include/mlq/scheduling_strategy.hpp` dan `src/scheduling_strategy.cpp` | Mengimplementasikan pola *Strategy* (`ISchedulingStrategy`: `RoundRobinStrategy`, `FCFSStrategy`, `SJFStrategy`) dan pola *Factory Method* (`ISchedulingStrategyFactory`).                                              |
| `include/mlq/simulation_types.hpp`                                      | Mendefinisikan tipe data hasil simulasi yang terdiri atas `GanttSegment`, `CompletedProcessRecord`, `SchedulingMetrics`, dan `SimulationResult`.                                                                        |
| `include/mlq/scheduler_observer.hpp` dan `src/scheduler_observer.cpp`   | Mengimplementasikan pola *Observer* (`ISchedulerObserver`: `GanttChartCollector`, `MetricsCollector`, `TraceLogObserver`) untuk memantau peristiwa selama siklus hidup simulasi.                                        |
| `include/mlq/simulation_reporter.hpp` dan `src/simulation_reporter.cpp` | Mengimplementasikan pola *Strategy* untuk pelaporan hasil simulasi (`ISimulationReporter`: `AsciiSimulationReporter`, `MarkdownSimulationReporter`, `CsvSimulationReporter`).                                           |
| `include/mlq/mlq_builder.hpp` dan `src/mlq_builder.cpp`                 | Mengimplementasikan pola *Builder* (`MultiLevelQueueBuilder`) dengan *fluent API* untuk konstruksi `MultiLevelQueue` secara deklaratif.                                                                                 |
| `include/mlq/mlq_scheduler.hpp` dan `src/mlq_scheduler.cpp`             | Mengimplementasikan simulator penjadwalan MLQ (*fixed-priority preemptive* antar-level) yang mengoordinasikan *Strategy*, *Factory Method*, *Observer*, dan *Reporter*.                                                 |
| `include/mlq/commands.hpp` dan `src/commands.cpp`                       | Mengimplementasikan pola *Command* (`ICommand`, `CommandInvoker`, serta perintah konkret untuk setiap operasi MLQ).                                                                                                     |
| `main.cpp`                                                              | Menyediakan antarmuka baris perintah interaktif dengan 15 pilihan menu berbasis *Command* dan *Builder*, serta mode demonstrasi otomatis (`--demo`) menggunakan himpunan data bawaan sebanyak 4 *parent* dan 7 *child*. |
| `tests/*.cpp`                                                           | Memuat 20 pengujian unit otomatis berbasis GoogleTest dan CTest, termasuk rangkaian pengujian `DesignPatternsTest`.                                                                                                     |

### 3.2 Pemetaan Operasi MLL terhadap Antarmuka Domain MLQ

Seluruh operasi dasar struktur data Multi-Linked List dipetakan ke dalam antarmuka pemrograman domain penjadwalan MLQ
sebagaimana tercantum pada tabel berikut.

| Kategori Operasi                                         | Antarmuka dan Fungsi                                                                                                                             |
|----------------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------|
| Operasi *Parent* (`PriorityQueueLevel`)                  | `add_queue_level`, `remove_queue_level`, `find_queue_level`, `print_queue_levels`, `std::formatter<PriorityQueueLevel>`                          |
| Operasi *Child* (`ProcessControlBlock` dan `ReadyQueue`) | `enqueue_process`, `dequeue_process`, `terminate_process`, `find_process_in_level`, `locate_process` (pencarian global), `print_level_processes` |
| Pencetakan Keseluruhan                                   | `print_all`, `std::formatter<MultiLevelQueue>`, `operator<<`                                                                                     |
| Simulasi dan Pelaporan                                   | `MLQScheduler::simulate`, `render_gantt_chart`, `render_metrics_table`                                                                           |

### 3.3 Penerapan *Rule of Five* (*The Big Five*)

Berdasarkan referensi *Data Structures and Algorithm Analysis in C++* karya Mark Allen Weiss (Bab 1.5.5, *The Big
Five*), kelas yang mengelola struktur *linked list* secara langsung tidak dapat mengandalkan fungsi spesial bawaan
kompilator. Penyalinan dangkal (*shallow copy*) hanya menyalin alamat *pointer* dan berisiko menimbulkan *dangling
pointer*, *double free*, maupun *stack overflow* ketika melakukan destruksi rantai `std::unique_ptr` yang panjang. Oleh
karena itu, kedua struktur utama dalam proyek ini, yakni [`ReadyQueue`](include/mlq/ready_queue.hpp) (*child list*)
dan [`MultiLevelQueue`](include/mlq/multi_level_queue.hpp) (*parent list*), mengimplementasikan kelima fungsi spesial
secara eksplisit.

1. Destruktor (`~ReadyQueue()` dan `~MultiLevelQueue()`) memanggil metode `clear()` untuk melepaskan seluruh simpul
   secara iteratif satu per satu. Pendekatan ini mencegah rekursi *call-stack* yang dapat terjadi apabila bergantung
   pada destruktor bawaan pada rantai `std::unique_ptr`.
2. *Copy constructor* (`ReadyQueue(const ReadyQueue&)` dan `MultiLevelQueue(const MultiLevelQueue&)`) melakukan
   penyalinan mendalam (*deep copy*) dengan mengalokasikan simpul baru bagi setiap elemen. Pada `ReadyQueue`, setiap
   `pcb` dimasukkan kembali melalui operasi `enqueue` disertai pembaruan *observer pointer* `tail_` dan `size_`. Pada
   `MultiLevelQueue`, setiap simpul `PriorityQueueLevel` beserta `ready_queue` di dalamnya disalin secara utuh.
   Mekanisme ini turut dimanfaatkan oleh `MLQScheduler::simulate` agar jalannya simulasi tidak memodifikasi struktur MLQ
   asli.
3. *Copy assignment* (`operator=(const ReadyQueue&)` dan `operator=(const MultiLevelQueue&)`) menerapkan idiom
   *copy-and-move* dengan memeriksa kondisi *self-assignment* (`this != &other`), membentuk salinan lokal `copy(other)`,
   kemudian memindahkannya melalui `*this = std::move(copy)` agar aman terhadap pengecualian dan kebocoran memori.
4. *Move constructor* (`ReadyQueue(ReadyQueue&&) noexcept` dan `MultiLevelQueue(MultiLevelQueue&&) noexcept`)
   memindahkan kepemilikan `head_` menggunakan `std::move` serta mengatur ulang atribut sumber (`tail_` menjadi
   `nullptr`, serta `size_` atau `level_count_` menjadi `0` melalui `std::exchange`) pada kompleksitas
   waktu $\mathcal{O}(1)$ tanpa menyalin simpul.
5. *Move assignment* (`operator=(ReadyQueue&&) noexcept` dan `operator=(MultiLevelQueue&&) noexcept`) memeriksa kondisi
   *self-assignment*, memanggil `clear()` untuk membebaskan simpul yang ada sebelumnya, lalu memindahkan kepemilikan
   `head_` dan mengatur ulang objek sumber.

### 3.4 Penerapan Pola Desain (*Design Patterns*)

Untuk menjamin arsitektur perangkat lunak yang dapat digunakan kembali (*reusable*), mudah diperluas sesuai prinsip
*Open/Closed*, serta dapat diuji secara terisolasi, proyek ini menerapkan delapan pola desain dari buku *Design
Patterns: Elements of Reusable Object-Oriented Software* (Gamma dkk., 1994).

| Pola Desain    | Kategori   | Komponen dan Berkas Utama                                                                                                                                                                                                                                                                                                         | Tujuan dan Manfaat                                                                                                                                                                                 |
|----------------|------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Strategy       | Behavioral | `ISchedulingStrategy` (`RoundRobinStrategy`, `FCFSStrategy`, `SJFStrategy`) pada [`scheduling_strategy.hpp`](include/mlq/scheduling_strategy.hpp); `ISimulationReporter` (`AsciiSimulationReporter`, `MarkdownSimulationReporter`, `CsvSimulationReporter`) pada [`simulation_reporter.hpp`](include/mlq/simulation_reporter.hpp) | Mengenkapsulasi algoritma penjadwalan intra-level dan format pelaporan sehingga kebijakan penjadwalan baru maupun format ekspor tambahan dapat diintegrasikan tanpa mengubah `MLQScheduler`.       |
| Factory Method | Creational | `ISchedulingStrategyFactory` dan `DefaultSchedulingStrategyFactory` pada [`scheduling_strategy.hpp`](include/mlq/scheduling_strategy.hpp)                                                                                                                                                                                         | Memusatkan validasi serta instansiasi objek `ISchedulingStrategy` dan memungkinkan injeksi *factory* kustom ke dalam `MLQScheduler`.                                                               |
| Observer       | Behavioral | `ISchedulerObserver` (`GanttChartCollector`, `MetricsCollector`, `TraceLogObserver`) pada [`scheduler_observer.hpp`](include/mlq/scheduler_observer.hpp)                                                                                                                                                                          | Memisahkan perulangan inti simulasi dari pencatatan diagram Gantt, perhitungan metrik sistem operasi, dan *execution trace* sehingga *observer* kustom dapat dipasang atau dilepas secara dinamis. |
| Command        | Behavioral | `ICommand`, `CommandInvoker`, `AddQueueLevelCommand`, `RemoveQueueLevelCommand`, `EnqueueProcessCommand`, `DequeueProcessCommand`, `TerminateProcessCommand`, dan `RunSimulationCommand` pada [`commands.hpp`](include/mlq/commands.hpp)                                                                                          | Membungkus setiap operasi MLQ menjadi objek mandiri yang dapat digunakan ulang lintas antarmuka secara terstruktur.                                                                                |
| Builder        | Creational | `MultiLevelQueueBuilder` pada [`mlq_builder.hpp`](include/mlq/mlq_builder.hpp)                                                                                                                                                                                                                                                    | Menyediakan *fluent API* (`.add_level(...).with_process(...).build()`) untuk menyusun skenario `MultiLevelQueue` secara deklaratif dengan akumulasi validasi menggunakan `std::expected`.          |
| Iterator       | Behavioral | `ReadyQueue::Iterator` dan `ConstIterator` pada [`ready_queue.hpp`](include/mlq/ready_queue.hpp); `MultiLevelQueue::Iterator` dan `ConstIterator` pada [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp)                                                                                                               | Menyediakan antarmuka penelusuran standar (`std::forward_iterator`, `std::ranges`) tanpa mengekspos detail internal *pointer* simpul *linked list*.                                                |
| Facade         | Structural | `MultiLevelQueue` pada [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp) dan `MLQScheduler::print_report` pada [`mlq_scheduler.hpp`](include/mlq/mlq_scheduler.hpp)                                                                                                                                                    | Menyediakan antarmuka tingkat tinggi yang menyederhanakan koordinasi *parent* dan *child linked list*, validasi data, serta subsistem pelaporan.                                                   |
| Adapter        | Structural | Spesialisasi `std::formatter<T>` dan `operator<<` pada [`pcb.hpp`](include/mlq/pcb.hpp), [`ready_queue.hpp`](include/mlq/ready_queue.hpp), [`multi_level_queue.hpp`](include/mlq/multi_level_queue.hpp), dan [`simulation_types.hpp`](include/mlq/simulation_types.hpp)                                                           | Mengadaptasi tipe domain MLQ agar kompatibel langsung dengan fasilitas pemformatan standar C++23 (`std::format`, `std::println`, dan `std::ostream`).                                              |

### 3.5 Panduan Kompilasi dan Eksekusi

Proyek dapat dikompilasi, diuji, dan dijalankan pada lingkungan Windows menggunakan perintah PowerShell berikut.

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

# 5. Eksekusi antarmuka baris perintah interaktif
.\build\mingw-debug\tubes.exe
```

## 4. Hasil Pengujian dan Analisis

### 4.1 Hasil Pengujian Otomatis

Eksekusi pengujian unit otomatis melalui perintah `ctest --preset mingw-debug` menunjukkan bahwa seluruh 20 kasus uji
yang tersebar pada rangkaian `ProcessControlBlockTest`, `ReadyQueueTest`, `MultiLevelQueueTest`, `MLQSchedulerTest`, dan
`DesignPatternsTest` berhasil lulus sepenuhnya tanpa peringatan kompilator pada tingkat pemeriksaan ketat
(`-Wall -Wextra -Wpedantic`).

### 4.2 Hasil Pengujian Manual

Pengujian manual otomatis dijalankan melalui perintah `tubes.exe --demo` dengan skenario bawaan yang terdiri atas empat
tingkat antrean (*parent*) dan tujuh proses (*child*).

#### 4.2.1 Tampilan Struktur Awal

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

#### 4.2.2 Simulasi Penjadwalan CPU MLQ

Visualisasi diagram Gantt beserta hasil perhitungan metrik penjadwalan sistem operasi dari simulasi ditampilkan pada
gambar berikut.

![Hasil Simulasi MLQ CPU Scheduling](screenshots/mlq_simulation.png)

#### 4.2.3 Verifikasi Operasi Penghapusan

Setelah dilakukan serangkaian operasi penghapusan berupa `dequeue_process(1)` terhadap `init_daemon`,
`terminate_process("Batch Process", "backup_worker")`, serta `remove_queue_level(4)` terhadap `Background Process`,
struktur akhir menyisakan tiga tingkat antrean dengan empat proses secara konsisten tanpa kebocoran memori (*memory
leak*).

### 4.3 Analisis Hasil

Berdasarkan keluaran simulasi dan hasil pengujian yang diperoleh, dapat diidentifikasi tiga temuan utama sebagai
berikut:

1. Penegakan prioritas tetap antar-level berjalan sesuai rancangan. Meskipun proses `log_archiver` pada Prioritas 3 (P3)
   telah tiba pada `t = 0`, CPU tetap mendahulukan seluruh proses pada tingkat `System Process` (`t = 0–7`) dan
   `Interactive Process` (`t = 7–18`). Mekanisme ini menghasilkan *response time* (RT) yang sangat rendah bagi proses
   sistem, yakni `RT = 0` dan `RT = 1`.
2. Penjadwalan intra-level mengikuti kebijakan masing-masing tingkat antrean secara konsisten. Pada Prioritas 1 (P1,
   `q = 2`) dan Prioritas 2 (P2, `q = 4`), proses dieksekusi secara bergantian menggunakan algoritma Round Robin
   sehingga menghasilkan 10 kali *context switch*. Sebaliknya, pada P3 yang menerapkan kebijakan FCFS, `log_archiver`
   dan `backup_worker` berjalan hingga selesai tanpa *preemption* internal.
3. Risiko *starvation* pada algoritma MLQ klasik tercermin dari peningkatan *waiting time* (WT) yang signifikan pada
   tingkat prioritas rendah (`WT = 18–23` pada P3 dan Prioritas 4). Apabila proses pada P1 terus berdatangan secara
   berkelanjutan, proses pada tingkat prioritas rendah berpotensi mengalami *starvation*. Keterbatasan ini menjadi
   landasan teoretis bagi pengembangan algoritma Multi-Level Feedback Queue (MLFQ) maupun penerapan mekanisme *aging*.

## 5. Analisis Kompleksitas Algoritma

Analisis kompleksitas waktu dan ruang pada seluruh operasi utama menggunakan notasi variabel berikut:

* $p$ menyatakan jumlah simpul *parent* (`PriorityQueueLevel`).
* $m$ menyatakan jumlah simpul *child* (`ProcessControlBlock`) pada satu tingkat antrean tertentu.
* $N = \sum_{i=1}^{p} m_i$ menyatakan jumlah keseluruhan proses pada struktur MLQ.
* $T$ menyatakan total satuan waktu (*ticks*) eksekusi simulasi CPU.

| Kategori                | Operasi atau Metode                           |                  Kompleksitas Waktu |       Kompleksitas Ruang | Keterangan                                                                                                          |
|-------------------------|-----------------------------------------------|------------------------------------:|-------------------------:|---------------------------------------------------------------------------------------------------------------------|
| ADT Queue               | `ReadyQueue::enqueue`                         |                    $\mathcal{O}(1)$ |         $\mathcal{O}(1)$ | Penyisipan langsung melalui *observer pointer* `tail_`                                                              |
| ADT Queue               | `ReadyQueue::dequeue`                         |                    $\mathcal{O}(1)$ |         $\mathcal{O}(1)$ | Pengambilan langsung dari simpul `head_`                                                                            |
| ADT Queue               | `ReadyQueue::find_process`, `extract_process` |                    $\mathcal{O}(m)$ |         $\mathcal{O}(1)$ | Penelusuran linear pada *singly linked list* *child*                                                                |
| ADT Queue               | `ReadyQueue::clear` (destruktor iteratif)     |                    $\mathcal{O}(m)$ |         $\mathcal{O}(1)$ | Dealokasi iteratif tanpa rekursi *call-stack*                                                                       |
| MLL Parent              | `add_queue_level`                             |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Pemeriksaan duplikasi dan penyisipan terurut berdasarkan prioritas                                                  |
| MLL Parent              | `remove_queue_level`                          |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan penghapusan berjenjang (*cascade clear*) *child* $\mathcal{O}(m)$   |
| MLL Parent              | `find_queue_level`                            |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Pencarian linear berdasarkan prioritas atau nama                                                                    |
| MLL Parent              | `print_queue_levels`                          |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Penelusuran seluruh simpul *parent*                                                                                 |
| MLL Child               | `enqueue_process`                             |                $\mathcal{O}(p + N)$ |         $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$, validasi keunikan PID global $\mathcal{O}(N)$, dan *enqueue* $\mathcal{O}(1)$  |
| MLL Child               | `dequeue_process`                             |                    $\mathcal{O}(p)$ |         $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan *dequeue* FIFO $\mathcal{O}(1)$                                     |
| MLL Child               | `terminate_process`                           |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan penghapusan *child* spesifik $\mathcal{O}(m)$                       |
| MLL Child               | `find_process_in_level`                       |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan pencarian *child* lokal $\mathcal{O}(m)$                            |
| MLL Child               | `locate_process` (global)                     |                $\mathcal{O}(p + N)$ |         $\mathcal{O}(1)$ | Penelusuran seluruh tingkat antrean hingga PID atau nama ditemukan                                                  |
| MLL Child               | `print_level_processes`                       |                $\mathcal{O}(p + m)$ |         $\mathcal{O}(1)$ | Pencarian *parent* $\mathcal{O}(p)$ dilanjutkan pencetakan seluruh *child* $\mathcal{O}(m)$                         |
| MLL Cetak               | `print_all`, `std::format("{}", mlq)`         |                $\mathcal{O}(p + N)$ |     $\mathcal{O}(p + N)$ | Kunjungan setiap simpul *parent* dan *child* tepat satu kali                                                        |
| Simulasi Sistem Operasi | `MLQScheduler::simulate`                      | $\mathcal{O}(N \log N + T \cdot p)$ | $\mathcal{O}(p + N + T)$ | Pengurutan waktu kedatangan dan simulasi per satuan waktu (kebijakan SJF menambah $\mathcal{O}(m)$ saat *dispatch*) |

## 6. Kesimpulan

1. Struktur data Multi-Linked List (MLL) secara alami merepresentasikan arsitektur penjadwalan CPU Multi-Level Queue
   (MLQ), di mana *parent list* menjaga hierarki prioritas dan *child list* mengimplementasikan ADT Queue berbasis
   *linked list* dengan operasi FIFO pada kompleksitas waktu $\mathcal{O}(1)$.
2. Pemanfaatan fitur modern C++23 (`std::unique_ptr`, `std::expected`, `std::optional`, `std::formatter`,
   `std::println`, dan `std::ranges`) bersama penerapan *Rule of Five* serta delapan pola desain Gang of Four
   (*Strategy*, *Factory Method*, *Observer*, *Command*, *Builder*, *Iterator*, *Facade*, dan *Adapter*) menghasilkan
   implementasi yang modular, aman dari kebocoran memori, serta tervalidasi melalui 20 pengujian unit otomatis
   GoogleTest.
3. Penambahan simulator MLQ, visualisasi diagram Gantt, dan perhitungan metrik sistem operasi memperlihatkan secara
   langsung mekanisme kerja serta kompromi (*trade-off*) antara tingkat responsivitas yang tinggi pada proses prioritas
   utama dan potensi *starvation* pada proses berprioritas rendah dalam algoritma MLQ.

## Daftar Pustaka

1. Gamma, E., Helm, R., Johnson, R., & Vlissides, J. (1994). *Design Patterns: Elements of Reusable Object-Oriented
   Software*. Addison-Wesley Professional. ISBN 978-0201633610. (Pola *Creational*: Builder, hlm. 97; Factory Method,
   hlm. 107. Pola *Structural*: Adapter, hlm. 139; Facade, hlm. 185. Pola *Behavioral*: Command, hlm. 233; Iterator,
   hlm. 257; Observer, hlm. 293; Strategy, hlm. 315.)
2. Weiss, M. A. (2014). *Data Structures and Algorithm Analysis in C++* (Edisi ke-4). Pearson. (Bab 1: *The Big Five*,
   dan Bab 3: *Lists, Stacks, and Queues*.)
3. GeeksforGeeks. *Multilevel Queue (MLQ) CPU Scheduling*. Tersedia
   pada: [https://www.geeksforgeeks.org/operating-systems/multilevel-queue-mlq-cpu-scheduling/](https://www.geeksforgeeks.org/operating-systems/multilevel-queue-mlq-cpu-scheduling/).
4. Mayank9804. *OS Scheduling Algorithms*. Repositori GitHub. Tersedia
   pada: [https://github.com/mayank9804/OS-scheduling-algorithms](https://github.com/mayank9804/OS-scheduling-algorithms).
