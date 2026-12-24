#include <algorithm>
#include <cmath>
#include "engine.hpp"
#include "test.hpp"
using namespace rl;

namespace {
struct Peak { double rpm, value; };
template <class F> Peak peak(const std::vector<EngineReport>& r, F f) {  // highest of the speeds computed, no smoothing
  size_t b = 0;
  for (size_t i = 0; i < r.size(); i++) if (f(r[i]) > f(r[b])) b = i;
  return {r[b].rpm, f(r[b])};
}
void dyno(const char* id, double hp, double hp_rpm, double hp_tol, double hp_rpm_tol, double lbft, double lbft_rpm, double lbft_rpm_tol, double redline) {
  const auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin")));
  const EngineSpec s = EngineSpec::load(root_path(std::string("data/engines/") + id + ".json"));
  std::vector<double> rpm;
  for (double r = 2000; r <= redline + 600; r += 250) rpm.push_back(r);
  const auto r = sweep(s, t, Calibration(), rpm, 4);
  const Peak P = peak(r, [](const EngineReport& e) { return e.power_W / 745.7; }), T = peak(r, [](const EngineReport& e) { return e.torque_Nm / 1.35582; });
  note("%s", s.name.c_str());
  for (auto& e : r) if (std::lround(e.rpm) % 500 == 0) note("%5.0f rpm  %6.1f lb-ft  %6.1f hp   filling %.3f  BTE %.1f%%  exhaust %4.0f K", e.rpm, e.torque_Nm / 1.35582, e.power_W / 745.7, e.ve, 100 * e.bte, e.T_exhaust_K);
  note("peak power   measured %.1f hp at %.0f rpm,    target %.0f hp at %.0f rpm", P.value, P.rpm, hp, hp_rpm);
  note("peak torque  measured %.1f lb-ft at %.0f rpm, target %.0f lb-ft at %.0f rpm", T.value, T.rpm, lbft, lbft_rpm);
  check_range("peak power", P.value, hp * (1 - hp_tol), hp * (1 + hp_tol), " hp");
  check_range("speed of peak power", P.rpm, hp_rpm - hp_rpm_tol, hp_rpm + hp_rpm_tol, " rpm");
  check_range("peak torque", T.value, lbft * (1 - hp_tol), lbft * (1 + hp_tol), " lb-ft");
  if (lbft_rpm_tol > 0) check_range("speed of peak torque", T.rpm, lbft_rpm - lbft_rpm_tol, lbft_rpm + lbft_rpm_tol, " rpm");
  double lo = 1, hi = 0, Tex = 0;
  for (auto& e : r) { lo = std::min(lo, e.bte); hi = std::max(hi, e.bte); if (e.rpm == P.rpm) Tex = e.T_exhaust_K; }
  check_min("brake thermal efficiency, lowest at full load", 100 * lo, 20, "%");
  check_max("brake thermal efficiency, highest at full load", 100 * hi, 38, "%");
  check_range("exhaust temperature at peak power", Tex, 900, 1300, " K");
}
}  // namespace

TEST(6, "Constants in range") {
  const Calibration c;
  check_range("turbulence intensity", c.turbulence_intensity, 0.5, 2);
  check_range("turbulence decay", c.turbulence_decay, 0.5, 2);
  check_range("wall heat", c.wall_heat, 0.8, 2);
  check_range("friction A", c.friction_A_Pa / 1e5, 0.2, 0.6, " bar");
  check_range("friction C", c.friction_C_Pa_s_m / 1e5, 0.04, 0.12, " bar s/m");
  check_range("valve discharge", c.valve_discharge, 0.85, 1.15);
}
TEST(6, "K20A2, calibrated") { dyno("k20a2", 200, 7400, 0.10, 500, 142, 6000, 900, 7900); }
TEST(6, "F20C, blind") { dyno("f20c", 240, 8300, 0.15, 800, 153, 7500, 0, 9000); }
