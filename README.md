# Threads C++ — Concurrency & Low-Latency HFT Learning Lab

A personal C++ concurrency and systems-programming repository focused on building the foundational skills required for **High-Frequency Trading (HFT)** and **ultra-low-latency systems engineering**.

---

## Repository Structure

```text
Threads C++/
├── interview-prep/
│   ├── threads-concurrency.md            # Famous C++ threads, atomics, lock-free & HFT interview Q&As
│   ├── implementing-linux-commands-cpp.md # Implement grep, ls, cat, tail, wc, find, cp/mv & shell in C++
│   └── linux-commands-systems.md         # Frequent Linux command-writing, debugging & kernel interview Q&As
├── t1.cpp                        # Parallel odd/even sum timing with std::thread
├── ways-to-thread-creation.cpp   # 5 ways to launch std::thread (fn ptr, lambda, functor, member fns)
├── join.cpp                      # Thread joining & joinable() safety checks
├── detach.cpp                    # Detaching threads & parent/child lifetime behavior
├── mutex.cpp                     # Race condition demo & basic std::mutex protection
└── README.md
```

### Build & Run Examples

Compile any standalone file with `-pthread` (and `-O2` or `-O3` when benchmarking, or `-fsanitize=thread` when checking for data races):

```bash
# Standard build
g++ -std=c++20 -O2 -Wall -Wextra -pthread mutex.cpp -o build_out && ./build_out

# With ThreadSanitizer (detects data races)
g++ -std=c++20 -g -O1 -fsanitize=thread -pthread mutex.cpp -o build_tsan && ./build_tsan
```

---

## Structured Learning Path for HFT & Low-Latency C++

### Phase 1: Modern C++ Concurrency Fundamentals
Master standard library threading primitives and safe resource management before moving to lock-free code.
- **Thread Lifecycle:** `std::thread`, `std::jthread` (C++20), `std::stop_token`, `join()` vs `detach()`, exception safety.
- **Mutual Exclusion & RAII:** `std::mutex`, `std::recursive_mutex`, `std::shared_mutex` (reader-writer locks), `std::lock_guard`, `std::unique_lock`, `std::scoped_lock` (deadlock-free multi-lock).
- **Coordination:** `std::condition_variable`, spurious wakeups, producer-consumer queues, `std::future` / `std::promise` / `std::packaged_task`.
- **Execution Patterns:** Fixed-size thread pools, work stealing, avoiding dynamic thread creation on critical paths.

### Phase 2: C++ Memory Model, Atomics & Lock-Free Programming
Understand how hardware and compilers reorder instructions, and how to build wait-free/lock-free data structures.
- **Data Races vs Race Conditions:** Undefined behavior in the C++ memory model, happens-before & synchronizes-with relationships.
- **Atomics:** `std::atomic<T>`, `is_lock_free()`, `compare_exchange_weak` vs `compare_exchange_strong` (CAS loops).
- **Memory Orderings:**
  - `memory_order_seq_cst` (default sequential consistency)
  - `memory_order_acquire` / `memory_order_release` (publish-subscribe synchronization)
  - `memory_order_relaxed` (counters/stats with no cross-thread ordering)
- **Lock-Free Pitfalls & Reclamation:** ABA problem, livelock, Hazard Pointers, Epoch-Based Reclamation (EBR), RCU concepts.
- **Core HFT Queues:** Single-Producer Single-Consumer (SPSC) wait-free ring buffer, MPSC / MPMC bounded ring buffers (LMAX Disruptor pattern).

### Phase 3: Mechanical Sympathy, CPU & Memory Architecture
Writing fast C++ means designing for the CPU cache hierarchy and pipeline rather than fighting it.
- **Cache Hierarchy & Locality:** L1/L2/L3 cache latencies, spatial & temporal locality, Structure of Arrays (SoA) vs Array of Structures (AoS), hardware prefetching.
- **False Sharing:** Cache line size (typically 64 bytes), `std::hardware_destructive_interference_size`, padding/aligning with `alignas(64)`.
- **Memory Management:** Eliminating `new`/`delete`/`malloc` from the hot path, arena allocators, slab/object pools, stack & intrusive containers (`std::span`, `std::string_view`, flat hash maps/vectors).
- **CPU Pipeline & Microarchitecture:** Branch prediction & branchless programming (`[[likely]]`/`[[unlikely]]`, conditional moves), instruction-level parallelism (ILP), avoiding virtual dispatch & RTTI on hot paths, `constexpr`/templates for zero-cost abstractions.

### Phase 4: Linux Kernel, OS & Networking for Low Latency
In HFT, kernel transitions, scheduler jitter, and network stack overhead often dominate application logic.
- **Scheduling & Affinity:** CPU pinning (`pthread_setaffinity_np` / `sched_setaffinity`), `isolcpus`, `nohz_full`, IRQ affinity, avoiding context switches.
- **Synchronization Cost:** Kernel futexes (`std::mutex`) vs busy-waiting spinlocks (`_mm_pause()` / `std::this_thread::yield()`), priority inversion.
- **Memory & Virtualization:** TLB misses, Huge Pages (`2MB` / `1GB`), `mlockall` to prevent page faults.
- **Networking & Kernel Bypass:** TCP vs UDP multicast (market data feeds), `epoll` vs busy-polling (`SO_BUSY_POLL`), `io_uring`, Solarflare OpenOnload / `ef_vi`, DPDK, packet parsing without copies.

