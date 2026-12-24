// Tuning: every control acts through the physics, knock costs heat, rings and power, and compression pays until knock.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <thread>
#include "live.hpp"
#include "notes.hpp"
#include "sound_check.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
struct Job { EngineSpec s; double rpm; SteadyOptions o; };
std::vector<EngineReport> run(const std::vector<Job>& j) {
  std::vector<EngineReport> r(j.size());
  std::atomic<size_t> n{0};
  std::vector<std::thread> th;
  for (int i = 0; i < 4; i++) th.emplace_back([&] { for (size_t k; (k = n++) < j.size();) r[k] = solve_speed(j[k].s, tables(), Calibration(), j[k].rpm, j[k].o); });
  for (auto& x : th) x.join();
  return r;
}
struct Control {
  const char* name; double rpm;
  std::function<void(EngineSpec&, SteadyOptions&)> turn;
  const char* moved; double EngineReport::*q; int sign;  // the solved quantity that has to move, and which way. 0: either
  double least = 1;  // percent
};
void controls(const EngineSpec& base, const std::vector<Control>& c) {
  std::vector<Job> j;
  for (auto& x : c) {
    j.push_back({base, x.rpm, {}});
    Job k{base, x.rpm, {}};
    x.turn(k.s, k.o); j.push_back(k);
  }
  const auto r = run(j);
  for (size_t i = 0; i < c.size(); i++) {
    const double a = r[2 * i].*c[i].q, b = r[2 * i + 1].*c[i].q, d = 100 * (b - a) / std::fabs(a);
    char w[200];
    snprintf(w, sizeof w, "%s: %s %.4g to %.4g, torque %.1f to %.1f N m, change%s", c[i].name, c[i].moved, a, b, r[2 * i].torque_Nm, r[2 * i + 1].torque_Nm, c[i].sign < 0 ? " down" : c[i].sign ? " up" : "");
    check_min(w, c[i].sign ? c[i].sign * d : std::fabs(d), c[i].least, "%");
  }
}
TuneMap flat(double v) { TuneMap m; m.rpm = {1000, 9000}; m.load = {0.2, 2.5}; m.v = {v, v, v, v}; return m; }
}  // namespace

TEST(8, "Every control of a piston engine") {
  const EngineSpec s = preset("k20a2");
  controls(s, {
    {"throttle 100 to 30%", 4000, [](auto&, auto& o) { o.throttle = 0.3; }, "plenum pressure, Pa", &EngineReport::p_plenum_Pa, -1, 3},
    {"bore 86 to 90 mm", 4000, [](auto& e, auto&) { e.bore_mm = 90; }, "torque, N m", &EngineReport::torque_Nm, 1, 3},
    {"stroke 86 to 92 mm", 4000, [](auto& e, auto&) { e.stroke_mm = 92; }, "torque, N m", &EngineReport::torque_Nm, 1, 3},
    {"compression 11 to 9", 4000, [](auto& e, auto&) { e.compression = 9; }, "efficiency", &EngineReport::bte, -1, 2},
    {"cam lift and duration +10%", 7500, [](auto& e, auto&) { for (auto* l : {&e.high.intake, &e.high.exhaust}) { l->lift_mm *= 1.1; l->duration_deg *= 1.1; } }, "filling", &EngineReport::ve, 0, 1},
    {"intake cam 20 degrees earlier", 6500, [](auto& e, auto&) { for (auto& p : e.phasing) p.second += 20; }, "burned gas left over", &EngineReport::residual, 0, 3},
    {"cam change at 3,000 rpm, not 5,800", 4000, [](auto& e, auto&) { e.crossover_rpm = 3000; }, "filling", &EngineReport::ve, 0, 2},
    {"header 620 to 900 mm", 6000, [](auto& e, auto&) { e.header_mm = 900; }, "filling", &EngineReport::ve, 0, 1},
    {"ignition +8 degrees", 4000, [](auto& e, auto&) { e.ignition_deg = 8; }, "peak pressure, Pa", &EngineReport::p_max_Pa, 1, 5},
    {"ignition map, 8 degrees less", 4000, [](auto& e, auto&) { e.ignition_map = flat(-8); }, "exhaust temperature, K", &EngineReport::T_exhaust_K, 1, 1},
    {"air to fuel 12.8 to 14.7", 4000, [](auto& e, auto&) { e.afr = 14.7; }, "efficiency", &EngineReport::bte, 1, 3},
    {"fuel map, 14.7", 4000, [](auto& e, auto&) { e.fuel_map = flat(14.7); }, "efficiency", &EngineReport::bte, 1, 3},
    {"98 to 80 octane at 13:1", 2000, [](auto& e, auto&) { e.octane = 80; }, "advance, degrees", &EngineReport::spark_deg, -1, 3},
  });
}

