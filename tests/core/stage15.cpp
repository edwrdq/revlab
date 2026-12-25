// The sound is what the solved flow makes: nothing in it reads the engine's settings.
#include <algorithm>
#include <cmath>
#include "live.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static const auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec four() { return EngineSpec::load(root_path("data/engines/k20a2.json")); }
constexpr int kBins = 720;
struct Heard { std::vector<double> wave; double rms = 0, crest_bar = 0, blowdown_bar = 0; uint64_t firings = 0; int cycles = 0; };
// The mean cycle of the sound against crank angle, held at one speed, all cylinders and cycles alike and without hiss
Heard hear(Live& e, double seconds) {
  Heard h; h.wave.assign(kBins, 0);
  std::vector<double> n(kBins, 0);
  const uint64_t f0 = e.engine().firings();
  // Blowdown: how far the port pressure jumps in the 40 degrees after the exhaust valve starts to open. The highest pressure of
  // the whole cycle won't do: a turning engine without fire also pushes its air out, more slowly and later in the stroke.
  double p_open = 0, jump = 0, sum = 0, last = e.engine().theta();
  const int N = int(seconds * Live::kRate);
  for (int i = 0; i < N; i++) {
    float x; e.generate(&x, 1);
    const double th = e.engine().theta();
    if (th < last) h.cycles++;
    last = th;
    const int b = std::min(int(th / e.engine().chamber().cycle() * kBins), kBins - 1);
    h.wave[size_t(b)] += double(x); n[size_t(b)]++; sum += double(x) * double(x);
    h.crest_bar = std::max(h.crest_bar, e.engine().header_pressure(0) / 1e5);
    const double past = e.engine().local_angle(0) - e.engine().evo_angle(), p = e.engine().header_pressure(0) / 1e5;
    if (past < 0) p_open = 0; else if (past < 40 * kDeg) { if (p_open == 0) { p_open = p; jump = 0; } jump = std::max(jump, p - p_open); h.blowdown_bar = std::max(h.blowdown_bar, jump); }
  }
  for (int b = 0; b < kBins; b++) h.wave[size_t(b)] /= std::max(n[size_t(b)], 1.0);
  h.rms = std::sqrt(sum / N); h.firings = e.engine().firings() - f0;
  return h;
}
double apart(const Heard& a, const Heard& b) {  // rms of the difference over the rms of the first
  double d = 0, s = 0;
  for (int i = 0; i < kBins; i++) { d += std::pow(a.wave[size_t(i)] - b.wave[size_t(i)], 2); s += a.wave[size_t(i)] * a.wave[size_t(i)]; }
  return std::sqrt(d / s);
}
std::unique_ptr<Live> at(const EngineSpec& s, double rpm, uint32_t seed = 0) {
  auto e = std::make_unique<Live>(s, tables(), Live::Spark::Off, 0, 1, seed);
  e->hiss = false; e->throttle = 1; e->hold_rpm = rpm;
  std::vector<float> b(size_t(1.2 * Live::kRate));
  e->generate(b.data(), int(b.size()));
  return e;
}
double dB(double x) { return 20 * std::log10(x); }
}  // namespace

