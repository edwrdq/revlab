#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstring>
#include <ctime>
#include "audio.hpp"
#include "engine.hpp"
#include "live.hpp"
#include "scenes.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
std::vector<float> hold(Live& e, double rpm, double warm_s, double s) {
  e.throttle = 1; e.hold_rpm = rpm;
  std::vector<float> x(size_t(std::lround(std::max(warm_s, s) * Live::kRate)));
  e.generate(x.data(), int(std::lround(warm_s * Live::kRate)));
  x.resize(size_t(std::lround(s * Live::kRate)));
  e.generate(x.data(), int(x.size()));
  return x;
}
void fft(std::vector<std::complex<double>>& a) {
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
  for (size_t len = 2; len <= n; len <<= 1) {
    const std::complex<double> w = std::polar(1.0, -2 * kPi / double(len));
    for (size_t i = 0; i < n; i += len) { std::complex<double> q = 1; for (size_t k = 0; k < len / 2; k++) { const auto u = a[i + k], v = a[i + k + len / 2] * q; a[i + k] = u + v; a[i + k + len / 2] = u - v; q *= w; } }
  }
}
struct Spectrum { std::vector<double> power; double df; };
Spectrum spectrum(const std::vector<float>& x) {  // Hann window, power per bin
  size_t n = 1; while (n * 2 <= x.size()) n *= 2;
  std::vector<std::complex<double>> a(n);
  for (size_t i = 0; i < n; i++) a[i] = double(x[i]) * (0.5 - 0.5 * std::cos(2 * kPi * double(i) / double(n)));
  fft(a);
  Spectrum s{std::vector<double>(n / 2), double(Live::kRate) / double(n)};
  for (size_t i = 0; i < n / 2; i++) s.power[i] = std::norm(a[i]);
  return s;
}
double near(const Spectrum& s, double hz) { double p = 0; const int c = int(std::lround(hz / s.df)); for (int k = c - 3; k <= c + 3; k++) if (k > 0 && k < int(s.power.size())) p += s.power[size_t(k)]; return p; }
double cpu_s() { timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return double(t.tv_sec) + 1e-9 * double(t.tv_nsec); }
}  // namespace

TEST(7, "Live torque against Solve") {
  const double rpms[] = {2000, 3500, 5000, 6500, 8000};
  const EngineSpec s = preset("k20a2");
  const auto r = sweep(s, tables(), Calibration(), std::vector<double>(rpms, rpms + 5), 4);
  for (int g = 0; g < 3; g++) for (int i = 0; i < 5; i++) {
    Live e(s, tables(), Live::Spark::Inline, g);
    hold(e, rpms[i], 2.0, 0.1);
    double sum = 0; int n = 0;
    std::vector<float> b(480);
    for (int k = 0; k < 100; k++) { e.generate(b.data(), 480); sum += e.torque_mean(); n++; }
    char w[80];
    snprintf(w, sizeof w, "grid %d, %.0f rpm: live %.1f, solve %.1f N m, difference", g, rpms[i], sum / n, r[size_t(i)].torque_Nm);
    check_max(w, 100 * std::fabs(sum / n / r[size_t(i)].torque_Nm - 1), 10, "%");
  }
}

TEST(7, "Firing note") {
  for (double rpm : {2500.0, 4000.0, 6000.0}) {
    Live e(preset("k20a2"), tables(), Live::Spark::Inline, 0);
    const Spectrum s = spectrum(hold(e, rpm, 1.0, 1.4));
    size_t b = 1;
    for (size_t i = size_t(15 / s.df); i < s.power.size(); i++) if (s.power[i] > s.power[b]) b = i;
    char w[80];
    snprintf(w, sizeof w, "inline-4 at %.0f rpm: strongest peak %.1f Hz, firing %.1f Hz, error", rpm, double(b) * s.df, rpm / 30);
    check_max(w, 100 * std::fabs(double(b) * s.df / (rpm / 30) - 1), 2, "%");
  }
}

TEST(7, "Cross-plane and flat-plane V8") {
  double share[2];
  for (int flat = 0; flat < 2; flat++) {
    Json j = Json::parse(read_file(root_path("data/engines/v8.json")));
    if (flat) j.set("crank", "flat-plane");
    Live e(EngineSpec::from_json(j), tables(), Live::Spark::Inline, 0);
    const double rpm = 3000;
    const Spectrum s = spectrum(hold(e, rpm, 1.0, 1.4));
    double half = 0, all = 0;
    for (int k = 1; k <= 24; k++) { const double p = near(s, 0.5 * k * rpm / 60); all += p; if (k % 2) half += p; }
    share[flat] = half / all;
    note("%s: %.3g%% of the energy in the first 12 orders is at half orders (%.1f dB)", flat ? "flat-plane" : "cross-plane", 100 * share[flat], 10 * std::log10(share[flat] + 1e-30));
  }
  check_min("cross-plane: share at half orders", 100 * share[0], 5, "%");
  check_min("cross-plane over flat-plane, half-order share", 10 * std::log10(share[0] / std::max(share[1], 1e-30)), 20, " dB");
}

