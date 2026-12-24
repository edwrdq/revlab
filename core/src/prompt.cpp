#include "prompt.hpp"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace rl { void flush_tiny_numbers() { _mm_setcsr(_mm_getcsr() | 0x8040); } }
#else
namespace rl { void flush_tiny_numbers() {} }
#endif
#ifdef __linux__
#include <cstdio>
#include <mutex>
#include <set>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace rl {
namespace {
bool fast_cores(cpu_set_t& set, bool one_per_core) {  // false where all cores are alike, or nobody says which are fast
  // Linux lists the fast cores of Intel's mixed processors here, as "0-11" or "0-3,8". Other machines lack the file.
  if (FILE* f = fopen("/sys/devices/cpu_core/cpus", "r")) {
    CPU_ZERO(&set);
    int a = 0, b = 0;
    while (fscanf(f, "%d", &a) == 1) {
      b = a;
      int c = fgetc(f);
      if (c == '-') { if (fscanf(f, "%d", &b) != 1) break; c = fgetc(f); }
      for (int i = a; i <= b && i < CPU_SETSIZE; i++) {
        // one hardware thread of each core: two sound threads on the same core would slow each other down
        int first = i;
        if (!one_per_core) { CPU_SET(size_t(i), &set); continue; }
        char path[96];
        snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", i);
        if (FILE* q = fopen(path, "r")) { if (fscanf(q, "%d", &first) != 1) first = i; fclose(q); }
        if (first == i) CPU_SET(size_t(i), &set);
      }
      if (c != ',') break;
    }
    fclose(f);
    return CPU_COUNT(&set) > 1;
  }
  return false;
}
}  // namespace
void run_promptly() {
  cpu_set_t set;
  if (fast_cores(set, true)) pthread_setaffinity_np(pthread_self(), sizeof set, &set);
  sched_param p{};
  p.sched_priority = 5;  // low among real-time threads: the sound server and the kernel go first
  if (pthread_setschedparam(pthread_self(), SCHED_RR, &p) != 0) setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), -11);
}
void run_on_fast_cores() {
  cpu_set_t set;
  if (fast_cores(set, false)) pthread_setaffinity_np(pthread_self(), sizeof set, &set);
}
namespace {
std::mutex list_mutex;
std::set<pid_t> list;                            // threads that work in the background
bool keep_free = false;
void place(pid_t t) {
  cpu_set_t fast, all;
  if (!fast_cores(fast, false)) return;
  CPU_ZERO(&all);
  const long n = sysconf(_SC_NPROCESSORS_CONF);
  for (long i = 0; i < n && i < CPU_SETSIZE; i++) if (!keep_free || !CPU_ISSET(size_t(i), &fast)) CPU_SET(size_t(i), &all);
  if (CPU_COUNT(&all) >= 4) sched_setaffinity(t, sizeof all, &all);
}
struct Listed {
  pid_t id = pid_t(syscall(SYS_gettid));
  Listed() { std::lock_guard<std::mutex> l(list_mutex); list.insert(id); place(id); }
  ~Listed() { std::lock_guard<std::mutex> l(list_mutex); list.erase(id); }
};
}  // namespace
void run_in_background() {
  setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), 19);
  thread_local Listed me;
  (void)me;
}
void keep_fast_cores_free(bool on) {
  std::lock_guard<std::mutex> l(list_mutex);
  if (on == keep_free) return;
  keep_free = on;
  for (pid_t t : list) place(t);
}
}  // namespace rl
#else
namespace rl { void run_promptly() {} void run_on_fast_cores() {} void run_in_background() {} void keep_fast_cores_free(bool) {} }
#endif