TEST(15, "Fuel cut at a fixed speed") {
  auto e = at(four(), 4000);
  // Hot pipes carry sound faster and warm the air that is pumped through, and since stage 16 they stay hot for half a minute after
  // the fire is out. So each state is heard when its temperatures have settled, which the warm-up speed-up shortens.
  std::vector<float> b(size_t(0.6 * Live::kRate));
  auto settle = [&] { e->speedup = 50; for (int i = 0; i < 15; i++) e->generate(b.data(), int(b.size())); e->speedup = 1; };
  settle();
  const Heard on = hear(*e, 0.5);
  e->fuel = false;
  e->generate(b.data(), int(b.size()));  // burns what is in the runners, blows the pipes clean
  const Heard hot = hear(*e, 0.5);
  settle();
  const Heard off = hear(*e, 0.5);
  e->fuel = true;
  settle();
  const Heard again = hear(*e, 0.5);
  note("4000 rpm, throttle open. Fuel on: %llu burns in %d cycles, blowdown %.2f bar, crest of the cycle %.2f, sound %.4f. Off: %llu, %.2f, %.2f, %.4f. On again: %llu, %.2f, %.2f, %.4f",
       (unsigned long long)on.firings, on.cycles, on.blowdown_bar, on.crest_bar, on.rms, (unsigned long long)off.firings, off.blowdown_bar, off.crest_bar, off.rms, (unsigned long long)again.firings, again.blowdown_bar, again.crest_bar, again.rms);
  note("half a second after the cut, pipes still hot: %llu burns, blowdown %.2f bar, sound %+.1f dB. When they are cold %+.1f dB", (unsigned long long)hot.firings, hot.blowdown_bar, dB(hot.rms / on.rms), dB(off.rms / on.rms));
  check_max("burns right after the cut", double(hot.firings), 0);
  check_range("speed while the fuel is off", e->rpm.load(), 3999, 4001, " rpm");
  check_max("burns with the fuel off", double(off.firings), 0);
  check_max("jump of the pressure as the exhaust valve opens, off over on", off.blowdown_bar / on.blowdown_bar, 0.25);
  check_max("sound with the fuel off, over that with it on", dB(off.rms / on.rms), -6, " dB");
  check_max("back on, the wave is the old one within", 100 * apart(on, again), 1, "%");
}
TEST(15, "Spark timing is heard") {
  EngineSpec s = four();
  const Heard a = hear(*at(s, 4000), 0.5), same = hear(*at(s, 4000), 0.5);
  s.ignition_deg = -15; const Heard late = hear(*at(s, 4000), 0.5);
  note("spark 15 degrees later: wave %.1f%% different, sound %+.1f dB, pulse at the exhaust valve %.2f bar instead of %.2f", 100 * apart(a, late), dB(late.rms / a.rms), late.crest_bar, a.crest_bar);
  check_max("the same engine twice, difference of the wave", 100 * apart(a, same), 0.01, "%");
  check_min("spark 15 degrees later, difference of the wave", 100 * apart(a, late), 5, "%");
}
TEST(15, "Header length is heard") {
  EngineSpec s = EngineSpec::make(Layout::Inline, 4, 86, 86, 58, 400);
  const Heard a = hear(*at(s, 4000), 0.5);
  s.header_mm = 900; const Heard b = hear(*at(s, 4000), 0.5);
  note("header 400 to 900 mm: wave %.1f%% different, sound %+.1f dB", 100 * apart(a, b), dB(b.rms / a.rms));
  check_min("header 900 instead of 400 mm, difference of the wave", 100 * apart(a, b), 5, "%");
}
TEST(15, "Nothing but the flow") {
  // The sound made again from the solved volume flows at the mouths alone, by the formula in docs/AUDIO.md written out a
  // second time here. If the sound code used anything else about the engine, the two would differ.
  double worst = -200;
  for (const char* id : {"k20a2", "v8", "renesis_hp"}) {
    const EngineSpec s = EngineSpec::load(root_path(std::string("data/engines/") + id + ".json"));
    auto live = at(s, 0.5 * s.redline_rpm, 1);  // as the app plays it, but for the hiss
    const Engine& e = live->engine();
    const int N = 24000, from = 6000, two = e.outlets() > 1;
    const double dt = 1.0 / Live::kRate, rho = 99000 / (287.05 * 298.15), r2 = std::hypot(1.0, 1.2);
    const int d2 = int((r2 - 1) / 343 * Live::kRate), di = int(1.5 / 343 * Live::kRate);
    std::vector<double> q1(N), q2(N), qi(N), x(N, 0.0), y(N, 0.0);
    std::vector<float> out(N);
    for (int i = 0; i < N; i++) { live->generate(&out[size_t(i)], 1); q1[size_t(i)] = e.outlet_volume_flow(0); if (two) q2[size_t(i)] = e.outlet_volume_flow(1); qi[size_t(i)] = -e.inlet_volume_flow(); }
    auto slope = [&](const std::vector<double>& q, int i) { return i > 0 ? (q[size_t(i)] - q[size_t(i - 1)]) / dt : 0.0; };
    for (int i = 0; i < N; i++) x[size_t(i)] = rho / (4 * kPi) * (slope(q1, i) / 1.0 + slope(q2, i - d2) / r2 + slope(qi, i - di) / 2.5) / 25.0;  // 25 Pa is full scale
    const double hp = std::exp(-2 * kPi * 20 * dt), lp = 1 - std::exp(-2 * kPi * 9000 * dt);
    double h = 0, a = 0, b = 0, high = 0;
    for (int i = 1; i < N; i++) { h = hp * (h + x[size_t(i)] - x[size_t(i - 1)]); a += lp * (h - a); b += lp * (a - b); y[size_t(i)] = b; }
    double diff = 0, sum = 0;
    for (int i = from; i < N; i++) { diff += std::pow(double(out[size_t(i)]) - y[size_t(i - 48)], 2); sum += std::pow(double(out[size_t(i)]), 2); high = std::max(high, std::fabs(y[size_t(i - 48)])); }
    const double off = 10 * std::log10(diff / sum);
    note("%s: difference %.0f dB below the sound, highest sample %.2f of full scale (the limiter acts from 0.855)", id, -off, high);
    worst = std::max(worst, off);
  }
  check_max("sound against the same made from the solved flows alone, worst of 3 engines", worst, -40, " dB");
}
