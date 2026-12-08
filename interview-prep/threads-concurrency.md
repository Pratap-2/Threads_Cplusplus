# Famous C++ Multithreading, Concurrency & HFT Interview Questions

A curated question bank covering conceptual, hardware-level, and coding interview questions frequently asked at **HFT firms** (Citadel, Jane Street, Jump Trading, HRT, Optiver, Tower Research) and **top tech/systems companies**.

---

## Table of Contents
- [Part 1: Core C++ Threading & Synchronization (Conceptual)](#part-1-core-c-threading--synchronization-conceptual)
- [Part 2: C++ Memory Model, Atomics & Hardware Mechanics](#part-2-c-memory-model-atomics--hardware-mechanics)
- [Part 3: Classic Multithreading Coding Questions (With C++ Solutions)](#part-3-classic-multithreading-coding-questions-with-c-solutions)

---

## Part 1: Core C++ Threading & Synchronization (Conceptual)

### 1. Process vs. Thread — what is shared and what is isolated?
- **Process:** Isolated virtual address space, file descriptor table (unless cloned with flags), security context, and heap/global data. Context switching between processes requires switching page tables (`CR3` on x86), which can incur TLB flushes (mitigated by PCID).
- **Thread:** Shares the process's virtual address space, heap, global/static variables, and open file descriptors, while maintaining its own **stack**, **registers** (including instruction pointer), **thread-local storage (`thread_local`)**, and **scheduling state**.

### 2. `join()` vs. `detach()` vs. `std::jthread` (C++20)
- **`join()`:** Blocks the calling thread until the target thread finishes and reclaims its OS resources. Calling `join()` or `detach()` twice, or destroying a `joinable()` `std::thread` without joining/detaching it, calls `std::terminate()`.
- **`detach()`:** Separates the thread of execution from the `std::thread` object (daemonizes it). Dangerous if the detached thread holds references/pointers to local variables or globals destroyed during `main()` exit.
- **`std::jthread` (C++20):** Automatically joins in its destructor (RAII) and supports cooperative cancellation via `std::stop_token` / `request_stop()`.

### 3. Mutex vs. Recursive Mutex vs. Shared Mutex vs. Semaphore vs. Spinlock
| Primitive | Ownership | Behavior on Contention | Typical Use Case |
| :--- | :--- | :--- | :--- |
| `std::mutex` | Exclusive | Sleeps via OS (`futex` on Linux) | General critical sections |
| `std::recursive_mutex` | Exclusive (same thread can relock) | Sleeps via OS | Recursive algorithms (usually a design smell) |
| `std::shared_mutex` | Shared (readers) / Exclusive (writer) | Sleeps via OS | Read-heavy configs/lookup tables |
| `std::counting_semaphore` (C++20) | No ownership (any thread can `release()`) | Sleeps via OS | Resource pools, signaling |
| Spinlock (`std::atomic_flag`) | Exclusive | Busy-waits in user space | Very short critical sections (nanoseconds), pinned threads |

### 4. `std::lock_guard` vs. `std::unique_lock` vs. `std::scoped_lock`
- **`std::lock_guard`:** Minimal RAII wrapper; locks on construction, unlocks on destruction. Cannot be unlocked early or moved.
- **`std::unique_lock`:** Movable, supports deferred locking (`std::defer_lock`), timed locking, and manual `lock()`/`unlock()`. **Required by `std::condition_variable::wait()`**, which unlocks the mutex while sleeping and re-locks it upon wakeup.
- **`std::scoped_lock` (C++17):** Variadic RAII wrapper that locks multiple mutexes simultaneously using a deadlock-avoidance algorithm (replaces `std::lock(m1, m2)` + `std::adopt_lock`).

### 5. What are spurious wakeups in `std::condition_variable`, and how do you handle them?
A waiting thread may wake up from `cv.wait()` even though no thread called `notify_one()` or `notify_all()` (due to OS/futex signal behavior), or another consumer may steal the work before the woken thread acquires the mutex.
- **Rule:** Always pass a predicate (or check the condition in a `while` loop):
  ```cpp
  cv.wait(lock, [&] { return !queue.empty() || stop; });
  ```

### 6. Deadlock, Livelock, Starvation & Priority Inversion
- **Deadlock (4 Coffman conditions):** Mutual exclusion, Hold and wait, No preemption, Circular wait. Break circular wait via **consistent lock ordering** or **`std::scoped_lock(m1, m2)`**.
- **Livelock:** Threads actively change state in response to each other without making progress (e.g., two threads both politely releasing and retrying locks in lockstep). Fix with randomized exponential backoff.
- **Starvation:** A thread never gets CPU time or lock access (e.g., continuous readers starving a writer).
- **Priority Inversion:** A high-priority thread waits on a lock held by a low-priority thread that gets preempted by a medium-priority thread. Fix via **priority inheritance** (`PTHREAD_PRIO_INHERIT`) or avoiding locks altogether.

### 7. Can `volatile` be used for thread synchronization in C++?
**No.**
- `volatile` only tells the compiler not to optimize away or reorder accesses to that variable *within the single thread's abstract machine* (intended for memory-mapped I/O, hardware registers, or `sig_atomic_t` signal handlers).
- It provides **no atomicity** (e.g., `++x` is still read-modify-write) and **no happens-before / memory visibility guarantees** across CPU cores. Always use `std::atomic<T>`.

### 8. Is `std::shared_ptr` thread-safe?
- **Control block (reference counts):** **Yes** — incrementing/decrementing strong and weak ref-counts is atomic. Multiple threads can safely copy and destroy separate `shared_ptr` instances pointing to the same object.
- **Managed object (`*ptr`):** **No** — concurrent reads/writes to the underlying object still require external synchronization.
- **Same `shared_ptr` instance:** **No** — reading and resetting the *same* `shared_ptr` object concurrently is a data race (use `std::atomic<std::shared_ptr<T>>` in C++20).

### 9. How does Meyers' Singleton work in C++11+, and why do HFT systems avoid it on the hot path?
Since C++11, initialization of function-local `static` variables is guaranteed thread-safe ("magic statics"). Under the hood, the compiler emits a guard variable (`__cxa_guard_acquire` / atomic check + branch) checked on **every call** to the function.
In ultra-low-latency HFT hot paths, that hidden branch and atomic load/fence adds instruction overhead and potential branch misprediction. HFT systems initialize singletons/resources eagerly during **cold startup**.

---

## Part 2: C++ Memory Model, Atomics & Hardware Mechanics

### 10. Data Race vs. Race Condition
- **Data Race (Undefined Behavior):** Two or more threads access the same memory location concurrently, at least one is a write, and they are not ordered by synchronization (e.g., non-atomic shared variable).
- **Race Condition (Logic Bug):** Program correctness depends on the relative timing/interleaving of threads (e.g., check-then-act across two separate mutex-protected calls). Even with zero data races, a program can still have a race condition.

### 11. Explain C++ Memory Orderings (`std::memory_order`)
1. **`memory_order_relaxed`:** Guarantees atomicity of the operation itself, **no ordering/synchronization** across threads. Ideal for statistics counters or shutdown flags when no other data depends on them.
2. **`memory_order_release` (stores) & `memory_order_acquire` (loads):** Establishes a **synchronizes-with** relationship. All writes before a `release` store in Thread A are visible after Thread B performs an `acquire` load that reads the stored value.
   - *On x86-64:* Normal `MOV` loads/stores already have acquire/release hardware semantics; the compiler mainly suppresses compile-time reordering.
   - *On ARM64:* Maps to `LDAR` / `STLR` instead of full barriers.
3. **`memory_order_acq_rel`:** Used on read-modify-write operations (`fetch_add`, `compare_exchange`) that act as both acquire and release.
4. **`memory_order_seq_cst` (default):** Enforces a single global total order across all `seq_cst` operations. On x86-64, `seq_cst` stores typically emit `XCHG` or `MOV` + `MFENCE`, which stalls the CPU store buffer and is noticeably slower than `release`.

### 12. `compare_exchange_weak` vs. `compare_exchange_strong`
- **`weak`** is allowed to fail **spuriously** even when `*this == expected` (common on LL/SC architectures like ARM/POWER). Always use it inside a CAS `while` loop because it can avoid an extra inner retry loop in hardware.
- **`strong`** never fails spuriously; prefer it when doing a single conditional attempt without a loop.

### 13. What is False Sharing, and how do you fix it?
Two threads on different CPU cores modify **independent variables** that happen to sit on the **same 64-byte CPU cache line**.
- Under the **MESI/MOESI** cache coherence protocol, each write invalidates the cache line in the other core's L1/L2 cache, causing expensive **cache line ping-ponging** across the interconnect.
- **Fix:** Align/pad hot per-thread or producer/consumer variables onto separate cache lines:
  ```cpp
  struct alignas(64) PaddedCounter { // or std::hardware_destructive_interference_size
      std::atomic<uint64_t> value{0};
  };
  ```

### 14. What is the ABA Problem in lock-free programming, and how do you solve it?
In a CAS-based lock-free stack/queue, Thread 1 reads head = `A` (with `A->next = B`) and gets preempted. Thread 2 pops `A`, pops `B`, and pushes `A` back (or frees `A` and `malloc` reuses the same address for a new node). Thread 1 resumes, runs `CAS(head, A, B)` — it succeeds because `head` is still `A`, even though `B` may now be freed or corrupt!
- **Solutions:**
  1. **Tagged / Versioned Pointers:** Pack a monotonic version counter alongside the pointer (e.g., 128-bit double-width CAS `cmpxchg16b` on x86-64, or packing a 16-bit tag into unused upper virtual address bits).
  2. **Safe Memory Reclamation (SMR):** **Hazard Pointers** or **Epoch-Based Reclamation (EBR)** so nodes cannot be freed/reused while another thread still holds a reference.

### 15. Why do HFT interviews focus on Tail Latency (p99 / p99.99) and Deterministic Multithreading?
- Average latency hides rare stalls (OS preemption, mutex sleep, page fault, GC/malloc lock) that cause missed fills or stale quotes during market bursts.
- For backtesting/simulation, deterministic multithreading avoids OS-scheduler-dependent ordering by assigning monotonic sequence IDs or processing events in deterministic epochs.

---

## Part 3: Classic Multithreading Coding Questions (With C++ Solutions)

### 16. Print Odd and Even / FooBar Alternately (LeetCode 1115)
**Ask:** Two threads alternate printing `foo` and `bar` $N$ times.
```cpp
#include <condition_variable>
#include <functional>
#include <mutex>

class FooBar {
    int n_;
    std::mutex mtx_;
    std::condition_variable cv_;
    bool foo_turn_ = true;

public:
    explicit FooBar(int n) : n_(n) {}

    void foo(std::function<void()> printFoo) {
        for (int i = 0; i < n_; ++i) {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [this] { return foo_turn_; });
            printFoo();
            foo_turn_ = false;
            cv_.notify_one();
        }
    }

    void bar(std::function<void()> printBar) {
        for (int i = 0; i < n_; ++i) {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [this] { return !foo_turn_; });
            printBar();
            foo_turn_ = true;
            cv_.notify_one();
        }
    }
};
```
*(Follow-up: Can also be solved in C++20 with two `std::binary_semaphore`s.)*

---

### 17. Print in Order (LeetCode 1114) / Building H2O (LeetCode 1117)
- **Print in Order:** Maintain `int step = 1;` protected by `std::mutex` + `std::condition_variable`. Thread 2 waits for `step == 2`, increments to `3`, and calls `notify_all()`.
- **Building H2O:** Maintain `int h_count = 0;` (or semaphores `h_sem(2)` and `o_sem(0)`). Two hydrogen threads release `o_sem`, and one oxygen thread resets by releasing `h_sem` twice (or use `std::barrier` in C++20).

---

### 18. Bounded Blocking Queue (Producer-Consumer)
**Ask:** Fixed-capacity thread-safe queue where `push()` blocks when full and `pop()` blocks when empty.
```cpp
#include <condition_variable>
#include <mutex>
#include <queue>
#include <utility>

template <typename T>
class BoundedBlockingQueue {
    std::queue<T> queue_;
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::condition_variable not_full_;
    std::condition_variable not_empty_;

public:
    explicit BoundedBlockingQueue(std::size_t capacity) : capacity_(capacity) {}

    void push(T item) {
        std::unique_lock<std::mutex> lock(mtx_);
        not_full_.wait(lock, [this] { return queue_.size() < capacity_; });
        queue_.push(std::move(item));
        lock.unlock(); // avoid waking consumer onto a contended mutex
        not_empty_.notify_one();
    }

    T pop() {
        std::unique_lock<std::mutex> lock(mtx_);
        not_empty_.wait(lock, [this] { return !queue_.empty(); });
        T item = std::move(queue_.front());
        queue_.pop();
        lock.unlock();
        not_full_.notify_one();
        return item;
    }
};
```

---

### 19. Readers-Writers Lock (Writer-Preference to Prevent Writer Starvation)
**Ask:** Allow concurrent readers or one exclusive writer, without starving writers under heavy read load.
```cpp
#include <condition_variable>
#include <mutex>

class RWLock {
    std::mutex mtx_;
    std::condition_variable cv_readers_;
    std::condition_variable cv_writers_;
    int active_readers_ = 0;
    int waiting_writers_ = 0;
    bool writer_active_ = false;

public:
    void lock_read() {
        std::unique_lock<std::mutex> lock(mtx_);
        // Block new readers if a writer is active OR waiting (prevents writer starvation)
        cv_readers_.wait(lock, [this] { return !writer_active_ && waiting_writers_ == 0; });
        ++active_readers_;
    }

    void unlock_read() {
        std::unique_lock<std::mutex> lock(mtx_);
        if (--active_readers_ == 0 && waiting_writers_ > 0) {
            cv_writers_.notify_one();
        }
    }

    void lock_write() {
        std::unique_lock<std::mutex> lock(mtx_);
        ++waiting_writers_;
        cv_writers_.wait(lock, [this] { return !writer_active_ && active_readers_ == 0; });
        --waiting_writers_;
        writer_active_ = true;
    }

    void unlock_write() {
        std::unique_lock<std::mutex> lock(mtx_);
        writer_active_ = false;
        if (waiting_writers_ > 0) {
            cv_writers_.notify_one();
        } else {
            cv_readers_.notify_all();
        }
    }
};
```

---

### 20. Dining Philosophers (Deadlock-Free)
**Ask:** 5 philosophers, 5 forks; avoid deadlock when picking up left and right forks.
```cpp
#include <array>
#include <mutex>

class DiningPhilosophers {
    std::array<std::mutex, 5> forks_;

public:
    template <typename Fn>
    void wantsToEat(int philosopher, Fn pickLeft, Fn pickRight, Fn eat, Fn putLeft, Fn putRight) {
        int left = philosopher;
        int right = (philosopher + 1) % 5;

        // std::scoped_lock acquires both mutexes deadlock-free (or order by min/max index)
        std::scoped_lock lock(forks_[left], forks_[right]);
        pickLeft();
        pickRight();
        eat();
        putLeft();
        putRight();
    }
};
```

---

### 21. Fixed-Size Thread Pool (With `std::future` Return & Graceful Shutdown)
**Ask:** Build a thread pool supporting arbitrary callable tasks returning futures, with clean destruction.
```cpp
#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

class ThreadPool {
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mtx_;
    std::condition_variable cv_;
    bool stop_ = false;

public:
    explicit ThreadPool(std::size_t num_threads) {
        for (std::size_t i = 0; i < num_threads; ++i) {
            workers_.emplace_back([this] {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(mtx_);
                        cv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });
                        if (stop_ && tasks_.empty()) return;
                        task = std::move(tasks_.front());
                        tasks_.pop();
                    }
                    task();
                }
            });
        }
    }

    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>> {
        using R = std::invoke_result_t<F, Args...>;
        auto task = std::make_shared<std::packaged_task<R()>>(
            [fn = std::forward<F>(f), ... largs = std::forward<Args>(args)]() mutable {
                return std::invoke(std::move(fn), std::move(largs)...);
            });
        std::future<R> fut = task->get_future();
        {
            std::lock_guard<std::mutex> lock(mtx_);
            if (stop_) throw std::runtime_error("submit on stopped ThreadPool");
            tasks_.emplace([task] { (*task)(); });
        }
        cv_.notify_one();
        return fut;
    }

    ~ThreadPool() {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            stop_ = true;
        }
        cv_.notify_all();
        for (auto& w : workers_) {
            if (w.joinable()) w.join();
        }
    }
};
```

---

### 22. Wait-Free SPSC Lock-Free Ring Buffer (Classic HFT Question)
**Ask:** Pass messages between 1 producer thread and 1 consumer thread with zero locks, zero heap allocations on hot path, and no false sharing.
```cpp
#include <array>
#include <atomic>
#include <cstddef>
#include <new>

template <typename T, std::size_t CapacityPow2>
class SPSCQueue {
    static_assert((CapacityPow2 & (CapacityPow2 - 1)) == 0, "Capacity must be a power of 2");
    static constexpr std::size_t Mask = CapacityPow2 - 1;

    alignas(64) std::atomic<std::size_t> head_{0}; // written by producer
    alignas(64) std::atomic<std::size_t> tail_{0}; // written by consumer
    alignas(64) std::array<T, CapacityPow2> buffer_{};

public:
    bool try_push(const T& item) {
        const std::size_t h = head_.load(std::memory_order_relaxed);
        const std::size_t next = (h + 1) & Mask;
        if (next == tail_.load(std::memory_order_acquire)) {
            return false; // full
        }
        buffer_[h] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool try_pop(T& out) {
        const std::size_t t = tail_.load(std::memory_order_relaxed);
        if (t == head_.load(std::memory_order_acquire)) {
            return false; // empty
        }
        out = buffer_[t];
        tail_.store((t + 1) & Mask, std::memory_order_release);
        return true;
    }
};
```
**Key talking points interviewers check:**
1. Why `alignas(64)` on `head_` and `tail_`? Prevents **false sharing** between producer and consumer cores.
2. Why `relaxed` when reading your *own* index (`head_` in `try_push`)? Only the producer writes `head_`.
3. Why `acquire` on the *other* thread's index and `release` when publishing your own? Ensures `buffer_[h] = item` happens-before the consumer reads `buffer_[t]`.
4. Optimization: Cache the last observed remote `tail_` / `head_` locally in producer/consumer to avoid cross-core cache reads on every push/pop!

---

### 23. TTAS Spinlock (`std::atomic_flag` + CPU Pause Hint)
**Ask:** Why is a naive Test-and-Set spinlock slow under contention, and how do you improve it?
- Naive `while (flag.test_and_set(acquire))` executes an atomic RMW instruction on every iteration, generating constant cache invalidation traffic across cores.
- **TTAS (Test-and-Test-and-Set):** Read with `relaxed` load (shared cache hit!) until it looks free, only then attempt `exchange`/`test_and_set`, and emit `_mm_pause()` (x86) to reduce pipeline/power penalty and memory-order violations on spin exit.