### Phase 5: Benchmarking, Profiling & HFT Domain Systems
Measure everything rigorously; never optimize blindly.
- **Precision Timing:** `std::chrono::steady_clock` vs `rdtsc` / `rdtscp` (CPU timestamp counter), serializing instructions, measuring tail latency (p50, p99, p99.9, p99.99) instead of only averages.
- **Profiling & Sanitizers:** `perf stat` / `perf record` (cache misses, branch mispredicts), ThreadSanitizer (`-fsanitize=thread`), AddressSanitizer, Compiler Explorer (inspecting assembly).
- **Domain Knowledge:** Limit Order Book (LOB) mechanics, order types (Limit, Market, IOC, FOK), FIX & binary exchange protocols (ITCH / OUCH / SBE), matching engines, risk checks.

---

## Goals To Do

### Foundations (Completed / In Progress)
- [x] Create threads using function pointers, lambdas, functors, and member functions (`ways-to-thread-creation.cpp`)
- [x] Practice `join()` and `joinable()` checks (`join.cpp`)
- [x] Practice `detach()` and thread lifetime management (`detach.cpp`)
- [x] Reproduce a race condition and guard it with `std::mutex` (`mutex.cpp`)
- [x] Measure multi-threaded execution duration with `std::chrono` (`t1.cpp`)

### Concurrency & Synchronization
- [ ] Replace raw `m.lock()` / `m.unlock()` with RAII (`std::lock_guard`, `std::unique_lock`, `std::scoped_lock`)
- [ ] Implement a thread-safe producer-consumer queue using `std::condition_variable`
- [ ] Build a reader-writer example comparing `std::mutex` vs `std::shared_mutex`
- [ ] Build a fixed-size `ThreadPool` header (`include/thread_pool.hpp`) using `std::jthread` / task queue
- [ ] Detect and fix an intentional data race using `-fsanitize=thread`

### Atomics & Lock-Free Data Structures
- [ ] Benchmark `std::mutex` counter vs `std::atomic` (`seq_cst` vs `relaxed`)
- [ ] Implement a spinlock using `std::atomic_flag` with backoff (`_mm_pause()` on x86)
- [ ] Implement a wait-free **SPSC Ring Buffer** (`include/spsc_queue.hpp`) using `acquire`/`release` semantics
- [ ] Demonstrate **false sharing** in a microbenchmark and fix it with `alignas(64)`
- [ ] Implement a bounded MPMC queue and compare throughput & tail latency against mutex-based queues

### Low-Latency C++ & Systems Engineering
- [ ] Write an Object Pool / Arena Allocator with zero heap allocations on the hot path
- [ ] Pin producer and consumer threads to separate CPU cores (`sched_setaffinity`) and measure latency variance
- [ ] Profile cache misses and branch mispredictions using `perf stat`
- [ ] Build a minimal **Limit Order Book** (price-time priority, add/cancel/modify/match) and benchmark p99/p99.9 latency
- [ ] Parse a simulated binary market-data feed (e.g., simplified ITCH messages) zero-copy into the order book

### Interview Prep Practice
- [ ] Code from scratch without references: Bounded Blocking Queue, Writer-Preferred RWLock, Thread Pool, and SPSC Ring Buffer
- [ ] Solve classic concurrency problems (`Print in Order`, `FooBar Alternately`, `Building H2O`, `Dining Philosophers`)
- [ ] Practice Linux command-writing drills (`grep`, `awk`, `sed`, `find`, `xargs`, `lsof`, `ss`, `tcpdump`, `perf`) on real log files
- [ ] Implement Linux CLI tools in C++ (POSIX + multithreading): `cat`, `ls -l/-R`, multithreaded `grep`, `tail -n/-f`, map-reduce `wc`, `find`, and a mini-shell with pipes

---

## Famous Interview Questions (HFT & Top Tech Companies)

Dedicated, revision-ready question banks live in [`interview-prep/`](interview-prep/):