TEST(8, "Every control of a rotary engine") {
  const EngineSpec s = preset("renesis_std");
  controls(s, {
    {"throttle 100 to 30%", 4000, [](auto&, auto& o) { o.throttle = 0.3; }, "manifold pressure, Pa", &EngineReport::p_plenum_Pa, -1, 3},
    {"compression 10 to 8", 4000, [](auto& e, auto&) { e.compression = 8; }, "efficiency", &EngineReport::bte, -1, 2},
    {"leading plug +8 degrees", 4000, [](auto& e, auto&) { e.ignition_deg = 8; }, "peak pressure, Pa", &EngineReport::p_max_Pa, 1, 5},
    {"trailing plug 10 to 20 degrees behind", 4000, [](auto& e, auto&) { e.split_deg = 20; }, "peak pressure, Pa", &EngineReport::p_max_Pa, 0, 1},
    {"intake ports close 20 degrees later", 3000, [](auto& e, auto&) { for (auto& p : e.intake_ports) p.close_deg += 20; }, "filling", &EngineReport::ve, 0, 1},
    {"secondary ports open at 5,000 rpm, not 3,500", 4000, [](auto& e, auto&) { e.intake_ports.back().from_rpm = 5000; }, "filling", &EngineReport::ve, 0, 2},
    {"exhaust ports from the side to the housing", 4000, [](auto& e, auto&) { e.exhaust_port = preset("rotor2_peripheral").exhaust_port; }, "burned gas left over", &EngineReport::residual, 0, 3},
    {"header 450 to 800 mm", 6000, [](auto& e, auto&) { e.header_mm = 800; }, "torque, N m", &EngineReport::torque_Nm, 0, 0.5},
    {"air to fuel 12.8 to 14.7", 4000, [](auto& e, auto&) { e.afr = 14.7; }, "efficiency", &EngineReport::bte, 1, 3},
  });
}

TEST(8, "Compression, octane and knock") {
  const std::vector<double> cr = {9, 10, 11, 12, 13, 14, 15};
  std::vector<Job> j;
  for (double oct : {95.0, 87.0}) for (double c : cr) { Job k{preset("k20a2"), 2000, {}}; k.s.octane = oct; k.s.compression = c; j.push_back(k); }
  const auto r = run(j);
  double first[2] = {99, 99}; int best[2] = {0, 0};
  for (int o = 0; o < 2; o++) for (size_t i = 0; i < cr.size(); i++) {
    const auto& e = r[size_t(o) * cr.size() + i];
    note("%s octane, %.0f:1: %.1f N m, spark %.1f degrees, best torque would be %.1f%s", o ? "87" : "95", cr[i], e.torque_Nm, e.spark_deg, e.mbt_deg, e.knock_limited ? ", held back by knock" : "");
    if (e.knock_limited) first[o] = std::min(first[o], cr[i]);
    if (e.torque_Nm > r[size_t(o) * cr.size() + size_t(best[o])].torque_Nm) best[o] = int(i);
  }
  check_min("95 octane, 9 to 11:1, torque gained", 100 * (r[2].torque_Nm / r[0].torque_Nm - 1), 1, "%");
  check_max("87 octane: compression from which knock holds the spark back", first[1], 15, ":1");
  check_true("with 95 octane that comes later", first[0] > first[1]);
  check_true("with 87 octane the best torque comes at less compression than with 95", best[1] < best[0]);
}

TEST(8, "Too much advance: knock, heat, damage, power") {
  for (const char* id : {"k20a2", "rew13b"}) {
    EngineSpec s = preset(id);
    if (!s.rotary()) { s.compression = 13; s.octane = 87; }
    const double rpm = s.rotary() ? 5000 : 1500;
    std::vector<Job> j(3, Job{s, rpm, {}});
    j[1].s.ignition_deg = 12;
    auto r = run(j);
    const std::string who = s.rotary() ? "13B-REW at 5,000 rpm" : "2 litre four, 13:1, 87 octane, 1,500 rpm";
    note("%s: knock takes %.1f%% of the charge at the solver's timing, %.1f%% with 12 degrees more", who.c_str(), 100 * std::max(r[0].knock, 0.0), 100 * std::max(r[1].knock, 0.0));
    check_min(who + ", 12 degrees more: charge that goes off at once", 100 * r[1].knock, 100 * kTraceKnock * 2, "%");
    check_min(who + ": wall heat up by", 100 * (r[1].heat_W / r[1].fuel_W / (r[0].heat_W / r[0].fuel_W) - 1), 10, "%");
    check_max(who + ": torque", 100 * (r[1].torque_Nm / r[0].torque_Nm - 1), -2, "%");
    // half a minute of that
    std::vector<double> ring, seal;
    const double cycles = 30 * rpm / 60 / (s.cycle_deg() / 360);
    for (double k : r[1].knock_cyl) { const double mm2 = std::min(cycles * knock_wear_mm2(k), 6.0); if (s.rotary()) seal.push_back(1 + mm2 / RotaryCalibration().leak_mm2); else ring.push_back(mm2); }
    Job worn{s, rpm, {}};
    worn.o.ring_mm2 = ring; worn.o.seal_wear = seal;
    const auto w = run({worn});
    check_max(who + ", after 30 s of it and back on the solver's timing: torque", 100 * (w[0].torque_Nm / r[0].torque_Nm - 1), -2, "%");
    check_max(who + ": peak pressure", 100 * (w[0].p_max_Pa / r[0].p_max_Pa - 1), -1, "%");
    const std::string text = wear_note(s, ring, seal);
    note("log: %s", text.c_str());
    check_true("the log names the damage", text.find(s.rotary() ? "apex seal" : "ring lands") != std::string::npos);
    const auto warn = warnings(j[1].s, {r[1]});
    check_true("the log warns of knock", !warn.empty() && warn[0].find("knock") != std::string::npos);
    if (!warn.empty()) note("log: %s", warn[0].c_str());
  }
}

