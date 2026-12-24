// Sound output. A generator thread fills a lock-free ring, the device callback drains it.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace rl {
class AudioOut {
 public:
  using Generator = std::function<void(float*, int)>;  // mono samples, called on the generator thread
  static constexpr int kRate = 48000;
  static constexpr int kBlock = 96;  // samples per generator call: 2 ms

  AudioOut();
  ~AudioOut();
  // null_device uses miniaudio's null backend, for machines with no sound hardware.
  // Falls back to it, and says so in device_name, when no device opens.
  bool start(Generator g, bool null_device);
  void stop();
  bool running() const { return running_.load(); }

  std::atomic<float> volume{0.5f};
  std::atomic<uint64_t> underruns{0}, callbacks{0}, frames_played{0}, frames_made{0};
  int device_period = 120;  // samples the device asks for at a time, 2.5 ms; it holds two of them
  std::atomic<int> ring_target{768};  // samples kept ready: 16 ms. Measured least: 8.5 ms, and 5 ms for the V12 with every core busy
  std::atomic<double> generator_busy_s{0};
  std::string device_name, backend_name;
  int device_period_frames = 0, device_buffer_frames = 0;
  bool is_null = false;

  void callback(float* out, uint32_t n);  // called by the device only

  // A recording of what the device was given, before the volume, and of what each block cost. Everything is allocated by
  // trace_start; the two sound threads only write into it. A gap is recorded as the zeros the device got.
  struct Trace {
    std::vector<float> sound, block_ms, fill_ms;  // fill: sound left in the ring as each block was begun
    std::vector<uint32_t> gap_at;                 // samples into the recording
    uint64_t gaps = 0;
  };
  void trace_start(double seconds);
  Trace trace_stop();  // also ends the recording

 private:
  void run();
  struct Impl;
  Impl* impl_;
  Generator gen_;
  std::vector<float> ring_;
  std::atomic<uint64_t> head_{0}, tail_{0};
  std::atomic<bool> running_{false}, primed_{false};
  std::thread thread_;
  float gain_ = 0;
  Trace trace_;
  std::atomic<bool> tracing_{false};
  std::atomic<int> trace_users_{0};
  std::atomic<size_t> trace_n_{0}, trace_blocks_{0}, trace_gaps_{0};
};
}  // namespace rl
