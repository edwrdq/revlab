// Turbo: the compressor against its published map, the shaft's power balance, surge and choke, lag, and boost against knock.
#include <algorithm>
#include <cmath>
#include "live.hpp"
#include "notes.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
EngineSpec four(double boost) { EngineSpec s = preset("k20a2"); s.compression = 9; s.boost_bar = boost; return s; }
void table(const EngineSpec& s, const std::vector<EngineReport>& r) {
  for (auto& e : r) note("%5.0f rpm %6.1f lb-ft %6.1f hp  charge %.2f bar %.0f K  shaft %.0f,000 rpm  map %.2f  wastegate %.0f%%  knock %.0f%%  %s", e.rpm, e.torque_Nm / 1.35582, e.power_W / 745.7, e.p_charge_Pa / 1e5, e.T_charge_K, e.turbo_rpm / 1e3, e.z, 100 * e.wastegate, 100 * std::max(e.knock, 0.0), e.knock_limited ? "spark held back by knock" : "");
  (void)s;
}
}  // namespace

TEST(9, "Compressor against the measured map") {
  Turbo t{TurboSize{}};  // the BBC VTR 160 of the paper
  t.size.wheel_m = 0.180; t.size.eye_m2 = 0.00956; t.size.phi_peak = 0.0934; t.size.width = 1; t.size.mach = 0.577;
  static const double pts[][3] = {{23000,.243,1.412},{23000,.28,1.411},{23000,.32,1.40},{23000,.352,1.376},{23000,.383,1.353},{23000,.42,1.299},{23000,.453,1.205},{21000,.212,1.337},{21000,.257,1.335},{21000,.29,1.323},{21000,.323,1.308},{21000,.348,1.286},{21000,.386,1.243},{21000,.421,1.174},{18000,.168,1.241},{18000,.22,1.236},{18000,.25,1.228},{18000,.278,1.218},{18000,.298,1.2},{18000,.334,1.172},{18000,.372,1.124}};
  double worst = 0;
  for (auto& p : pts) { t.omega = p[0] * kPi / 30; worst = std::max(worst, std::fabs(t.pressure_ratio(p[1], 293, 1.2, 1.4) / p[2] - 1)); }
  check_max("21 points read from Gravdahl et al., fig. 4: worst pressure ratio", 100 * worst, 1.5, "%");
}

TEST(9, "Shaft, surge and choke") {
  for (const char* id : {"four", "rew13b", "v8"}) {
    EngineSpec s = std::string(id) == "four" ? four(0.7) : preset(id);
    if (s.boost_bar == 0) { s.boost_bar = 0.5; s.compression = 9; }
    std::vector<double> rpms;
    for (double x : {0.35, 0.5, 0.75, 1.0}) rpms.push_back(std::round(x * s.limit_rpm / 50) * 50);
    const auto r = sweep(s, tables(), Calibration(), rpms, 4);
    const std::string who = std::string(id) == "four" ? "2 litre four, 0.7 bar" : s.name;
    note("%s", who.c_str());
    table(s, r);
    double worst = 0, off = 0; bool outside = false;
    for (auto& e : r) {
      worst = std::max(worst, std::fabs(e.turbine_W / e.compressor_W - 1));
      outside |= e.surge > 0.01 || e.z > 1 || e.z < 0;
      if (e.wastegate > 0.005) off = std::max(off, std::fabs(e.p_charge_Pa - 98000 - 1e5 * s.boost_bar) / 1e5);
    }
    check_max(who + ": power of turbine, less bearings, against compressor", 100 * worst, 1, "%");
    check_max(who + ": charge pressure while the wastegate works, off its target", off, 0.03, "bar");
    std::string w; for (auto& x : warnings(s, r)) w += x + " ";
    check_true(who + ": between surge and choke, or the log warns", !outside || w.find("compressor") != std::string::npos);
  }
  // one far too large, to see the warning
  EngineSpec s = four(1.2); s.compressor_mm = 85; s.turbine_cm2 = 4;
  const auto r = sweep(s, tables(), Calibration(), {3000, 4000}, 2);
  table(s, r);
  std::string w; for (auto& x : warnings(s, r)) w += x + " ";
  note("85 mm compressor on a 2 litre: %s", w.c_str());
  check_true("a compressor that is too large surges and the log says so", w.find("surge") != std::string::npos);
}

