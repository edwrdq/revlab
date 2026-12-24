#include "audio.hpp"
#include "prompt.hpp"
#include <algorithm>
#include <chrono>
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#include "miniaudio.h"

namespace rl {
struct AudioOut::Impl { ma_context ctx; ma_device dev; bool ctx_ok = false, dev_ok = false; };
static constexpr uint64_t kRing = 1 << 14;

static void data_cb(ma_device* d, void* out, const void*, ma_uint32 n) {
  static_cast<AudioOut*>(d->pUserData)->callback(static_cast<float*>(out), n);
}
AudioOut::AudioOut() : impl_(new Impl), ring_(kRing) {}
AudioOut::~AudioOut() { stop(); delete impl_; }

// Real-time context: no allocation, no locks, no logging.
void AudioOut::callback(float* out, uint32_t n) {
  const uint64_t t = tail_.load(std::memory_order_relaxed), avail = head_.load(std::memory_order_acquire) - t;
  callbacks.fetch_add(1, std::memory_order_relaxed);
  if (!primed_.load(std::memory_order_relaxed)) {
    if (avail < uint64_t(ring_target.load(std::memory_order_relaxed)) / 2) { std::fill(out, out + n, 0.f); return; }
    primed_.store(true, std::memory_order_relaxed);
  }
  const uint32_t m = uint32_t(std::min<uint64_t>(avail, n));
  const float vol = volume.load(std::memory_order_relaxed);
  for (uint32_t i = 0; i < m; i++) {
    gain_ += (vol - gain_) * 0.002f;  // 10 ms ramp, so volume changes don't click
    out[i] = ring_[(t + i) & (kRing - 1)] * gain_;
  }
  if (m < n) { std::fill(out + m, out + n, 0.f); underruns.fetch_add(1, std::memory_order_relaxed); }
  trace_users_.fetch_add(1);
  if (tracing_.load()) {
    const size_t at = trace_n_.load(std::memory_order_relaxed), k = std::min(size_t(n), trace_.sound.size() - at);
    for (size_t i = 0; i < k; i++) trace_.sound[at + i] = i < m ? ring_[(t + i) & (kRing - 1)] : 0.f;
    if (m < n) { const size_t g = trace_gaps_.fetch_add(1, std::memory_order_relaxed); if (g < trace_.gap_at.size()) trace_.gap_at[g] = uint32_t(at + m); }
    trace_n_.store(at + k, std::memory_order_relaxed);
  }
  trace_users_.fetch_sub(1);
  tail_.store(t + m, std::memory_order_release);
  frames_played.fetch_add(m, std::memory_order_relaxed);
}

void AudioOut::run() {
  run_promptly();
  using clk = std::chrono::steady_clock;
  float buf[kBlock];
  while (running_.load()) {
    const uint64_t h = head_.load(std::memory_order_relaxed);
    if (h - tail_.load(std::memory_order_acquire) >= uint64_t(ring_target.load())) {
      std::this_thread::sleep_for(std::chrono::microseconds(500));
      continue;
    }
    const auto a = clk::now();
    gen_(buf, kBlock);
    const double took = std::chrono::duration<double>(clk::now() - a).count();
    generator_busy_s.store(generator_busy_s.load() + took);
    trace_users_.fetch_add(1);
    if (tracing_.load()) {
      const size_t b = trace_blocks_.load(std::memory_order_relaxed);
      if (b < trace_.block_ms.size()) { trace_.block_ms[b] = float(1e3 * took); trace_.fill_ms[b] = float(1e3 * double(h - tail_.load(std::memory_order_relaxed)) / kRate); trace_blocks_.store(b + 1, std::memory_order_relaxed); }
    }
    trace_users_.fetch_sub(1);
    for (int i = 0; i < kBlock; i++) ring_[(h + uint64_t(i)) & (kRing - 1)] = buf[i];
    head_.store(h + kBlock, std::memory_order_release);
    frames_made.fetch_add(kBlock, std::memory_order_relaxed);
  }
}

void AudioOut::trace_start(double seconds) {
  trace_stop();
  trace_.sound.assign(size_t(seconds * kRate), 0.f);
  trace_.block_ms.assign(size_t(seconds * kRate / kBlock) + 64, 0.f); trace_.fill_ms = trace_.block_ms;
  trace_.gap_at.assign(4096, 0);
  trace_n_ = trace_blocks_ = trace_gaps_ = 0;
  tracing_ = true;
}
AudioOut::Trace AudioOut::trace_stop() {
  tracing_ = false;
  while (trace_users_.load()) std::this_thread::yield();  // a few microseconds at most; the sound threads never wait
  Trace r = std::move(trace_);
  trace_ = Trace();
  r.sound.resize(std::min(r.sound.size(), trace_n_.load())); r.block_ms.resize(std::min(r.block_ms.size(), trace_blocks_.load())); r.fill_ms.resize(r.block_ms.size());
  r.gaps = trace_gaps_; r.gap_at.resize(std::min(r.gap_at.size(), size_t(r.gaps)));
  return r;
}

bool AudioOut::start(Generator g, bool null_device) {
  stop();
  gen_ = std::move(g);
  head_ = tail_ = 0; primed_ = false; gain_ = 0;
  underruns = 0; callbacks = 0; frames_played = 0; frames_made = 0; generator_busy_s = 0;
  auto open = [&](bool null) {
    ma_backend nb = ma_backend_null;
    if (ma_context_init(null ? &nb : nullptr, null ? 1 : 0, nullptr, &impl_->ctx) != MA_SUCCESS) return false;
    impl_->ctx_ok = true;
    ma_device_config c = ma_device_config_init(ma_device_type_playback);
    c.playback.format = ma_format_f32; c.playback.channels = 1; c.sampleRate = kRate;
    c.periodSizeInFrames = ma_uint32(device_period); c.periods = 2;
    c.dataCallback = data_cb; c.pUserData = this;
    if (ma_device_init(&impl_->ctx, &c, &impl_->dev) != MA_SUCCESS) { ma_context_uninit(&impl_->ctx); impl_->ctx_ok = false; return false; }
    impl_->dev_ok = true; is_null = null;
    device_name = impl_->dev.playback.name;
    backend_name = ma_get_backend_name(impl_->ctx.backend);
    device_period_frames = int(impl_->dev.playback.internalPeriodSizeInFrames);
    device_buffer_frames = device_period_frames * int(impl_->dev.playback.internalPeriods);
    return true;
  };
  if (!open(null_device) && (null_device || !open(true))) return false;
  running_ = true;
  thread_ = std::thread([this] { run(); });
  if (ma_device_start(&impl_->dev) != MA_SUCCESS) { stop(); return false; }
  return true;
}
void AudioOut::stop() {
  if (impl_->dev_ok) { ma_device_uninit(&impl_->dev); impl_->dev_ok = false; }
  if (impl_->ctx_ok) { ma_context_uninit(&impl_->ctx); impl_->ctx_ok = false; }
  running_ = false;
  if (thread_.joinable()) thread_.join();
}
}  // namespace rl
