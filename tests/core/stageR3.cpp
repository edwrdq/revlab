// The rotaries on the dyno. High Power was used to fit five constants, Standard Power never.
#include <algorithm>
#include <cmath>
#include "engine.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
struct Target { double hp, hp_rpm, hp_tol, hp_rpm_tol, lbft, lbft_rpm, lbft_tol, lbft_rpm_tol, redline; };
void dyno(const char* id, const Target& q) {
  const EngineSpec s = EngineSpec::load(root_path(std::string("data/engines/") + id + ".json"));
  std::vector<double> rpm;
  for (double r = 2000; r <= q.redline + 600; r += 250) rpm.push_back(r);
  const auto r = sweep(s, tables(), Calibration(), rpm, 4);
  size_t P = 0, T = 0;
  for (size_t i = 0; i < r.size(); i++) { if (r[i].power_W > r[P].power_W) P = i; if (r[i].torque_Nm > r[T].torque_Nm) T = i; }
  const double hp = r[P].power_W / 745.7, lbft = r[T].torque_Nm / 1.35582;
  note("%s", s.name.c_str());
  for (auto& e : r) if (std::lround(e.rpm) % 500 == 0) note("%5.0f rpm  %6.1f lb-ft  %6.1f hp   filling %.3f  BTE %.1f%%  exhaust %4.0f K  burn %.0f deg", e.rpm, e.torque_Nm / 1.35582, e.power_W / 745.7, e.ve, 100 * e.bte, e.T_exhaust_K, e.burn_deg);
  note("peak power   measured %.1f hp at %.0f rpm,    target %.0f hp at %.0f rpm", hp, r[P].rpm, q.hp, q.hp_rpm);
  note("peak torque  measured %.1f lb-ft at %.0f rpm, target %.0f lb-ft at %.0f rpm", lbft, r[T].rpm, q.lbft, q.lbft_rpm);
  check_range("peak power", hp, q.hp * (1 - q.hp_tol), q.hp * (1 + q.hp_tol), " hp");
  check_range("speed of peak power", r[P].rpm, q.hp_rpm - q.hp_rpm_tol, q.hp_rpm + q.hp_rpm_tol, " rpm");
  check_range("peak torque", lbft, q.lbft * (1 - q.lbft_tol), q.lbft * (1 + q.lbft_tol), " lb-ft");
  if (q.lbft_rpm_tol > 0) check_range("speed of peak torque", r[T].rpm, q.lbft_rpm - q.lbft_rpm_tol, q.lbft_rpm + q.lbft_rpm_tol, " rpm");
  double lo = 1, hi = 0;
  for (auto& e : r) { lo = std::min(lo, e.bte); hi = std::max(hi, e.bte); }
  check_min("brake thermal efficiency, lowest at full load", 100 * lo, 16, "%");
  check_max("brake thermal efficiency, highest at full load", 100 * hi, 32, "%");
  // K20A2 at its own peak power: 200 hp at 7400 rpm in the brief, the model's own peak is looked up
  const EngineSpec k = EngineSpec::load(root_path("data/engines/k20a2.json"));
  const auto kr = sweep(k, tables(), Calibration(), {7000, 7250, 7500, 7750, 8000, 8250}, 4);
  const auto best = std::max_element(kr.begin(), kr.end(), [](auto& a, auto& b) { return a.power_W < b.power_W; });
  note("exhaust at peak power: %.0f K, K20A2 %.0f K", r[P].T_exhaust_K, best->T_exhaust_K);
  check_min("exhaust at peak power over the K20A2's", r[P].T_exhaust_K / best->T_exhaust_K, 1.0001);
}
}  // namespace

TEST(R(3), "Constants in range") {
  const RotaryCalibration c;
  check_range("leakage per apex seal", c.leak_mm2, 0.5, 2, " mm2");
  check_range("wall heat", c.wall_heat, 1, 2);
  check_range("slot turbulence", c.slot_turbulence, 0.5, 2);
  check_range("friction A", c.friction_A_Pa / 1e5, 0.1, 0.5, " bar");
  check_range("friction C", c.friction_C_Pa_s_m / 1e5, 0.04, 0.12, " bar s/m");
  const Calibration p;  // the pistons' own stay as frozen
  check_range("piston constants, changed since they were frozen", std::fabs(p.turbulence_intensity - 0.9) + std::fabs(p.turbulence_decay - 1) + std::fabs(p.wall_heat - 1.5) + std::fabs(p.friction_A_Pa / 1e5 - 0.2) + std::fabs(p.friction_C_Pa_s_m / 1e5 - 0.094) + std::fabs(p.valve_discharge - 0.96), 0, 1e-12);
}
TEST(R(3), "Renesis High Power, calibrated") { dyno("renesis_hp", {238, 8500, 0.10, 600, 159, 5500, 0.10, 1000, 9000}); }
TEST(R(3), "Renesis Standard Power, blind") { dyno("renesis_std", {197, 7200, 0.15, 900, 164, 5000, 0.15, 0, 7500}); }
