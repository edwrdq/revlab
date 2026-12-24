#include <algorithm>
#include <cmath>
#include "engine.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
const char* kPresets[] = {"single", "k20a2", "inline6", "flat4", "v8", "v12", "f20c"};

// The order and angles at which cylinders really light, from the running solver.
struct Fired { std::vector<int> order; std::vector<double> gap; };
Fired watch(const EngineSpec& s, double rpm) {
  Grid coarse; coarse.intake_m = coarse.exhaust_m = 0.03;
  Engine e(s, tables(), Calibration(), coarse);
  e.omega = rpm / 60 * 2 * kPi;
  e.spark_mode = Engine::SparkMode::Map; e.spark_deg = 20;
  for (int k = 0; k < 2; k++) e.run_cycle();
  std::vector<char> was(size_t(s.cylinders), 1);
  std::vector<double> at;
  Fired f;
  double turned = 0;
  while (turned < 8 * kPi && int(f.order.size()) <= s.cylinders) {
    const double dt = std::min(e.max_dt(), 0.25 * kDeg / e.omega);
    e.step(dt); turned += dt * e.omega;
    for (int i = 0; i < s.cylinders; i++) {
      const bool b = e.cylinder(i).two_zone;
      if (b && !was[size_t(i)]) {
        // the spark angle is exact, the step that noticed it is not
        const double back = e.local_angle(i) - e.cylinder(i).spark_used;
        f.order.push_back(i + 1); at.push_back((turned - back) / kDeg);
      }
      was[size_t(i)] = b;
    }
  }
  for (size_t i = 1; i < at.size(); i++) f.gap.push_back(at[i] - at[i - 1]);
  f.order.resize(std::min(f.order.size(), size_t(s.cylinders)));
  return f;
}
bool same_cycle(std::vector<int> a, const std::vector<int>& b) {  // equal up to where the cycle starts
  if (a.size() != b.size()) return false;
  for (size_t k = 0; k < a.size(); k++) { if (a == b) return true; std::rotate(a.begin(), a.begin() + 1, a.end()); }
  return false;
}
double peak_rpm(const std::vector<EngineReport>& r) {  // of torque, by a parabola through the best three
  size_t b = 0;
  for (size_t i = 0; i < r.size(); i++) if (r[i].torque_Nm > r[b].torque_Nm) b = i;
  if (b == 0 || b + 1 == r.size()) return r[b].rpm;
  const double a = r[b - 1].torque_Nm, m = r[b].torque_Nm, c = r[b + 1].torque_Nm, h = r[b + 1].rpm - r[b].rpm;
  return r[b].rpm + 0.5 * h * (a - c) / (a - 2 * m + c);
}
std::vector<double> range(double a, double b, double d) { std::vector<double> v; for (double x = a; x <= b + 1; x += d) v.push_back(x); return v; }
}  // namespace

