# Famous Linux Commands, Troubleshooting & Systems Interview Questions

A practical collection of **Linux command-writing challenges**, **production debugging scenarios**, and **kernel/systems internals** frequently asked at FAANG, infrastructure/cloud companies, and HFT firms.

---

## Table of Contents
- [Part 1: Command-Writing Challenges (`grep`, `awk`, `sed`, `find`, Pipes)](#part-1-command-writing-challenges-grep-awk-sed-find-pipes)
- [Part 2: Production Monitoring & Diagnostic Commands](#part-2-production-monitoring--diagnostic-commands)
- [Part 3: Linux Kernel, OS & Low-Latency Networking Internals](#part-3-linux-kernel-os--low-latency-networking-internals)

---

## Part 1: Command-Writing Challenges (`grep`, `awk`, `sed`, `find`, Pipes)

> **Rule of thumb:** `grep` searches lines, `sed` transforms text streams, `awk` parses columns & computes reports, `find` locates files.

### 1. `grep` Questions
1. **Search recursively for `"timeout"` (case-insensitive) with line numbers:**
   ```bash
   grep -rin "timeout" /var/log/
   ```
2. **Exclude lines matching `"200 OK"` (invert match) and show 3 lines of context around errors:**
   ```bash
   grep -v "200 OK" access.log | grep -C 3 "ERROR"
   ```
3. **List only filenames containing a pattern, or count matches per file:**
   ```bash
   grep -rl "std::mutex" .        # filenames only
   grep -rc "std::mutex" .        # counts per file
   ```
4. **Match whole words or extended regex (`OR` condition):**
   ```bash
   grep -w "error" app.log
   grep -E "ERROR|FATAL|PANIC" app.log
   ```

### 2. `awk` Questions
5. **Print the 1st and 4th columns of a space-delimited file, or use a custom delimiter (CSV):**
   ```bash
   awk '{print $1, $4}' access.log
   awk -F',' '{print $1, $3}' trades.csv
   ```
6. **Filter rows where column 3 (e.g., latency in us) exceeds 500:**
   ```bash
   awk '$3 > 500 {print $0}' latencies.txt
   ```
7. **Compute sum and average of the last column (`$NF`):**
   ```bash
   awk '{sum += $NF} END {if (NR > 0) printf "Sum=%d Avg=%.2f\n", sum, sum/NR}' data.txt
   ```
8. **Deduplicate lines while preserving original order (without `sort`):**
   ```bash
   awk '!seen[$0]++' input.txt
   ```

### 3. `sed` Questions
9. **Replace all occurrences of `dev` with `prod` in-place (without creating backup):**
   ```bash
   sed -i 's/dev/prod/g' config.yaml
   ```
   *(Use an alternate delimiter like `sed -i 's|/old/path|/new/path|g' file` when replacing paths.)*
10. **Delete line 5, delete lines 10–20, or delete blank/comment lines:**
    ```bash
    sed '5d' file.txt
    sed '10,20d' file.txt
    sed -i '/^$/d; /^#/d' file.conf
    ```
11. **Print lines between two marker patterns (inclusive):**
    ```bash
    sed -n '/BEGIN_TRACE/,/END_TRACE/p' app.log
    ```

### 4. `find` & `xargs` Questions
12. **Find `.log` files modified in the last 7 days (or last 60 minutes):**
    ```bash
    find /var/log -type f -name "*.log" -mtime -7
    find /var/log -type f -name "*.log" -mmin -60
    ```
13. **Find files larger than 100 MB and inspect or delete them safely:**
    ```bash
    find / -type f -size +100M 2>/dev/null
    find /tmp -type f -size +100M -exec rm -f {} +
    ```
    *Interview follow-up (`\;` vs `+`):* `\;` spawns a separate process per file; `+` batches filenames into minimal command invocations (much faster).
14. **Handle filenames with spaces safely across `find` and `xargs`:**
    ```bash
    find . -type f -name "*.tmp" -print0 | xargs -0 rm -f
    ```
15. **Find-and-replace a symbol across all `.cpp`/`.hpp` files in a repo:**
    ```bash
    grep -rl "old_symbol" src/ | xargs -r sed -i 's/\bold_symbol\b/new_symbol/g'
    ```

### 5. Classic Multi-Pipe One-Liners (Asked Verbatim in Interviews)
16. **Find the top 10 most frequent IP addresses in an Nginx/Apache access log:**
    ```bash
    awk '{print $1}' access.log | sort | uniq -c | sort -nr | head -n 10
    ```
17. **Count occurrences of each HTTP status code (assuming column 9):**
    ```bash
    awk '{counts[$9]++} END {for (code in counts) print code, counts[code]}' access.log | sort -k2 -nr
    ```
18. **Find the top 10 largest files/directories under current directory:**
    ```bash
    du -ah . 2>/dev/null | sort -rh | head -n 10
    ```
19. **Find and kill a running process by command name without matching `grep` itself:**
    ```bash
    pkill -f my_trading_engine
    # Or using ps + bracket trick so grep doesn't match its own process:
    kill -15 $(ps aux | grep '[m]y_trading_engine' | awk '{print $2}')
    ```
20. **Sum the resident memory (RSS) or count threads of a process:**
    ```bash
    ps -eLf | grep '[m]y_app' | wc -l          # count threads
    ps -T -p <PID>                             # show all threads (SPID) of a PID
    ```

---

## Part 2: Production Monitoring & Diagnostic Commands

### 6. Disk Full (`df` shows 100%), but `du` says space is free — Why?
**Classic Scenario:** A running daemon has an open file descriptor to a large log file that was deleted (`rm app.log`). The directory entry is gone (`du` cannot see it), but the kernel does not free the inode/blocks until the last open FD closes (`df` still counts it).
- **Command to find the culprit:**
  ```bash
  lsof +L1
  # or
  lsof | grep deleted
  ```
- **Fix:** Restart/reload the process (or truncate `/proc/<PID>/fd/<FD>` with `: > /proc/<PID>/fd/<FD>` if restarting is undesirable).
- *(Also check inode exhaustion with `df -i` when disk space shows free but writes fail with "No space left on device".)*

### 7. Inspecting Open Ports, Socket Queues & Packets
- **Which process is listening on port `8080`?**
  ```bash
  ss -lntp 'sport = :8080'
  # or
  lsof -i :8080
  ```
- **Check if a TCP/UDP socket buffer is backing up (`Recv-Q` / `Send-Q`):**
  ```bash
  ss -ntuap
  ```
- **Capture packets with `tcpdump` without slow DNS resolution:**
  ```bash
  tcpdump -nnvv -i eth0 port 8080 -w capture.pcap
  tcpdump -nn -r capture.pcap
  ```

### 8. Processes, Signals & CPU/Memory Triage
- **`ps aux` vs `ps -ef`:** `aux` uses BSD syntax (`%CPU`, `%MEM`, `VSZ`, `RSS`, `STAT`); `-ef` uses System V syntax (`UID`, `PID`, `PPID`, `CMD`).
- **Process States (`STAT`):** `R` (running/runnable), `S` (interruptible sleep), `D` (uninterruptible sleep — usually waiting on disk/NFS I/O; **cannot** be killed even with `kill -9`), `Z` (zombie), `T` (stopped).
- **Signals:**
  - `SIGTERM (15)`: Graceful shutdown request (process can catch, flush buffers, close sockets).
  - `SIGKILL (9)`: Immediate kernel termination (cannot be caught/ignored).
  - `SIGHUP (1)`: Reload configuration (convention for daemons).
- **Check if the OOM Killer terminated a process:**
  ```bash
  dmesg -T | grep -i -E "oom|killed process"
  cat /proc/<PID>/oom_score
  ```
- **Monitor context switches, page faults & per-core usage:**
  ```bash
  vmstat 1                  # cs (context switches), si/so (swap), us/sy/wa
  mpstat -P ALL 1           # per-CPU core utilization
  pidstat -w -t -p <PID> 1  # voluntary (cswch/s) vs involuntary (nvcswch/s) context switches per thread
  ```

### 9. Tracing & Low-Latency Profiling (`strace`, `perf`, `taskset`)
- **Trace syscalls and time spent per syscall:**
  ```bash
  strace -f -T -e trace=network ./my_app
  ```
  *(Warning: `strace` pauses the process on every syscall via `ptrace` — never run in latency-sensitive production! Use `perf` or eBPF/`bpftrace` instead.)*
- **Profile CPU cache misses, branch mispredictions & hot functions:**
  ```bash
  perf stat -e cycles,instructions,cache-references,cache-misses,branch-misses,context-switches ./my_app
  perf record -F 99 -g -- ./my_app && perf report
  ```
- **Pin a process to specific CPU cores (2 and 3):**
  ```bash
  taskset -c 2,3 ./my_app
  ```

---

## Part 3: Linux Kernel, OS & Low-Latency Networking Internals

### 10. What happens under the hood when you type a command (e.g., `ls -l`) in Bash?
1. Shell parses input (expands variables, globs, redirections) and checks built-ins (`cd`, `echo`, etc.).
2. Calls `fork()` (or `clone()`) to create a child process using **Copy-On-Write (COW)** page tables.
3. Child sets up file descriptors/redirections (`dup2`) and calls `execve()`, which replaces its address space with the ELF binary (mapping segments and invoking the dynamic linker `ld-linux.so` if dynamically linked).
4. Kernel schedules the child; meanwhile the parent shell calls `waitpid()` to reap the child's exit status.

### 11. Zombie Process vs. Orphan Process
- **Zombie (`Z`):** Process has exited, releasing its memory and FDs, but its entry stays in the process table until the parent reads its exit status via `wait()` / `waitpid()`. You cannot `kill -9` a zombie because it is already dead — kill or fix the parent to reap it.
- **Orphan:** Parent exited while child was still running; kernel reparents the orphan to `init` (PID 1) or a subreaper, which automatically reaps it on exit.

### 12. Virtual Memory, Page Faults & Huge Pages
- **Minor Page Fault:** Page is already in physical RAM (e.g., page cache or newly allocated COW zero-page), kernel just updates the page table entry (PTE). Still costs ~hundreds of nanoseconds to microseconds — dangerous in HFT hot paths.
- **Major Page Fault:** Page must be fetched from disk/swap (milliseconds — catastrophic for latency).
- **Preventing page faults in HFT:** Pre-touch buffers at startup and call `mlockall(MCL_CURRENT | MCL_FUTURE)`.
- **TLB Misses & Huge Pages:** Standard 4 KB pages exhaust the Translation Lookaside Buffer (TLB) for large structures (e.g., deep order books). Using **2 MB or 1 GB Huge Pages** (`hugetlbfs` / `MAP_HUGETLB`) drastically cuts TLB misses and page-walk overhead.

### 13. `select` vs. `poll` vs. `epoll`
- **`select`:** Fixed `FD_SETSIZE` (typically 1024), copies `fd_set` user $\leftrightarrow$ kernel every call, $O(N)$ scan on return.
- **`poll`:** Removes 1024 FD cap, but still passes the full array across user/kernel boundary and scans $O(N)$.
- **`epoll`:** Maintains an interest list (red-black tree) and ready list inside the kernel; `epoll_wait()` returns only ready FDs in $O(k)$ time ($O(1)$ per ready event). Supports **Level-Triggered** (default) and **Edge-Triggered (`EPOLLET`)** modes (which require non-blocking sockets drained until `EAGAIN`).

### 14. How does a Linux `futex` (Fast Userspace Mutex) work?
- **Uncontended case:** Acquires/releases the lock completely in **user space** via an atomic CPU instruction (`LOCK CMPXCHG`) — zero syscalls.
- **Contended case:** Only when a thread fails to acquire the lock does it invoke `futex(FUTEX_WAIT)` to trap into the kernel and sleep on a wait queue until the holder calls `futex(FUTEX_WAKE)`.

### 15. Zero-Copy I/O & Kernel Bypass in HFT
- **Zero-copy Linux syscalls:**
  - `mmap()`: Maps file/device memory directly into user virtual address space.
  - `sendfile()` / `splice()`: Transfers data between file descriptors inside kernel space without copying into user buffers.
- **Why HFT uses Kernel Bypass (Solarflare `ef_vi` / OpenOnload, DPDK, RDMA):**
  The standard kernel TCP/IP stack adds interrupt overhead, `sk_buff` allocations, context switches, and kernel-to-user copies (several microseconds). Kernel bypass maps NIC RX/TX rings directly into user space and **busy-polls** packets straight from the network card, achieving sub-microsecond wire-to-application latency.

### 16. Essential Low-Latency Socket Tuning
- **`TCP_NODELAY`:** Disables **Nagle's algorithm**, which otherwise buffers small outgoing TCP segments waiting for ACKs (adding up to 40–200 ms with delayed ACKs). Mandatory for order entry.
- **`SO_BUSY_POLL`:** Makes the kernel poll the NIC queue briefly before sleeping, reducing wakeup latency.
- **UDP Multicast:** Exchanges broadcast market data feeds over multicast UDP because it avoids TCP head-of-line blocking, ACKs, and retransmission delays (gaps are handled via sequence numbers + recovery/snapshot channels).
