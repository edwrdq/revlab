#include "prompt.hpp"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace rl { void flush_tiny_numbers() { _mm_setcsr(_mm_getcsr() | 0x8040); } }
#else
namespace rl { void flush_tiny_numbers() {} }
#endif
#ifdef __linux__
#include <cstdio>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace rl {
void run_promptly() {
  // Linux lists the fast cores of Intel's mixed processors here, as "0-11" or "0-3,8". Other machines lack the file.
  if (FILE* f = fopen("/sys/devices/cpu_core/cpus", "r")) {
    cpu_set_t set;
    CPU_ZERO(&set);
    int a = 0, b = 0;
    while (fscanf(f, "%d", &a) == 1) {
      b = a;
      int c = fgetc(f);
      if (c == '-') { if (fscanf(f, "%d", &b) != 1) break; c = fgetc(f); }
      for (int i = a; i <= b && i < CPU_SETSIZE; i++) {
        // one hardware thread of each core: two sound threads on the same core would slow each other down
        int first = i;
        char path[96];
        snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", i);
        if (FILE* q = fopen(path, "r")) { if (fscanf(q, "%d", &first) != 1) first = i; fclose(q); }
        if (first == i) CPU_SET(size_t(i), &set);
      }
      if (c != ',') break;
    }
    fclose(f);
    if (CPU_COUNT(&set) > 1) pthread_setaffinity_np(pthread_self(), sizeof set, &set);
  }
  sched_param p{};
  p.sched_priority = 5;  // low among real-time threads: the sound server and the kernel go first
  if (pthread_setschedparam(pthread_self(), SCHED_RR, &p) != 0) setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), -11);
}
}  // namespace rl
#else
namespace rl { void run_promptly() {} }
#endif