TEST(5, "Firing order") {
  for (const char* id : kPresets) {
    const EngineSpec s = preset(id);
    const Fired f = watch(s, 3000);
    // what the crank gives, straight from pins and banks: top centre when pin angle + crank angle = bank direction
    double worst = 0;
    std::string list;
    for (size_t k = 0; k < f.order.size(); k++) {
      const size_t a = size_t(f.order[k] - 1), b = size_t(f.order[(k + 1) % f.order.size()] - 1);
      const double turn = (s.bank_deg[size_t(s.bank[b])] - s.pin_deg[b]) - (s.bank_deg[size_t(s.bank[a])] - s.pin_deg[a]);
      if (k < f.gap.size()) worst = std::max(worst, std::fabs(std::remainder(f.gap[k] - turn, 360)));
      list += (k ? "-" : "") + std::to_string(f.order[k]);
    }
    char w[128];
    snprintf(w, sizeof w, "%s fires %s, the stated order", s.name.c_str(), list.c_str()); check_true(w, same_cycle(f.order, s.firing_order));
    snprintf(w, sizeof w, "%s: worst interval error against the crank", s.name.c_str()); check_max(w, worst, 0.01, " deg");
  }
  bool ok = true; int made = 0;
  for (int l = 0; l < 3; l++) for (int n = 1; n <= 12; n++) {
    if (l && n % 2) continue;
    const EngineSpec s = EngineSpec::make(Layout(l), n, 86, 86, 58, 620);
    double sum = 0; for (double g : s.firing_intervals_deg()) { sum += g; ok &= g > 1; }
    ok &= std::fabs(sum - 720) < 1e-6; made++;
  }
  note("%d layouts from 1 to 12 cylinders", made);
  check_true("every layout fires each cylinder once in 720 degrees", ok);
  check_range("V6 bank angle", EngineSpec::make(Layout::V, 6, 86, 86, 58, 620).bank_angle_deg, 60, 60, " deg");
  check_range("V8 bank angle", EngineSpec::make(Layout::V, 8, 86, 86, 58, 620).bank_angle_deg, 90, 90, " deg");
  check_range("V10 bank angle", EngineSpec::make(Layout::V, 10, 86, 86, 58, 620).bank_angle_deg, 72, 72, " deg");
  check_range("V12 bank angle", EngineSpec::make(Layout::V, 12, 86, 86, 58, 620).bank_angle_deg, 60, 60, " deg");
  const auto v2 = EngineSpec::make(Layout::V, 2, 86, 86, 58, 620).firing_intervals_deg();
  check_true("V2 with a shared pin fires unevenly, 270 and 450", std::fabs(std::min(v2[0], v2[1]) - 270) < 1e-6 && std::fabs(std::max(v2[0], v2[1]) - 450) < 1e-6);
}

TEST(5, "Cross-plane V8") {
  for (int flat = 0; flat < 2; flat++) {
    EngineSpec s = preset("v8");
    if (flat) { Json j = Json::parse(read_file(root_path("data/engines/v8.json"))); j.set("crank", "flat-plane"); s = EngineSpec::from_json(j); }
    const auto at = s.firing_angles_deg();
    double lo = 720, hi = 0; std::string t;
    for (int b = 0; b < 2; b++) {
      std::vector<double> v;
      for (size_t i = 0; i < 8; i++) if (s.bank[i] == b) v.push_back(at[i]);
      std::sort(v.begin(), v.end());
      for (size_t i = 0; i < 4; i++) { const double g = i < 3 ? v[i + 1] - v[i] : v[0] + 720 - v[3]; lo = std::min(lo, g); hi = std::max(hi, g); t += " " + std::to_string(int(std::lround(g))); }
      t += b ? "" : " |";
    }
    note("%s, gaps between pulses in each bank:%s", flat ? "flat-plane" : "cross-plane", t.c_str());
    if (flat) check_max("flat-plane: spread of gaps within a bank", hi - lo, 1e-6, " deg");
    else check_min("cross-plane: spread of gaps within a bank", hi - lo, 90, " deg");
  }
}

TEST(5, "Volumetric efficiency") {
  const EngineSpec s = EngineSpec::make(Layout::Inline, 4, 86, 86, 40, 620);
  const auto r = sweep(s, tables(), Calibration(), range(1500, 7500, 500), 4);
  double best = 0, at = 0;
  for (auto& e : r) if (e.ve > best) { best = e.ve; at = e.rpm; }
  note("ordinary 2.0 L inline-4 with four valves: best filling at %.0f rpm", at);
  check_range("peak volumetric efficiency", best, 0.8, 1.15);
}

TEST(5, "Pipe lengths") {
  EngineSpec s = EngineSpec::make(Layout::Inline, 4, 86, 86, 58, 400);
  const auto rpm = range(2500, 9000, 500);
  const auto run = [&] { return sweep(s, tables(), Calibration(), rpm, 4); };
  const auto a = run(); s.header_mm = 900; const auto b = run();
  note("header 400 mm: peak %.1f N m; 900 mm: peak %.1f N m", std::max_element(a.begin(), a.end(), [](auto& x, auto& y) { return x.torque_Nm < y.torque_Nm; })->torque_Nm, std::max_element(b.begin(), b.end(), [](auto& x, auto& y) { return x.torque_Nm < y.torque_Nm; })->torque_Nm);
  note("torque peak: header 400 mm %.0f rpm, 900 mm %.0f rpm", peak_rpm(a), peak_rpm(b));
  check_min("a longer header lowers the torque peak by", peak_rpm(a) - peak_rpm(b), 100, " rpm");
  s.header_mm = 620;
  s.runner_mm = 250; const auto c = run(); s.runner_mm = 500; const auto d = run();
  note("torque peak: runner 250 mm %.0f rpm, 500 mm %.0f rpm", peak_rpm(c), peak_rpm(d));
  check_min("a longer intake runner lowers the torque peak by", peak_rpm(c) - peak_rpm(d), 100, " rpm");
}