TEST(8, "Live: idle, limiter, maps and damage") {
  for (const char* id : {"k20a2", "renesis_std"}) {
    const EngineSpec s = preset(id);
    Live e(s, tables(), Live::Spark::Inline, 1, 1, 1);
    std::vector<float> x(24000);
    for (int i = 0; i < 16; i++) e.generate(x.data(), 24000);
    double lo = 1e9, hi = 0;
    for (int i = 0; i < 40; i++) { e.generate(x.data(), 2400); lo = std::min(lo, e.rpm.load()); hi = std::max(hi, e.rpm.load()); }
    check_range(s.name + ", idle: slowest", lo, 0.85 * s.idle_rpm, 1.15 * s.idle_rpm, "rpm");
    check_range(s.name + ", idle: fastest", hi, 0.85 * s.idle_rpm, 1.15 * s.idle_rpm, "rpm");
    e.throttle = 1;
    bool cut = false; hi = 0;
    for (int i = 0; i < 120; i++) { e.generate(x.data(), 2400); cut |= e.limiting; hi = std::max(hi, e.rpm.load()); }
    check_true("full throttle: the limiter cuts the fuel", cut);
    check_max("highest speed over the limit", 100 * (hi / s.limit_rpm - 1), 3, "%");
  }
  {  // a fuel map that changes with speed and load, no clicks, and no heap use is shown by the test of stage 7
    EngineSpec s = preset("k20a2");
    s.fuel_map.rpm = {1000, 5000, 8000}; s.fuel_map.load = {0.3, 1.0}; s.fuel_map.v = {14.7, 14.7, 13.5, 13.2, 12.6, 12.0};
    s.ignition_map = flat(-6);
    Live a(s, tables(), Live::Spark::Off, 1, 1, 0), b(preset("k20a2"), tables(), Live::Spark::Off, 1, 1, 0);
    std::vector<float> x(48000);
    for (Live* e : {&a, &b}) { e->throttle = 1; e->hold_rpm = 5000; e->generate(x.data(), 48000); e->generate(x.data(), 48000); }
    check_range("fuel map, 5,000 rpm, full load: air to fuel in the live engine", a.engine().afr(), 12.5, 12.8);
    check_range("ignition map: live spark against the engine without one", a.spark_deg - b.spark_deg, -6.5, -5.5, "degrees");
  }
  {
    EngineSpec s = preset("k20a2"); s.compression = 13; s.octane = 87; s.ignition_deg = 8;
    Live e(s, tables(), Live::Spark::Inline, 1, 1, 1);
    std::vector<float> x(48000);
    e.throttle = 1; e.hold_rpm = 1500;
    e.generate(x.data(), 48000); e.generate(x.data(), 48000);
    for (int i = 0; i < 30; i++) e.generate(x.data(), 48000);
    double worst = 0; for (double m : e.engine().ring_mm2) worst = std::max(worst, m);
    note("live, 8 degrees too early at 1,500 rpm for 32 s: %.2f mm2 past the worst rings", worst);
    check_min("live: knock wears the rings", worst, 0.05, "mm2");
    double T[2];  // the same rings with the timing put right, against a sound engine
    for (int worn = 0; worn < 2; worn++) {
      EngineSpec q = s; q.ignition_deg = 0;
      Live n(q, tables(), Live::Spark::Inline, 1, 1, 1);
      if (worn) n.set_wear(e.engine().ring_mm2, e.engine().seal_wear);
      n.throttle = 1; n.hold_rpm = 1500;
      for (int i = 0; i < 3; i++) n.generate(x.data(), 48000);
      T[worn] = n.torque_mean();
    }
    check_max("live: torque lost to those rings at the right timing", 100 * (T[1] / T[0] - 1), -2, "%");
  }
}
