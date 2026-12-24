// One helper thread for work that must be split thousands of times a second. Between two jobs it spins for a tenth of a
// millisecond, then sleeps, so it costs nothing while there is no sound to make.
#pragma once
#include <atomic>
#include <chrono>
#include <immintrin.h>
#include <thread>
#include "prompt.hpp"

namespace rl {
class Team {
 public:
  Team() : thread_([this] { loop(); }) {}
  ~Team() { quit_ = true; go_.fetch_add(1); go_.notify_one(); thread_.join(); }
  Team(const Team&) = delete;
  // f(0) here and f(1) on the helper, both finished on return.
  template <class F> void run(F& f) {
    call_ = [](void* p) { (*static_cast<F*>(p))(1); };
    arg_ = &f;
    const unsigned n = go_.fetch_add(1) + 1;
    if (asleep_.load()) go_.notify_one();
    f(0);
    while (done_.load(std::memory_order_acquire) != n) _mm_pause();
  }

  // f(0) to f(n - 1), each once. The caller works from the front and the helper from the back until they meet, so a
  // helper on a slow core takes less, and each piece mostly stays on the core that had it last.
  template <class F> static void each(Team* team, int n, F& f) {
    if (!team) { for (int i = 0; i < n; i++) f(i); return; }
    alignas(64) std::atomic<int> taken{0};
    auto part = [&](int who) { for (int i = who ? n - 1 : 0; taken.fetch_add(1, std::memory_order_relaxed) < n; i += who ? -1 : 1) f(i); };
    team->run(part);
  }

 private:
  void loop() {
    run_promptly();
    flush_tiny_numbers();
    unsigned seen = 0;
    for (;;) {
      const auto since = std::chrono::steady_clock::now();
      for (int i = 1; go_.load(std::memory_order_acquire) == seen; i++) {
        _mm_pause();
        if (i % 64 == 0 && std::chrono::steady_clock::now() - since > std::chrono::microseconds(100)) {
          asleep_ = true;      // both sides use the strongest ordering, so either run() sees this or wait() sees the new count
          go_.wait(seen);
          asleep_ = false;
        }
      }
      seen++;
      if (quit_) return;
      call_(arg_);
      done_.store(seen, std::memory_order_release);
    }
  }
  alignas(64) std::atomic<unsigned> go_{0};
  alignas(64) std::atomic<unsigned> done_{0};
  alignas(64) std::atomic<bool> asleep_{false}, quit_{false};
  void (*call_)(void*) = nullptr;
  void* arg_ = nullptr;
  std::thread thread_;
};
}  // namespace rl