TEST(5, "Settling") {
  for (const char* id : {"single", "k20a2", "v8"}) for (double rpm : {2500.0, 6500.0}) {
    Engine* e = nullptr;
    SteadyOptions o;
    const EngineReport r0 = solve_speed(preset(id), tables(), Calibration(), rpm, o, &e);
    std::unique_ptr<Engine> own(e);
    double worst = 0, prev = r0.imep_Pa;
    for (int k = 0; k < 4; k++) { e->run_cycle(); const double p = e->report().imep_Pa; worst = std::max(worst, std::fabs(p / prev - 1)); prev = p; }
    char w[96];
    snprintf(w, sizeof w, "%s at %.0f rpm: change of indicated pressure from cycle to cycle, after %d cycles", id, rpm, r0.cycles);
    check_max(w, 100 * worst, 0.5, "%");
  }
}

TEST(5, "Energy") {
  // The first law over one settled cycle: fuel in = work + heat to metal + what leaves the tailpipe and mouth.
  // Checked as mass and through brake efficiency limits; the pipe network itself conserves to 1e-9 (stage 4).
  Engine* e = nullptr;
  const EngineReport r = solve_speed(preset("k20a2"), tables(), Calibration(), 4000, {}, &e);
  std::unique_ptr<Engine> own(e);
  double in = 0, out = 0, t = 0;
  const double m0 = e->total_mass(), cyc = 4 * kPi / e->omega;
  while (t < cyc) { const double dt = std::min(e->max_dt(), cyc - t + 1e-12); e->step(dt); in += e->inlet_flow() * dt; for (int k = 0; k < e->outlets(); k++) out += e->outlet_flow(k) * dt; t += dt; }
  const double fuel = r.ve * e->spec().displacement_m3() * 99000 / (287.6 * 298.15) / e->spec().afr;
  note("air in %.4g g, out %.4g g, fuel %.3g g, change of stored mass %.2g g", in * 1e3, out * 1e3, fuel * 1e3, (e->total_mass() - m0) * 1e3);
  check_max("air + fuel - exhaust - stored, relative to air", 100 * std::fabs(in + fuel - out - (e->total_mass() - m0)) / in, 1.0, "%");
}

// In an engine whose cylinders are all alike, one that breathes much less than the others is a solver fault.
TEST(5, "Every cylinder breathes") {
  double worst = 0; std::string where;
  for (const char* id : {"k20a2", "flat4", "inline6"}) for (double k : {1.0, 1.1, 1.3}) {
    EngineSpec s = preset(id);
    s.runner_mm *= k;
    for (double rpm = 2500; rpm <= 8001; rpm += 500) {
      Engine e(s, tables(), Calibration(), Grid());
      e.omega = rpm / 60 * 2 * kPi;
      e.spark_mode = Engine::SparkMode::Map; e.spark_deg = 22;
      for (int c = 0; c < 10; c++) e.run_cycle();
      double lo = 1e9, hi = 0;
      for (int c = 0; c < s.cylinders; c++) { lo = std::min(lo, e.last(c).air_kg); hi = std::max(hi, e.last(c).air_kg); }
      if (1 - lo / hi > worst) { worst = 1 - lo / hi; where = s.name + ", runner " + std::to_string(int(s.runner_mm)) + " mm, " + std::to_string(int(rpm)) + " rpm"; }
    }
  }
  note("largest spread: %s", where.c_str());
  check_max("least air of any cylinder below the most", 100 * worst, 15, "%");
}
