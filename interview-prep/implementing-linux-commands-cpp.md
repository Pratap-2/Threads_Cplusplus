# Implementing Linux Commands in C++ (Interview Guide)

Implementing core Unix/Linux CLI utilities in **C++ (with POSIX syscalls & multithreading)** is a very frequent systems/HFT/backend coding interview question. Interviewers use these problems to test:
- **POSIX I/O & Syscalls:** `open`, `read`, `write`, `lseek`, `stat`/`lstat`, `opendir`/`readdir`, `mmap`, `sendfile`, `fork`/`execvp`/`pipe`, `inotify`.
- **Memory & Streaming Discipline:** Processing multi-GB files with $O(1)$ or bounded memory (chunked buffers, backward seeking, `mmap`).
- **Concurrency & Synchronization:** Thread pools, producer-consumer queues, splitting files at clean boundaries, and avoiding interleaved stdout or false sharing.
- **Edge Cases:** Partial `read()`/`write()`, `EINTR`, missing trailing `\n`, symlinks & directory cycles, permissions/UIDs, and binary files.

---

## Table of Contents
1. [`cat` — Buffered Syscall I/O & Zero-Copy](#1-cat--buffered-syscall-io--zero-copy)
2. [`ls` / `ls -l` / `ls -R` — POSIX `opendir`/`readdir`/`lstat` & Parallel Traversal](#2-ls--ls--l--ls--r--posix-opendirreaddirlstat--parallel-traversal)
3. [`grep` / `grep -rn` — Streaming, Recursive & Multithreaded Search (`mmap`)](#3-grep--grep--rn--streaming-recursive--multithreaded-search-mmap)
4. [`tail -n` & `tail -f` — Backward Block Seeking & `inotify` Log Watching](#4-tail--n--tail--f--backward-block-seeking--inotify-log-watching)
5. [`wc` — Map-Reduce Multithreaded Counting (With Boundary Fix)](#5-wc--map-reduce-multithreaded-counting-with-boundary-fix)
6. [`find` — Safe Directory Traversal & Symlink Cycle Prevention](#6-find--safe-directory-traversal--symlink-cycle-prevention)
7. [`cp` / `mv` — Fast File Copy & Cross-Device Fallback](#7-cp--mv--fast-file-copy--cross-device-fallback)
8. [Mini Shell — `fork`, `execvp`, `pipe`, `dup2` & `waitpid`](#8-mini-shell--fork-execvp-pipe-dup2--waitpid)

---

## 1. `cat` — Buffered Syscall I/O & Zero-Copy

### What Interviewers Look For
- Handling both file paths and `stdin` (no arguments or `-`).
- Using fixed-size chunk buffers instead of reading the entire file into `std::string`.
- Handling **partial writes** and `EINTR` in `write()`.
- Follow-ups: `-n` (line numbering) and **zero-copy** optimization (`sendfile()`).

### Reference C++ / POSIX Implementation
```cpp
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

bool write_all(int out_fd, const char* buf, ssize_t len) {
    ssize_t total = 0;
    while (total < len) {
        ssize_t n = ::write(out_fd, buf + total, static_cast<size_t>(len - total));
        if (n < 0) {
            if (errno == EINTR) continue;
            std::perror("write");
            return false;
        }
        total += n;
    }
    return true;
}

bool cat_fd(int in_fd) {
    constexpr size_t kBufSize = 64 * 1024; // 64 KB buffer reduces syscall overhead
    char buf[kBufSize];
    while (true) {
        ssize_t n = ::read(in_fd, buf, kBufSize);
        if (n == 0) break; // EOF
        if (n < 0) {
            if (errno == EINTR) continue;
            std::perror("read");
            return false;
        }
        if (!write_all(STDOUT_FILENO, buf, n)) return false;
    }
    return true;
}

int main(int argc, char* argv[]) {
    if (argc == 1) {
        return cat_fd(STDIN_FILENO) ? 0 : 1;
    }
    int status = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "-") {
            if (!cat_fd(STDIN_FILENO)) status = 1;
            continue;
        }
        int fd = ::open(argv[i], O_RDONLY);
        if (fd < 0) {
            std::perror(argv[i]);
            status = 1;
            continue;
        }
        if (!cat_fd(fd)) status = 1;
        ::close(fd);
    }
    return status;
}
```

### Common Follow-Ups
- **How do you speed up `cat` when copying a file to a pipe/socket?** Use `sendfile(out_fd, in_fd, nullptr, count)` (Linux) to copy directly between kernel page cache and socket/pipe without copying into user space.
- **How do you implement `cat -n`?** Scan bytes in the buffer, printing an incrementing line counter whenever starting a new line (track `at_line_start` across buffer boundaries!).

---

## 2. `ls` / `ls -l` / `ls -R` — POSIX `opendir`/`readdir`/`lstat` & Parallel Traversal

### What Interviewers Look For
- Using `opendir()`, `readdir()`, `closedir()` (or `std::filesystem::directory_iterator`).
- Using **`lstat()` instead of `stat()`** so symlinks show their own metadata (`l` type) rather than following broken/cyclic links.
- Formatting permission bits (`drwxr-xr-x`), link count, owner/group (`getpwuid`/`getgrgid`), size, and mtime (`localtime_r` + `strftime`).
- Skipping `.` and `..` during `-R` recursive listing.

### Reference C++ / POSIX Implementation (`ls -l` + `-a`)
```cpp
#include <algorithm>
#include <ctime>
#include <dirent.h>
#include <grp.h>
#include <iomanip>
#include <iostream>
#include <pwd.h>
#include <string>
#include <sys/stat.h>
#include <vector>

std::string format_mode(mode_t m) {
    std::string s(10, '-');
    if (S_ISDIR(m)) s[0] = 'd';
    else if (S_ISLNK(m)) s[0] = 'l';
    else if (S_ISCHR(m)) s[0] = 'c';
    else if (S_ISBLK(m)) s[0] = 'b';
    else if (S_ISFIFO(m)) s[0] = 'p';
    else if (S_ISSOCK(m)) s[0] = 's';

    const mode_t flags[9] = {S_IRUSR, S_IWUSR, S_IXUSR,
                             S_IRGRP, S_IWGRP, S_IXGRP,
                             S_IROTH, S_IWOTH, S_IXOTH};
    const char chars[3] = {'r', 'w', 'x'};
    for (int i = 0; i < 9; ++i) {
        if (m & flags[i]) s[i + 1] = chars[i % 3];
    }
    return s;
}

void list_dir(const std::string& path, bool show_all, bool long_fmt) {
    DIR* dir = ::opendir(path.c_str());
    if (!dir) {
        std::perror(path.c_str());
        return;
    }
    std::vector<std::string> names;
    while (struct dirent* ent = ::readdir(dir)) {
        std::string name = ent->d_name;
        if (!show_all && name[0] == '.') continue;
        names.push_back(std::move(name));
    }
    ::closedir(dir);

    std::sort(names.begin(), names.end());

    for (const auto& name : names) {
        if (!long_fmt) {
            std::cout << name << '\n';
            continue;
        }
        std::string full = path + "/" + name;
        struct stat st{};
        if (::lstat(full.c_str(), &st) != 0) {
            std::perror(full.c_str());
            continue;
        }
        passwd* pw = ::getpwuid(st.st_uid);
        group* gr = ::getgrgid(st.st_gid);
        char time_buf[32]{};
        std::tm tm_info{};
        ::localtime_r(&st.st_mtime, &tm_info);
        std::strftime(time_buf, sizeof(time_buf), "%b %d %H:%M", &tm_info);

        std::cout << format_mode(st.st_mode) << ' '
                  << std::setw(3) << st.st_nlink << ' '
                  << (pw ? pw->pw_name : std::to_string(st.st_uid)) << ' '
                  << (gr ? gr->gr_name : std::to_string(st.st_gid)) << ' '
                  << std::setw(8) << st.st_size << ' '
                  << time_buf << ' ' << name << '\n';
    }
}
```

### Common Follow-Ups
- **Multithreaded `ls -R`:** Push discovered subdirectories onto a synchronized work queue (`ThreadPool`) and track an `std::atomic<int> active_tasks` counter so workers know when the entire tree traversal is complete (not just when the queue is momentarily empty!).
- **How to resolve symlinks in `-l`?** Use `readlink(full.c_str(), target_buf, sizeof(target_buf) - 1)` when `S_ISLNK(st.st_mode)` is true.

---

## 3. `grep` / `grep -rn` — Streaming, Recursive & Multithreaded Search (`mmap`)

### What Interviewers Look For
- Searching without loading massive files into RAM (or using `mmap` + `std::string_view` for zero-copy line scanning).
- Supporting flags: `-i` (case-insensitive), `-n` (line numbers), `-v` (invert match), `-r` (recursive).
- **Multithreaded `grep`:** Either:
  1. **Multi-file parallelism:** Traverse directories and push file paths to a `ThreadPool`.
  2. **Single huge file parallelism:** `mmap` the file, divide into $N$ byte chunks, adjust chunk boundaries forward to the next `\n` so no line is split across threads, and synchronize output via `std::mutex` (buffering matches locally per thread before printing to avoid lock contention and interleaved lines).

### Reference Multithreaded `grep` (File-Level Thread Pool + Zero-Copy Scanning)
```cpp
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

bool icontains(std::string_view hay, std::string_view needle) {
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
        [](unsigned char a, unsigned char b) {
            return std::tolower(a) == std::tolower(b);
        });
    return it != hay.end();
}

void grep_file(const fs::path& file, const std::string& pattern,
               bool ignore_case, bool show_line_num, std::mutex& out_mtx) {
    std::ifstream in(file);
    if (!in) return;

    std::string line;
    std::string local_buf;
    size_t line_no = 0;

    while (std::getline(in, line)) {
        ++line_no;
        bool matched = ignore_case
            ? icontains(line, pattern)
            : (line.find(pattern) != std::string::npos);

        if (matched) {
            local_buf += file.string();
            if (show_line_num) {
                local_buf += ":" + std::to_string(line_no);
            }
            local_buf += ":" + line + "\n";
        }
    }

    if (!local_buf.empty()) {
        std::lock_guard<std::mutex> lock(out_mtx);
        std::cout << local_buf;
    }
}
```

### Common Follow-Ups
- **Why is `std::regex` slow in hot `grep` loops?** `std::regex` builds/interprets NFA tables slowly; for literal substrings use Boyer-Moore / `std::boyer_moore_searcher` (C++17 `<functional>`) or `memchr` on the first character; for regex use RE2 / Hyperscan.
- **How do you skip binary files like real `grep`?** Check the first 512–4096 bytes for `'\0'` (NUL byte).
- **Deterministic output order in parallel `grep`:** Have each worker store `(file_index, output_string)` or return a `std::future<std::string>` and print in submission order on the main thread.

---

## 4. `tail -n` & `tail -f` — Backward Block Seeking & `inotify` Log Watching

### What Interviewers Look For
- **Never** read an entire 20 GB log file from line 1 just to print the last 10 lines.
- Seek to EOF and read **backwards in chunks** (e.g., 4 KB blocks, not 1 byte per `lseek`/`read` syscall!) until $N$ newlines are found.
- Handle edge cases: file smaller than buffer, empty file, file ending with `\n` vs not ending with `\n`.
- **`tail -f` follow-up:** How to watch new appended lines without busy-spinning 100% CPU (Linux **`inotify`** on `IN_MODIFY`, plus handling log rotation via `IN_MOVE_SELF` / inode change check).

### Reference Block-Based `tail -n`
```cpp
#include <algorithm>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

void tail_n(const char* path, size_t n) {
    if (n == 0) return;
    int fd = ::open(path, O_RDONLY);
    if (fd < 0) {
        std::perror(path);
        return;
    }

    off_t file_size = ::lseek(fd, 0, SEEK_END);
    if (file_size <= 0) {
        ::close(fd);
        return;
    }

    constexpr off_t kBlock = 4096;
    std::vector<char> buf(kBlock);
    off_t pos = file_size;
    size_t newlines = 0;
    off_t start_offset = 0;
    bool skip_trailing_nl = true;

    while (pos > 0) {
        off_t chunk = std::min(kBlock, pos);
        pos -= chunk;
        ::lseek(fd, pos, SEEK_SET);
        ssize_t r = ::read(fd, buf.data(), static_cast<size_t>(chunk));
        if (r <= 0) break;

        for (ssize_t i = r - 1; i >= 0; --i) {
            if (buf[i] == '\n') {
                // Ignore a single trailing newline at the very end of the file
                if (skip_trailing_nl && pos + i == file_size - 1) {
                    skip_trailing_nl = false;
                    continue;
                }
                if (++newlines == n) {
                    start_offset = pos + i + 1;
                    goto print_rest;
                }
            }
            skip_trailing_nl = false;
        }
    }

print_rest:
    ::lseek(fd, start_offset, SEEK_SET);
    ssize_t r;
    while ((r = ::read(fd, buf.data(), buf.size())) > 0) {
        std::cout.write(buf.data(), r);
    }
    ::close(fd);
}
```

### `tail -f` Design Talking Points
1. Print last $N$ lines, remember current `offset = lseek(fd, 0, SEEK_CUR)` and `st_ino`.
2. Initialize `inotify_init1(IN_NONBLOCK)` and `inotify_add_watch(ifd, path, IN_MODIFY | IN_MOVE_SELF | IN_DELETE_SELF)`.
3. Block on `poll()` / `epoll_wait()` on `ifd`:
   - On `IN_MODIFY`: read from `offset` to new EOF; if file shrank (`new_size < offset`, i.e., truncated via `> app.log`), reset `offset = 0`.
   - On `IN_MOVE_SELF`: re-open path if a new inode appeared (logrotate!).

---

## 5. `wc` — Map-Reduce Multithreaded Counting (With Boundary Fix)

### What Interviewers Look For
- Counting lines (`\n`), words (whitespace $\rightarrow$ non-whitespace transitions), and bytes.
- Using `mmap()` to divide a large file into $K$ contiguous byte slices across $K$ threads.
- **The Classic Bug Interviewers Catch:** If a word spans the boundary between Chunk 0 and Chunk 1 (e.g., `"hel"` at end of Chunk 0, `"lo"` at start of Chunk 1), counting each chunk naively counts it as **2 words** instead of 1!

### Reference Boundary-Safe Map-Reduce `wc`
```cpp
#include <cctype>
#include <cstddef>
#include <thread>
#include <vector>

struct WcChunkResult {
    size_t lines = 0;
    size_t words = 0;
    size_t bytes = 0;
    bool starts_with_word = false;
    bool ends_with_word = false;
};

WcChunkResult count_slice(const char* data, size_t len) {
    WcChunkResult res;
    res.bytes = len;
    if (len == 0) return res;

    res.starts_with_word = !std::isspace(static_cast<unsigned char>(data[0]));
    res.ends_with_word   = !std::isspace(static_cast<unsigned char>(data[len - 1]));

    bool in_word = false;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        if (c == '\n') ++res.lines;
        if (std::isspace(c)) {
            in_word = false;
        } else if (!in_word) {
            in_word = true;
            ++res.words;
        }
    }
    return res;
}

// Reduction across ordered chunks:
// total_words = sum(chunk[i].words) - count(i where chunk[i-1].ends_with_word && chunk[i].starts_with_word)
```
*(Note: Always cast `char` to `unsigned char` before `std::isspace` to avoid Undefined Behavior on negative signed `char` values!)*

---

## 6. `find` — Safe Directory Traversal & Symlink Cycle Prevention

### What Interviewers Look For
- Supporting `-name` (glob/substring), `-type f|d|l`, `-size +100M`, `-maxdepth N`.
- **Avoiding Infinite Loops:** Never follow directory symlinks unless `-L` is given (use `lstat` / `fs::symlink_status`), or track visited `(st_dev, st_ino)` pairs in a hash set if following symlinks.
- **Parallel `find`:** Using a work-stealing or shared `ThreadPool` queue + active-task counter so large directory trees saturate I/O concurrency without spawning unbounded threads (`ulimit -u` / stack exhaustion).

---

## 7. `cp` / `mv` — Fast File Copy & Cross-Device Fallback

### What Interviewers Look For
- **`cp`:** Open source (`O_RDONLY`), `fstat()` to get `st_mode`, open destination (`O_WRONLY | O_CREAT | O_TRUNC`, `st.st_mode`), copy in 64 KB chunks (or `copy_file_range` / `sendfile`), handle partial writes and `EINTR`, preserve permissions (`fchmod`), check `close()` return value!
- **`mv`:** Call `rename(src, dst)` first — $O(1)$ atomic metadata update on the **same filesystem**. If `rename()` fails with `errno == EXDEV` (cross-filesystem move), fall back to copy-to-temp-file-on-target-FS + `fsync` + atomic `rename` + `unlink(src)`.

---

## 8. Mini Shell — `fork`, `execvp`, `pipe`, `dup2` & `waitpid`

### What Interviewers Look For
- Built-ins (`cd`, `exit`) **must** execute in the parent shell process (a child process calling `chdir()` wouldn't change the parent shell's working directory!).
- Spawning external commands: `fork()` $\rightarrow$ child handles I/O redirection (`open` + `dup2(fd, STDIN_FILENO/STDOUT_FILENO)` + `close(fd)`) $\rightarrow$ `execvp(argv[0], argv.data())` $\rightarrow$ parent calls `waitpid(pid, &status, 0)`.
- **Pipelines (`cmd1 | cmd2`):**
  1. `int pipefd[2]; pipe(pipefd);`
  2. Fork child 1 (`cmd1`): `dup2(pipefd[1], STDOUT_FILENO)`, close both `pipefd[0]` and `pipefd[1]`, `execvp`.
  3. Fork child 2 (`cmd2`): `dup2(pipefd[0], STDIN_FILENO)`, close both `pipefd[0]` and `pipefd[1]`, `execvp`.
  4. **Critical Bug Interviewers Check:** The **parent must also close both `pipefd[0]` and `pipefd[1]`** before `waitpid()`, otherwise `cmd2` never sees `EOF` on stdin and hangs forever!