TEST(7, "Sound quality") {
  for (const char* scene : {"idle", "rev", "limiter", "pull"}) {
    Live e(preset("k20a2"), tables(), Live::Spark::Inline, 0);
    const Scene q = play_scene(e, scene);
    double hi = 0, rlo = 1e9, rhi = 0; bool finite = true; size_t at_ceiling = 0;
    for (float v : q.sound) { finite &= std::isfinite(v); hi = std::max(hi, double(std::fabs(v))); at_ceiling += std::fabs(v) >= 0.9499f; }
    for (size_t i = q.rpm.size() / 4; i < q.rpm.size(); i++) { rlo = std::min(rlo, q.rpm[i]); rhi = std::max(rhi, q.rpm[i]); }
    char w[96];
    snprintf(w, sizeof w, "%s: every sample is a number", scene); check_true(w, finite);
    snprintf(w, sizeof w, "%s: samples at the ceiling (loudest %.3f, %.0f to %.0f rpm)", scene, hi, rlo, rhi); check_max(w, double(at_ceiling), 0);
    if (!strcmp(scene, "idle")) check_range("idle holds its speed over the last 6 s, lowest over highest", rlo / rhi, 0.8, 1);
  }
  Live e(preset("k20a2"), tables(), Live::Spark::Inline, 0);
  const std::vector<float> x = hold(e, 5000, 1.5, 30);
  auto jump = [&](double from, double to) { double m = 0; for (size_t i = size_t(from * Live::kRate) + 1; i < size_t(to * Live::kRate); i++) m = std::max(m, double(std::fabs(x[i] - x[i - 1]))); return m; };
  const double a = jump(0, 3), b = jump(0, 30);
  note("5000 rpm: largest step between samples %.4f in 3 s, %.4f in 30 s", a, b);
  check_max("largest sample step, 30 s over 3 s", b / a, 1.1);
}

TEST(7, "Throttle to sound") {
  // Two engines with the same history; one gets the throttle. The sound has answered when they differ by a quarter of
  // the idle's own peak. Then it still waits in the ring and in the device.
  double worst = 0;
  for (int trial = 0; trial < 4; trial++) {
    Live a(preset("k20a2"), tables(), Live::Spark::Inline, 0), b(preset("k20a2"), tables(), Live::Spark::Inline, 0);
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
  note("engine %.1f ms (slowest of 4), ring %.1f ms, device %.1f ms", worst, ring, device);
  check_max("throttle to sound", worst + ring + device, 60, " ms");
}

TEST(7, "Two threads, same answer") {
  for (const char* id : {"k20a2", "v12"}) {
    std::vector<double> flow[2];
    for (int k = 0; k < 2; k++) {
      Team team;
      Engine e(preset(id), tables(), Calibration(), Live::grid_for(0));
      e.team = k ? &team : nullptr; e.omega = 6000 * 2 * kPi / 60; e.spark_mode = Engine::SparkMode::Map; e.spark_deg = 20;
      for (int i = 0; i < 12000; i++) { e.step(std::min(e.max_dt(), 1.0 / Live::kRate)); flow[k].push_back(e.outlet_flow(0)); }
    }
    char w[80];
    snprintf(w, sizeof w, "%s: 12000 steps give the same flow to the last bit", id);
    check_true(w, flow[0] == flow[1]);
  }
}

TEST(7, "Speed") {
  for (const char* id : {"k20a2", "v12"}) {
    EngineSpec s = preset(id);
    s.limit_rpm = 8400;
    Live e(s, tables(), Live::Spark::Thread);  // chooses its grid as the app does
    hold(e, 8400, 0.5, 0.1);
    const auto w0 = std::chrono::steady_clock::now();
    const double c0 = cpu_s();
    std::vector<float> b(96);
    const int blocks = 2500;  // 5 s of sound
    for (int k = 0; k < blocks; k++) e.generate(b.data(), 96);
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - w0).count() / (blocks * 96.0 / Live::kRate), cpu = (cpu_s() - c0) / (blocks * 96.0 / Live::kRate);
    check_max(std::string(id) + ": threads, the spark search included", e.threads(), 3);
    note("%s at 8400 rpm: grid %d, %d cells, sound thread %.0f%% of real time, all threads %.0f%% of one core", s.name.c_str(), e.coarseness(), e.cells(), 100 * wall, 100 * cpu);
    if (!strcmp(id, "k20a2")) check_max("4 cylinders at 8400 rpm, all threads, share of one core", 100 * cpu, 50, "%");
    else { check_max("V12 at 8400 rpm: time needed over time played", 100 * wall, 100, "%"); }
  }
}