TEST(9, "Lag") {
  auto lag = [](double rpm, double inertia) {
    EngineSpec s = four(0.4); s.turbo_inertia = inertia; s.turbine_cm2 = 4;  // small enough to reach 0.4 bar at 2,500 rpm
    Live e(s, tables(), Live::Spark::Off, 1, 1, 0);
    std::vector<float> x(480);
    e.throttle = 0; e.hold_rpm = rpm;
    for (int i = 0; i < 300; i++) e.generate(x.data(), 480);
    e.throttle = 1;
    double p = 0;
    for (int i = 0; i < 2000; i++) { e.generate(x.data(), 480); p += 0.2 * (e.engine().charge_pressure() - p); if (i > 10 && p > 101325 + 0.9 * 0.4e5) return 0.01 * (i + 1); }
    return 99.0;
  };
  const double slow = lag(2500, 1), fast = lag(5000, 1), heavy = lag(2500, 2);
  note("0.4 bar, time to 90%% of it: %.2f s at 2,500 rpm, %.2f s at 5,000, %.2f s at 2,500 with twice the inertia", slow, fast, heavy);
  check_max("boost arrives at 2,500 rpm within", slow, 10, "s");
  check_min("2,500 against 5,000 rpm", slow / fast, 1.1, "times");
  check_min("twice the shaft inertia, 2,500 rpm", heavy / slow, 1.2, "times");
}

TEST(9, "Boost, charge temperature and knock") {
  std::vector<EngineReport> r;
  for (double b : {0.0, 0.4, 0.8, 1.2}) r.push_back(solve_speed(four(b), tables(), Calibration(), 5000));
  table(four(0), r);
  for (size_t i = 2; i < r.size(); i++) check_min("charge temperature, step " + std::to_string(i) + " of boost", r[i].T_charge_K - r[i - 1].T_charge_K, 1, "K");
  check_min("torque at 1.2 bar over none", r[3].torque_Nm / r[0].torque_Nm, 1.4, "times");
  check_true("1.2 bar: knock holds the spark back, without boost it does not", r[3].knock_limited && !r[0].knock_limited);
  check_max("1.2 bar against none: advance", r[3].spark_deg - r[0].spark_deg, -1, "degrees");
  EngineSpec warm = four(0.8); warm.intercooler = 0;
  const auto h = solve_speed(warm, tables(), Calibration(), 5000);
  note("0.8 bar without the intercooler: %.0f K, %.1f N m, spark %.1f degrees", h.T_charge_K, h.torque_Nm, h.spark_deg);
  check_min("without the intercooler: charge temperature", h.T_charge_K - r[2].T_charge_K, 20, "K");
  check_max("without the intercooler: torque", 100 * (h.torque_Nm / r[2].torque_Nm - 1), -2, "%");
}

TEST(9, "Blow-off valve") {
  Live e(four(0.7), tables(), Live::Spark::Off, 1, 1, 0);
  std::vector<float> x(480);
  e.throttle = 1; e.hold_rpm = 5000;
  for (int i = 0; i < 400; i++) e.generate(x.data(), 480);
  const double before = e.engine().charge_pressure() * 1e-5;
  e.throttle = 0;
  double top = 0;
  for (int i = 0; i < 100; i++) { e.generate(x.data(), 480); top = std::max(top, e.engine().charge_pressure() * 1e-5); }
  const double after = e.engine().charge_pressure() * 1e-5;
  note("throttle shut at 5,000 rpm: charge pressure %.2f bar before, %.2f at most, %.2f a second later", before, top, after);
  check_max("charge pressure rises when the throttle shuts", top - before, 0.3, "bar");
  check_max("and is gone a second later", after, 1.25, "bar");
}

TEST(9, "13B-REW, report only") {
  const EngineSpec s = preset("rew13b");
  std::vector<double> rpms;
  for (double n : {2000, 3000, 4000, 5000, 5500, 6500, 7000, 8000}) rpms.push_back(n);
  const auto r = sweep(s, tables(), Calibration(), rpms, 4);
  table(s, r);
  const EngineReport *p = &r[0], *q = &r[0];
  for (auto& e : r) { if (e.power_W > p->power_W) p = &e; if (e.torque_Nm > q->torque_Nm) q = &e; }
  auto at = [&](double n) { for (auto& e : r) if (std::fabs(e.rpm - n) < 1) return e; return EngineReport(); };
  note("13B-REW, not pass or fail: its boost and turbos are estimates");
  note("at 6,500 rpm  %.1f hp, published 255 hp", at(6500).power_W / 745.7);
  note("at 5,000 rpm  %.1f lb-ft, published 217 lb-ft", at(5000).torque_Nm / 1.35582);
  note("own peaks     %.1f hp at %.0f rpm, %.1f lb-ft at %.0f rpm", p->power_W / 745.7, p->rpm, q->torque_Nm / 1.35582, q->rpm);
  check_true("the report is there, with a rotary under boost", r.size() == rpms.size() && at(6500).p_charge_Pa > 1.4e5);
}
