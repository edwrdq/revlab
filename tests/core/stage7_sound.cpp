// The sound of the live engine: faults a recording would show, and the physics that shapes the tone. The engines to try
// come from data/engines, so rotary engines are held to the same limits.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <new>
#include <thread>
#include "audio.hpp"
#include "live.hpp"
#include "presets.hpp"
#include "sound_check.hpp"
#include "test.hpp"
using namespace rl;

// Every use of the heap by this program is counted, so that the sound thread can be shown to make none.
static thread_local long heap_uses = 0;
void* operator new(size_t n) { heap_uses++; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new(size_t n, std::align_val_t a) { heap_uses++; const size_t k = size_t(a); if (void* p = std::aligned_alloc(k, (n + k - 1) / k * k)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete(void* p, std::align_val_t) noexcept { std::free(p); }
void operator delete(void* p, size_t, std::align_val_t) noexcept { std::free(p); }

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
constexpr int kLong = 131072;  // 2.7 s
enum Scene { Idle, Mid, Redline, Lift };
const char* const kScene[] = {"idle", "mid rpm", "redline", "lift"};

struct Heard { SoundCheck q; double rpm; };
Heard play(const std::string& id, Scene m, Live::Spark spark, uint32_t seed, bool hiss = true, std::vector<float>* keep = nullptr) {
  const EngineSpec s = preset(id);
  const double rpm = alias_speed((m == Mid ? 0.5 : 1) * s.redline_rpm, s.cycle_deg());
  Live e(s, tables(), spark, 0, 1, seed);
  e.hiss = hiss;
  if (m != Idle) { e.throttle = 1; e.hold_rpm = rpm; }
  std::vector<float> x(size_t(Live::kRate) * 3);
  e.generate(x.data(), int(x.size()));
  if (m == Lift) { e.hold_rpm = 0; e.throttle = 0; }
  x.resize(kLong);
  e.generate(x.data(), kLong);
  if (keep) *keep = x;
  const bool held = m == Mid || m == Redline;
  return {check_sound(x, held ? rpm : 0, Live::kRate, s.cycle_deg()), held ? rpm : e.rpm.load()};
}
template <class F> void on_four(size_t n, F f) {
  std::atomic<size_t> next{0};
  std::vector<std::thread> th;
  for (int k = 0; k < 4; k++) th.emplace_back([&] { for (size_t i; (i = next++) < n;) f(i); });
  for (auto& t : th) t.join();
}
}  // namespace

// Limit for a click: a sample out of line by more than 40 times the usual. The hiss of the jet raises the usual so far that
// a click could hide in it, so clicks are looked for with the hiss off and everything else as the app plays it. Clipping
// is counted with the hiss on.
TEST(7, "No clipping, no clicks") {
  const auto ids = preset_ids();
  std::vector<Heard> r(ids.size() * 4), bare(r.size());
  std::vector<int> found(r.size());
  constexpr int kPlanted = 10;
  on_four(r.size(), [&](size_t i) {
    r[i] = play(ids[i / 4], Scene(i % 4), Live::Spark::Inline, 1);
    std::vector<float> x;
    bare[i] = play(ids[i / 4], Scene(i % 4), Live::Spark::Inline, 1, false, &x);
    // Could it hear one? Steps of 3% of the peak (-30 dB), which die away over 6 ms, at ten places.
    for (int k = 0; k < kPlanted; k++) {
      auto y = x; const size_t at = size_t(9000 + k * 11003);
      for (size_t j = at; j < y.size() && j < at + 2400; j++) y[j] += float(0.0316 * bare[i].q.peak * std::exp(-double(j - at) / 300));
      found[i] += check_sound(y, 0).jumps > bare[i].q.jumps;
    }
  });
  for (size_t k = 0; k < ids.size(); k++) {
    double clipped = 0, jumps = 0, peak = 0; int heard = 0;
    for (size_t m = 0; m < 4; m++) {
      const auto& q = bare[4 * k + m].q; clipped += double(r[4 * k + m].q.clipped); jumps += double(q.jumps); peak = std::max(peak, r[4 * k + m].q.peak); heard += found[4 * k + m];
      note("%s %s: %zu clicks (largest %.0f dB from the peak), worst sample %.0f times the usual, %d of %d planted clicks found", ids[k].c_str(), kScene[m], q.jumps, q.jump_dB, q.worst_jump, found[4 * k + m], kPlanted);
    }
    char w[120];
    snprintf(w, sizeof w, "%s: clipped samples, idle to lift (loudest %.2f)", ids[k].c_str(), peak); check_max(w, clipped, 0);
    check_max(ids[k] + ": clicks, idle to lift", jumps, 0);
    check_min(ids[k] + ": planted clicks of -30 dB found", 100.0 * heard / (4 * kPlanted), 90, "%");
  }
}

// Harmonics above 24 kHz fold back. At these speeds they land between the true ones, so whatever is found there is a
// fault. Cycles, cylinders and spark are made equal for this, and the hiss is off: they put honest sound there.
TEST(7, "Aliasing") {
  const auto ids = preset_ids();
  std::vector<Heard> r(ids.size() * 2);
  on_four(r.size(), [&](size_t i) { r[i] = play(ids[i / 2], i % 2 ? Redline : Mid, Live::Spark::Off, 0); });
  for (size_t i = 0; i < r.size(); i++) {
    char w[160];
    snprintf(w, sizeof w, "%s at %.0f rpm: loudest line that is no harmonic (%.0f Hz), below the loudest harmonic", ids[i / 2].c_str(), r[i].rpm, r[i].q.between_Hz);
    check_max(w, r[i].q.between_dB, -60, " dB");
  }
}

TEST(7, "No two cycles alike") {
  for (const std::string id : {"v12", "v8", "renesis_hp", "rotor4"}) {
    const EngineSpec s = preset(id);
    Live e(s, tables(), Live::Spark::Inline, 0, 1, 1);
    e.throttle = 1; e.hold_rpm = s.redline_rpm;
    std::vector<float> x(48000 * 2);
    e.generate(x.data(), int(x.size()));
    double last = 0, least = 1e9, sum = 0, sq = 0; int n = 0, same = 0;
    for (int i = 0; i < 48000 * 4 / 48; i++) {
      e.generate(x.data(), 48);
      const double p = e.engine().last(0).imep_Pa;
      if (p == last) continue;
      if (last > 0) { const double d = std::fabs(p / last - 1); least = std::min(least, d); same += d < 1e-6; n++; sum += p; sq += p * p; }
      last = p;
    }
    note("%s at redline: %d cycles of cylinder 1, pressure spread %.2f%%, closest two neighbours %.4f%% apart", id.c_str(), n, 100 * std::sqrt(std::max(sq / n - sum / n * sum / n, 0.0)) / (sum / n), 100 * least);
    check_max(id + ": neighbouring cycles that are the same", same, 0);
    check_min(id + ": cycles compared", n, 100);
    const Heard h = play(id, Redline, Live::Spark::Inline, 1), flat = play(id, Redline, Live::Spark::Off, 0);
    note("%s at redline: one cycle of sound against the next: %.5f alike, %.7f with everything equal", id.c_str(), h.q.same_cycle, flat.q.same_cycle);
    check_max(id + ": likeness of one cycle of sound to the next", h.q.same_cycle, 0.9995);
  }
}

TEST(7, "Throttle to sound, new limit") {
  for (const std::string id : {"v12", "renesis_hp", "rotor4"}) {
  double worst = 0;
  for (int trial = 0; trial < 4; trial++) {
    Live a(preset(id), tables(), Live::Spark::Inline, 0, 1, 1), b(preset(id), tables(), Live::Spark::Inline, 0, 1, 1);
    std::vector<float> x(size_t(Live::kRate * 3 + trial * 1700)), y(x);
    a.generate(x.data(), int(x.size())); b.generate(y.data(), int(y.size()));
    double idle = 0;
    for (size_t i = x.size() - 24000; i < x.size(); i++) idle = std::max(idle, double(std::fabs(x[i])));
    b.throttle = 1;
    x.resize(9600); y.resize(9600);
    a.generate(x.data(), 9600); b.generate(y.data(), 9600);
    size_t i = 0;
    while (i < x.size() && std::fabs(x[i] - y[i]) < 0.25 * idle) i++;
    worst = std::max(worst, 1e3 * double(i) / Live::kRate);
  }
  const double ring = 1e3 * (AudioOut().ring_target.load() + AudioOut::kBlock) / AudioOut::kRate, device = 1e3 * 2 * AudioOut().device_period / AudioOut::kRate;
  note("%s: engine %.1f ms (slowest of 4), ring %.1f ms, device %.1f ms", id.c_str(), worst, ring, device);
  check_max((id == "v12" ? "V12" : id) + ": throttle to sound", worst + ring + device, 50, " ms");
  }
}

TEST(7, "V12 at redline, time and memory") {
  for (const std::string id : {"v12", "rotor4"}) {
  const EngineSpec s = preset(id);
  Live e(s, tables(), Live::Spark::Thread, -1, 1, 1);  // chooses its grid as the app does
  e.throttle = 1; e.hold_rpm = s.redline_rpm;
  std::vector<float> b(96);
  for (int i = 0; i < 500; i++) e.generate(b.data(), 96);
  const long before = heap_uses;
  std::vector<double> ms; ms.reserve(5000);
  const auto w0 = std::chrono::steady_clock::now();
  const long own = heap_uses;
  for (int i = 0; i < 5000; i++) e.generate(b.data(), 96);
  const long used = heap_uses - own;
  const double share = std::chrono::duration<double>(std::chrono::steady_clock::now() - w0).count() / (5000 * 96.0 / Live::kRate);
  (void)before;
  note("%s: grid %d, %d cells, %d threads, 10 s of sound", id.c_str(), e.coarseness(), e.cells(), e.threads());
  check_max((id == "v12" ? "V12" : id) + " at redline: share of real time", 100 * share, 60, "%");
  check_max((id == "v12" ? "" : id + ": ") + std::string("uses of the heap on the sound thread in 10 s"), double(used), 0);
  }
}

TEST(7, "Coarser grid without a gap") {
  for (const std::string id : {"v12", "rotor4"}) {
  const EngineSpec s = preset(id);
  const std::string who = id == "v12" ? "" : id + ": ";
  Live e(s, tables(), Live::Spark::Off, 0, 1, 0);
  e.throttle = 1; e.hold_rpm = 5000;
  std::vector<float> x(96000);
  e.generate(x.data(), 96000);
  x.resize(24000); e.generate(x.data(), 24000);
  const double before = check_sound(x, 0).rms;  // the half second before the change; the first two include the jump from idle
  check_true(who + "a coarser grid is made ready", e.coarsen());
  std::vector<float> y(24000); e.generate(y.data(), 24000);
  check_true(who + "and taken at the next block", e.coarseness() == 1);
  x.insert(x.end(), y.begin(), y.end());
  double step = 0, usual = 0, peak = 0, quiet = 1e9;
  for (size_t i = 1; i < x.size(); i++) { const double d = std::fabs(x[i] - x[i - 1]); if (i > 23990 && i < 24200) step = std::max(step, d); else usual = std::max(usual, d); }
  for (float v : x) peak = std::max(peak, double(std::fabs(v)));
  for (size_t i = 22000; i + 480 < 28000; i += 48) { double q = 0; for (size_t j = i; j < i + 480; j++) q = std::max(q, double(std::fabs(x[j]))); quiet = std::min(quiet, q); }
  check_max(who + "largest step between samples at the change over the largest elsewhere", step / usual, 1.1);
  check_min(who + "quietest 10 ms around it, over the peak: no silence", quiet / peak, 0.2);
  check_range(who + "loudness after over before", check_sound(y, 0).rms / before, 0.8, 1.25);
  }
}

// A standing wave in a closed pipe dies away through the walls. Kirchhoff: alpha = sqrt(w nu / 2) (1 + (g - 1) / sqrt(Pr)) / (r c).
TEST(7, "Pipe wall loss of sound") {
  const GasModel gas(1.0);
  for (int mode : {1, 4}) {
    PipeNet n(gas, true);
    PipeSpec p; p.length_m = 1; p.d0_m = p.d1_m = 0.04; p.wall_K = 300; p.friction = 0; p.loss_K = 0; p.heat = 0;
    const int id = n.add(p, 0.01), N = n.pipes[0].n;
    for (int i = 0; i < N; i++) { const double a = 200 * std::cos(kPi * mode * (i + 0.5) / N), T = 300 * std::pow(1 + a / 1e5, 0.4 / 1.4); n.set_cell(id, i, 1e5 + a, T, 0, 0, 0); }
    n.finish();
    const double c = std::sqrt(1.4 * 287.05 * 300), w = kPi * mode * c, dt = 1e-5, nu = 1.846e-5 / (1e5 / (287.05 * 300));
    auto run = [&](double t0, double t1, double& at) { double m = 0; for (; at < t1; at += dt) { n.step(dt); if (at >= t0) m = std::max(m, std::fabs(n.pressure(id, 0) - n.pressure(id, mode == 1 ? N - 1 : N / mode)) / 2); } return m; };
    double at = 0; const double T = 2 * kPi / w;
    const double a = run(2 * T, 4 * T, at), b = run(12 * T, 14 * T, at);
    const double measured = std::log(a / b) / (10 * T), theory = std::sqrt(w * nu / 2) * (1 + 0.4 / std::sqrt(0.71)) / 0.02;
    note("%.0f Hz: dies away at %.2f per second, theory %.2f", w / (2 * kPi), measured, theory);
    char q[80]; snprintf(q, sizeof q, "%.0f Hz: decay rate over theory", w / (2 * kPi)); check_range(q, measured / theory, 0.7, 1.35);
  }
}

// What an open end sends back, against a shut one, which sends back everything. Levine and Schwinger's result for a pipe
// without a flange, in the form of Norris and Sheng, J. Sound Vib. 135, 1989.
TEST(7, "Open end radiation") {
  const GasModel gas(1.0);
  for (double f : {500.0, 1000.0, 1500.0}) {
    const double c = std::sqrt(1.4 * 287.05 * 300), k = 2 * kPi * f / c, a = 0.03, ka = k * a;
    auto echo = [&](bool open) {
      Reservoir air; air.set(1e5, 300, gas.mix(0, 0), 0, 0);
      PipeNet n(gas);
      PipeSpec p; p.length_m = 8; p.d0_m = p.d1_m = 2 * a; p.wall_K = 300; p.friction = 0; p.loss_K = 0; p.heat = 0;
      const int id = n.add(p, 0.01), N = n.pipes[0].n;
      // a packet of waves on its way to the end at 8 m
      for (int i = 0; i < N; i++) { const double x = (i + 0.5) * 0.01, q = 20 * std::exp(-std::pow((x - 5) / 0.6, 2)) * std::cos(k * (x - 5)); n.set_cell(id, i, 1e5 + q, 300 * std::pow(1 + q / 1e5, 0.4 / 1.4), 0, 0, q / (1e5 / (287.05 * 300) * c)); }
      if (open) { n.pipes[0].end[1] = {&air, 1.0, 0, 0, 1}; n.pipes[0].end[1].mouth_m = a; }
      n.finish();
      const double dt = 1.5e-5;
      for (double t = 0; t < 6 / c; t += dt) { n.step(dt); air.clear(); }
      double e = 0; for (int i = 0; i < N; i++) e += std::pow(n.pressure(id, i) - 1e5, 2);
      return std::sqrt(e);
    };
    const double back = echo(true) / echo(false), theory = (1 + 0.2 * ka - 0.084 * ka * ka) / (1 + 0.2 * ka + 0.416 * ka * ka);
    note("%.0f Hz, k a = %.2f: %.3f comes back, theory %.3f", f, ka, back, theory);
    char q[80]; snprintf(q, sizeof q, "%.0f Hz: part of the wave that comes back, less theory", f); check_range(q, back - theory, -0.05, 0.05);
  }
}
