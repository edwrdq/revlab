// Live temperature: where the heat goes, what it does to the engine, and what stops it.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <thread>
#include "live.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static const auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec engine(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
// The engine as it was when data/reference/*_phase_a.txt was written. The two Hondas have newer data since (docs/BREATHING_DATA.md),
// and those files say what the solver gave for the old. An engine whose data never changed has no copy there.
EngineSpec engine_then(const std::string& id) { const std::string p = root_path("data/reference/engines/" + id + ".json"); return std::ifstream(p).good() ? EngineSpec::load(p) : engine(id); }
struct Set { double rpm = 0, throttle = 1, speedup = 20, radiator = 1, air_C = 25, stat_C = 78; bool cold = false, then = false; };
std::unique_ptr<Live> make(const std::string& id, const Set& s) {
  auto e = std::make_unique<Live>(s.then ? engine_then(id) : engine(id), tables(), Live::Spark::Inline, 0, 1, 1);
  e->speedup = s.speedup; e->radiator = s.radiator; e->ambient_K = s.air_C + kCelsius; e->thermostat_K = s.stat_C + kCelsius;
  e->start_heat(s.cold); e->throttle = s.throttle; e->hold_rpm = s.rpm;
  return e;
}
void run(Live& e, double seconds) { std::vector<float> b(480); for (int i = 0, n = int(seconds * 100); i < n; i++) e.generate(b.data(), 480); }
double mean_torque(Live& e, double seconds) { std::vector<float> b(480); double s = 0; const int n = int(seconds * 100); for (int i = 0; i < n; i++) { e.generate(b.data(), 480); s += e.torque_Nm; } return s / n; }
double C(const std::atomic<double>& K) { return K.load() - kCelsius; }
// independent cases side by side, 4 at once
void together(const std::vector<std::function<void()>>& jobs) {
  std::atomic<size_t> next{0};
  auto work = [&] { for (size_t k; (k = next++) < jobs.size();) jobs[k](); };
  std::vector<std::thread> t; for (int i = 0; i < 3; i++) t.emplace_back(work);
  work(); for (auto& x : t) x.join();
}
std::map<std::string, std::map<double, double>> torques(const char* file) {  // of the end of phase A: engine, rpm, N m
  std::map<std::string, std::map<double, double>> r; std::ifstream f(root_path(std::string("data/reference/") + file));
  for (std::string l; std::getline(f, l);) { if (l.empty() || l[0] == '#') continue; std::istringstream s(l); std::string id, w; double rpm, T; s >> id >> rpm >> w >> T; r[id][rpm] = T; }
  return r;
}
constexpr const char* kFour[] = {"k20a2", "f20c", "renesis_hp", "renesis_std"};
}  // namespace

