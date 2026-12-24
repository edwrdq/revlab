// A few threads that share out rows of a mesh many thousand times a second and wait for each other in between.
#pragma once
#include <atomic>
#include <functional>
#include <immintrin.h>
#include <thread>
#include <vector>

namespace rl {
class Crew {
 public:
  explicit Crew(int n) : n_(n < 1 ? 1 : n) {}
  int size() const { return n_; }
  // f(who) on every thread, who = 0 on this one. Threads live as long as f runs; inside they meet at wait().
  void run(const std::function<void(int)>& f) {
    std::vector<std::thread> t;
    for (int i = 1; i < n_; i++) t.emplace_back([&, i] { f(i); });
    f(0);
    for (auto& x : t) x.join();
  }
  void wait() {
    if (n_ == 1) return;
    const unsigned r = round_.load(std::memory_order_relaxed);
    if (in_.fetch_add(1, std::memory_order_acq_rel) == n_ - 1) { in_.store(0, std::memory_order_relaxed); round_.store(r + 1, std::memory_order_release); return; }
    for (int k = 0; round_.load(std::memory_order_acquire) == r; k++) if (k < 4000) _mm_pause(); else std::this_thread::yield();
  }
  // rows [a, b) of `rows` for this thread
  std::pair<int, int> part(int who, int rows) const { return {rows * who / n_, rows * (who + 1) / n_}; }
 private:
  int n_;
  alignas(64) std::atomic<int> in_{0};
  alignas(64) std::atomic<unsigned> round_{0};
};
}  // namespace rl