| Guide | What's Inside |
| :--- | :--- |
| **[C++ Threads, Concurrency & HFT Questions](interview-prep/threads-concurrency.md)** | `volatile` vs `std::atomic`, C++ memory orderings (`relaxed` / `acquire-release` / `seq_cst`), false sharing & `alignas(64)`, ABA problem, Meyers' singleton trap, `std::shared_ptr` thread safety, plus full C++20 coding solutions for **Bounded Blocking Queue**, **RWLock**, **Dining Philosophers**, **Thread Pool**, **SPSC Ring Buffer**, and **TTAS Spinlock**. |
| **[Implementing Linux Commands in C++](interview-prep/implementing-linux-commands-cpp.md)** | POSIX & multithreaded C++ implementations + interview follow-ups for **`cat`** (`read`/`write`, `sendfile`), **`ls`** (`opendir`/`readdir`/`lstat`, parallel `-R`), **`grep`** (streaming, `mmap`, thread pool), **`tail -n` / `tail -f`** (backward block seeking, `inotify`), **`wc`** (map-reduce with chunk-boundary word-split fix), **`find`**, **`cp`/`mv`**, and a **mini shell** (`fork`/`execvp`/`pipe`/`dup2`). |
| **[Linux Commands, Troubleshooting & Kernel Questions](interview-prep/linux-commands-systems.md)** | Frequent command-writing one-liners (`grep`, `awk`, `sed`, `find`, `xargs`, log IP/status pipelines), production debugging (`df` vs `du` deleted open files via `lsof +L1`, `ss`, `tcpdump`, `dmesg` OOM killer, `strace`, `perf`), and Linux internals (`fork`/`execve`, zombies vs orphans, `epoll` vs `select`/`poll`, `futex`, huge pages, zero-copy & kernel bypass). |

---

## Study Resources

### Books
1. ***C++ Concurrency in Action* (2nd Ed.) — Anthony Williams**
   The essential reference for `std::thread`, synchronization, the C++ memory model, and lock-free data structures.
2. ***Computer Systems: A Programmer's Perspective (CS:APP)* — Randal E. Bryant & David R. O'Hallaron**
   Deep dive into memory hierarchy, caching, virtual memory, linking, and concurrency at the systems level.
3. ***Systems Performance* (2nd Ed.) — Brendan Gregg**
   Mastering Linux observability, CPU/memory/network bottlenecks, and `perf`.
4. ***The Art of Multiprocessor Programming* — Maurice Herlihy & Nir Shavit**
   Theoretical and practical foundations of lock-free algorithms, consensus, and concurrent data structures.
5. ***Effective Modern C++* — Scott Meyers**
   Essential C++ semantics (move semantics, `std::thread` pitfalls, type deduction, smart pointers).
6. ***Optimized C++* — Kurt Guntheroth**
   Practical techniques for reducing allocations, improving cache use, and optimizing hot loops.

### Conference Talks (YouTube / CppCon)
- **CppCon — Carl Cook:** *"When a Microsecond Is an Eternity: High Performance Trading Systems in C++"*
- **CppCon — David Gross:** *"Low Latency C++ for Fun and Profit"*
- **CppCon — Fedor Pikus:** *"C++ Atomics, from Basic to Advanced. What Do They Really Do?"* and *"Lock-Free Programming in C++"*
- **CppCon — Timur Doumler:** *"Type Punning, Strict Aliasing, and the C++ Memory Model"* / *"C++20 Concurrency"*
- **Herb Sutter:** *"atomic<> Weapons: The C++ Memory Model and Modern Hardware"* (Parts 1 & 2)
- **CppCon — Chandler Carruth:** *"Efficiency with Algorithms, Performance with Data Structures"*

### Articles, Papers & Blogs
- **[cppreference.com — Concurrency Support Library](https://en.cppreference.com/w/cpp/thread)** & **[`std::memory_order`](https://en.cppreference.com/w/cpp/atomic/memory_order)** — Authoritative specification reference.
- **[Preshing on Programming (Jeff Preshing)](https://preshing.com/)** — Classic visual explanations of memory barriers, acquire/release semantics, and lock-free programming.
- **[Erik Rigtorp's Blog](https://rigtorp.se/)** — Practical notes on SPSC queues, low-latency C++, and HFT interview/systems topics.
- **[What Every Programmer Should Know About Memory — Ulrich Drepper](https://people.akkadia.org/drepper/cpumemory.pdf)** — Deep technical paper on DRAM, CPU caches, NUMA, and memory optimization.
- **[LMAX Disruptor Technical Paper](https://lmax-exchange.github.io/disruptor/)** — Mechanical sympathy and ring-buffer architecture in ultra-low-latency trading systems.
- **[1024cores (Dmitry Vyukov)](https://www.1024cores.net/)** — Lock-free algorithms, memory models, and concurrent queue designs.

### Essential Tools
- **[Compiler Explorer (godbolt.org)](https://godbolt.org/)** — Inspect generated x86-64/ARM assembly for atomics, memory barriers, and hot-path functions.
- **[Google Benchmark](https://github.com/google/benchmark)** — Microbenchmarking framework (with CPU cycle/time counters).
- **Linux `perf`** (`perf stat`, `perf record`, `perf report`) & **FlameGraphs** — Hardware performance counters (L1/LLC misses, branch misses, cycles).
- **Sanitizers** — `-fsanitize=thread` (TSan) for data races, `-fsanitize=address,undefined` (ASan/UBSan) for memory and UB bugs.
- **CPU/OS utilities** — `taskset`, `numactl`, `lscpu`, `chrt` for core pinning and topology inspection.