TEST(16, "Heat in, heat out, heat stored") {
  struct Case { const char* id; Set s; double seconds; double in = 0, out = 0, stored = 0, steam = 0, gas = 0, rub = 0, book_gas = 0, book_rub = 0; };
  std::vector<Case> cs = {{"k20a2", {5000, 1, 1, 1, 25, 78, true}, 6}, {"k20a2", {7900, 1, 20, 0.3}, 12}, {"renesis_hp", {8000, 1, 20}, 10}, {"v8", {3000, 0.3, 20, 1, 25, 78, true}, 6}};
  std::vector<std::function<void()>> jobs;
  for (auto& c : cs) jobs.push_back([&c] {
    auto e = make(c.id, c.s);
    // Added up here a second time, outside the heat model: what the gas gave the chamber walls, by the ledger of the cylinders, and what friction took.
    const HeatModel& h = e->engine().heat; const double s0 = h.stored_J(), g0 = e->engine().ledger().heat_J;
    double rub = 0; float x; const int N = int(c.seconds * Live::kRate);
    for (int i = 0; i < N; i++) { e->generate(&x, 1); rub += e->engine().friction_torque() * e->engine().omega / Live::kRate; }
    const auto& b = h.books();
    c.in = b.in; c.out = b.out; c.stored = h.stored_J() - s0; c.steam = b.steam;
    c.gas = std::fabs(e->engine().ledger().heat_J - g0); c.rub = rub; c.book_gas = b.cylinders / c.s.speedup; c.book_rub = b.friction / c.s.speedup;
  });
  together(jobs);
  double worst = 0, gas = 0, rub = 0;
  for (auto& c : cs) {
    note("%s at %.0f rpm, %s, %.0f s of heat: in %.0f kJ, out %.0f (steam %.0f), stored %.0f. Chamber walls %.1f kJ by the cylinders, %.1f by the masses. Friction %.1f and %.1f",
         c.id, c.s.rpm, c.s.cold ? "from cold" : "from warm", c.seconds * c.s.speedup, c.in / 1e3, c.out / 1e3, c.steam / 1e3, c.stored / 1e3, c.gas / 1e3, c.book_gas / 1e3, c.rub / 1e3, c.book_rub / 1e3);
    worst = std::max(worst, 100 * std::fabs(c.in - c.out - c.stored) / c.in);
    gas = std::max(gas, 100 * std::fabs(c.book_gas / c.gas - 1)); rub = std::max(rub, 100 * std::fabs(c.book_rub / c.rub - 1));
  }
  check_max("heat in minus heat out against heat stored, worst of 4 runs, of the heat in", worst, 1, "%");
  check_max("heat the masses got from the chambers against what the gas lost there", gas, 1, "%");
  check_max("heat they got from friction against the work friction took", rub, 1, "%");
}
TEST(16, "Cold start settles at the thermostat") {
  struct Case { const char* id; double stat; double early = 0, end = 0, drift = 0, open = 0, oil = 0; };
  std::vector<Case> cs = {{"k20a2", 78}, {"k20a2", 90}, {"renesis_hp", 82}, {"v12", 78}};
  std::vector<std::function<void()>> jobs;
  for (auto& c : cs) jobs.push_back([&c] {
    auto e = make(c.id, {3000, 0.4, 50, 1, 20, c.stat, true}); e->fan = 1;  // air through the radiator, as in a moving car
    run(*e, 0.4); c.early = C(e->gauge.coolant_K);
    run(*e, 17); const double a = C(e->gauge.coolant_K); run(*e, 3); c.end = C(e->gauge.coolant_K); c.drift = std::fabs(c.end - a); c.open = e->gauge.thermostat_open; c.oil = C(e->gauge.oil_K);
  });
  together(jobs);
  double below = 1e9, above = 1e9, drift = 0, early = 0;
  for (auto& c : cs) {
    note("%s, thermostat %.0f C: coolant %.0f C after 20 s, settles at %.1f with the thermostat %.0f%% open, oil %.0f", c.id, c.stat, c.early, c.end, 100 * c.open, c.oil);
    below = std::min(below, c.end - c.stat); above = std::min(above, c.stat + 12 - c.end); drift = std::max(drift, c.drift); early = std::max(early, c.early);
  }
  check_max("coolant 20 s after a start at 20 C, warmest of 4", early, 40, " C");
  check_min("settled coolant above where the thermostat starts to open, least of 4", below, 0, " C");
  check_min("and below where it is fully open", above, 0, " C");
  check_max("drift in the last 150 s of heat", drift, 0.5, " C");
}
TEST(16, "Sustained full load: small radiator and big radiator") {
  struct Case { const char* id; double size; double rpm; double water = 0, metal = 0, level = 0, wear = 0, T0 = 0, T1 = 0; };
  std::vector<Case> cs = {{"k20a2", 0.4, 7900}, {"k20a2", 1.5, 7900}, {"renesis_hp", 0.4, 9000}, {"renesis_hp", 1.5, 9000}};
  std::vector<std::function<void()>> jobs;
  for (auto& c : cs) jobs.push_back([&c] {
    Set s; s.rpm = c.rpm; s.radiator = c.size; auto e = make(c.id, s);
    run(*e, 1); c.T0 = mean_torque(*e, 0.5); run(*e, 16);  // 5 minutes of heat
    c.T1 = mean_torque(*e, 0.5); c.water = C(e->gauge.coolant_K); c.metal = e->gauge.headroom_K; c.level = e->gauge.coolant_level;
    c.wear = e->engine().heat.worn_mm2;
  });
  together(jobs);
  for (auto& c : cs) note("%s, radiator %.1f times the fitted: coolant %.0f C, %.0f%% of it left, metal %.0f K under its limit, wear %.2f, torque %.0f to %.0f N m", c.id, c.size, c.water, 100 * c.level, c.metal, c.wear, c.T0, c.T1);
  check_min("small radiator: coolant after 6 minutes, cooler of two engines", std::min(cs[0].water, cs[2].water), 118, " C");
  check_min("small radiator: torque lost to the damage, less of two engines", 100 * std::min(1 - cs[0].T1 / cs[0].T0, 1 - cs[2].T1 / cs[2].T0), 5, "%");
  check_max("big radiator: coolant, hotter of two engines", std::max(cs[1].water, cs[3].water), 108, " C");
  check_max("big radiator: damage", std::max(cs[1].wear, cs[3].wear), 0);
  check_max("big radiator: torque lost", 100 * std::max(1 - cs[1].T1 / cs[1].T0, 1 - cs[3].T1 / cs[3].T0), 1.5, "%");
}
TEST(16, "Cold oil") {
  double friction[2], torque[2], thick[2];
  std::vector<std::function<void()>> jobs;
  for (int k = 0; k < 2; k++) jobs.push_back([&, k] { auto e = make("k20a2", {3000, 0.5, 1, 1, 0, 78, k == 0}); run(*e, 1); torque[k] = mean_torque(*e, 1); friction[k] = e->gauge.friction_Nm; thick[k] = e->gauge.thick_oil_Nm; });
  together(jobs);
  note("3000 rpm, half throttle, 0 C outside: friction %.1f N m with cold oil, of which %.1f from its thickness, %.1f warm. The shaft gives %.0f and %.0f N m", friction[0], thick[0], friction[1], torque[0], torque[1]);
  note("10W-30: %.0f mm2/s at 0 C, %.0f at 20, %.0f at 40, %.1f at 100. Friction of the oiled parts times %.2f, %.2f, %.2f, %.2f", oil_viscosity_mm2_s(273.15), oil_viscosity_mm2_s(293.15), oil_viscosity_mm2_s(313.15), oil_viscosity_mm2_s(373.15), oil_drag(273.15), oil_drag(293.15), oil_drag(313.15), oil_drag(373.15));
  check_min("friction with cold oil over warm", friction[0] / friction[1], 1.3);
  check_max("torque with cold oil over warm", torque[0] / torque[1], 0.97);
}
TEST(16, "Hotter intake air") {
  EngineReport r[4]; double live_T[2], live_m[2];
  std::vector<std::function<void()>> jobs;
  for (int k = 0; k < 4; k++) jobs.push_back([&, k] { SteadyOptions o; o.ambient.T_K = (k & 1 ? 45 : 15) + kCelsius; o.spark_offset_deg = k < 2 ? -6 : 0; r[k] = solve_speed(engine(k < 2 ? "k20a2" : "rew13b"), tables(), Calibration(), k < 2 ? 5000 : 6000, o); });
  for (int k = 0; k < 2; k++) jobs.push_back([&, k] { Set s; s.rpm = 6500; s.air_C = k ? 45 : 15; auto e = make("k20a2", s); run(*e, 8); live_T[k] = mean_torque(*e, 1); live_m[k] = 0; for (int i = 0; i < 100; i++) { run(*e, 0.01); live_m[k] += e->gauge.knock_margin / 100; } });
  together(jobs);
  auto margin = [&](int k) { return 100 * knock_margin(r[k].knock_integral, r[k].knock); };
  note("Solve at 15 and 45 C outside: K20A2, spark 6 degrees late, %.1f and %.1f N m, margin %.0f and %.0f%%. 13B-REW, spark at the knock limit, %.1f and %.1f, %.1f and %.1f degrees before top", r[0].torque_Nm, r[1].torque_Nm, margin(0), margin(1), r[2].torque_Nm, r[3].torque_Nm, r[2].spark_deg, r[3].spark_deg);
  note("live K20A2 at 6500 rpm: %.1f and %.1f N m, margin %.0f and %.0f%%", live_T[0], live_T[1], 100 * live_m[0], 100 * live_m[1]);
  check_max("torque in hot air over that in cool air, highest of 3", std::max({r[1].torque_Nm / r[0].torque_Nm, r[3].torque_Nm / r[2].torque_Nm, live_T[1] / live_T[0]}), 0.99);
  check_min("knock margin lost in hot air, less of 2", std::min(margin(0) - margin(1), 100 * (live_m[0] - live_m[1])), 1, " points");
  // An engine already at the limit keeps its margin and pays with its spark.
  check_min("spark a turbo engine at the knock limit gives up in hot air", r[2].spark_deg - r[3].spark_deg, 0.3, " deg");
}
TEST(16, "Warm steady results are those from before") {
  const auto solve = torques("dyno_phase_a.txt"), live = torques("live_phase_a.txt");
  double ds[4] = {}, dl[4] = {}; std::vector<std::function<void()>> jobs;
  for (int k = 0; k < 4; k++) for (double at : {3000.0, 6000.0, 7500.0}) jobs.push_back([&, k, at] { static std::mutex m; const double T = solve_speed(engine_then(kFour[k]), tables(), Calibration(), at).torque_Nm, d = 100 * std::fabs(T / solve.at(kFour[k]).at(at) - 1); std::lock_guard<std::mutex> l(m); ds[k] = std::max(ds[k], d); });
  for (int k = 0; k < 4; k++) jobs.push_back([&, k] { const auto top = *live.at(kFour[k]).rbegin(); Set s; s.then = true; s.rpm = top.first; auto e = make(kFour[k], s); run(*e, 14); dl[k] = 100 * (mean_torque(*e, 2) / top.second - 1); });
  together(jobs);
  double worst = 0; for (double d : dl) worst = std::max(worst, std::fabs(d));
  note("live at redline, 5 minutes of heat: K20A2 %+.2f%%, F20C %+.2f%%, Renesis High Power %+.2f%%, Standard %+.2f%%", dl[0], dl[1], dl[2], dl[3]);
  check_max("Solve against the end of phase A, worst of 12 speeds", *std::max_element(ds, ds + 4), 1, "%");
  check_max("warm live engine against the live engine of phase A, whose walls were held, worst of 4", worst, 1, "%");
}
TEST_LONG(16, "Warm steady results are those from before, every speed") {
  const auto solve = torques("dyno_phase_a.txt"), live = torques("live_phase_a.txt");
  double worst = 0, peak = 0, worst_live = 0; int n = 0;
  for (const char* id : kFour) {
    std::vector<double> r; for (auto& p : solve.at(id)) r.push_back(p.first);
    double P0 = 0, P1 = 0, T0 = 0, T1 = 0;
    const auto now = sweep(engine_then(id), tables(), Calibration(), r, 4);  // in the order asked for; the rpm it reports is off by rounding
    for (size_t k = 0; k < r.size(); k++) { const auto& e = now[k]; const double T = solve.at(id).at(r[k]); worst = std::max(worst, 100 * std::fabs(e.torque_Nm / T - 1)); P0 = std::max(P0, T * e.rpm); P1 = std::max(P1, e.torque_Nm * e.rpm); T0 = std::max(T0, T); T1 = std::max(T1, e.torque_Nm); n++; }
    peak = std::max({peak, 100 * std::fabs(P1 / P0 - 1), 100 * std::fabs(T1 / T0 - 1)});
  }
  std::vector<std::pair<std::string, std::pair<double, double>>> at; for (const char* id : kFour) for (auto& p : live.at(id)) at.push_back({id, p});
  std::vector<double> d(at.size()); std::vector<std::function<void()>> jobs;
  for (size_t i = 0; i < at.size(); i++) jobs.push_back([&, i] { Set s; s.then = true; s.rpm = at[i].second.first; auto e = make(at[i].first, s); run(*e, 14); d[i] = 100 * std::fabs(mean_torque(*e, 2) / at[i].second.second - 1); });
  together(jobs); for (double x : d) worst_live = std::max(worst_live, x);
  check_max("Solve, torque at " + std::to_string(n) + " speeds of the four engines", worst, 1, "%");
  check_max("Solve, peaks of power and torque", peak, 1, "%");
  check_max("live, torque at 20 speeds", worst_live, 1, "%");
}
TEST(16, "The warm-up speed-up changes only the heat") {
  // Two engines of one seed, warm and settled, one with its heat 20 times faster: speed and sound must be the same.
  struct Out { double rpm = 0, held = 0, rms = 0, idle_rms = 0, water = 0; } o[2];
  std::vector<std::function<void()>> jobs;
  for (int k = 0; k < 2; k++) jobs.push_back([&, k] {
    auto e = make("k20a2", {4000, 0.5, 20}); run(*e, 25); e->speedup = k ? 20 : 1; run(*e, 0.5);  // both settle first
    auto hear = [&](double s) { std::vector<float> b(480); double q = 0; const int n = int(s * 100); double r = 0; for (int i = 0; i < n; i++) { e->generate(b.data(), 480); for (float x : b) q += double(x) * double(x); r += e->rpm; } o[k].rpm = r / n; return std::sqrt(q / n / 480); };
    o[k].rms = hear(2); o[k].held = o[k].rpm;
    e->hold_rpm = 0; e->throttle = 0; e->speedup = 50; run(*e, 40); e->speedup = k ? 20 : 1; run(*e, 1); o[k].idle_rms = hear(8); o[k].water = C(e->gauge.coolant_K);
  });
  together(jobs);
  note("times 1 and 20: held %.0f and %.0f rpm, sound %.5f and %.5f. Idle %.1f and %.1f rpm, %.5f and %.5f, coolant %.1f and %.1f C", o[0].held, o[1].held, o[0].rms, o[1].rms, o[0].rpm, o[1].rpm, o[0].idle_rms, o[1].idle_rms, o[0].water, o[1].water);
  check_max("sound held at 4000 rpm, difference", std::fabs(20 * std::log10(o[1].rms / o[0].rms)), 0.1, " dB");
  check_max("sound at idle, difference", std::fabs(20 * std::log10(o[1].idle_rms / o[0].idle_rms)), 0.5, " dB");
  check_max("idle speed, difference", std::fabs(o[1].rpm / o[0].rpm - 1) * 100, 1, "%");
}
