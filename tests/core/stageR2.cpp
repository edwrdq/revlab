// One rotor: its gas, seals, ports and flames.
#include <algorithm>
#include <cmath>
#include "rotary.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec one_rotor() { EngineSpec s = EngineSpec::load(root_path("data/engines/renesis_hp.json")); EngineSpec q = EngineSpec::make_rotary(1, 15, 105, 80); q.intake_ports = s.intake_ports; q.exhaust_port = s.exhaust_port; q.size_rotary_pipes(); return q; }
constexpr double kShut = 350 * kDeg, kOpen = 760 * kDeg, kTop = 540 * kDeg;
struct Burn { double from10to90, last_trailing, last_leading; };
// One charge, burned with the ports shut and no seal leaking, at conditions like those of a solved cycle
Burn burn(double rpm, bool leading, bool trailing, double spark_btdc) {
  const RotorGeometry g;
  auto ch = std::make_shared<RotorChamber>(g, 10 * kDeg, 1.0, leading, trailing);
  Cylinder z(ch, tables());
  z.set_gas(std::make_shared<GasModel>(1.15));
  const double S = ch->speed(rpm);
  z.fill(kShut, 350, 1.05e5, 1.15, 0.08, 1.5 * S, 0.6 * S);
  z.begin_cycle();
  const double d = 0.25 * kDeg, dt = d / (rpm / 60 * 2 * kPi);
  Burn b{0, 0, 0};
  for (double a = kShut; a < kOpen; a += d) {
    z.step(a, a + d, dt, true, Inflow(), kTop - spark_btdc * kDeg, Calibration(), Walls(), rpm);
    if (z.two_zone && z.flame.left[0] > 1e-3 * z.chamber_mass()) b.last_trailing = (a - kTop) / kDeg;
    if (z.two_zone && z.flame.left[2] > 1e-3 * z.chamber_mass()) b.last_leading = (a - kTop) / kDeg;
  }
  b.from10to90 = z.cyc.th_90 > 0 ? (z.cyc.th_90 - z.cyc.th_10) / kDeg : 999;
  return b;
}
}  // namespace

TEST(R(2), "Motored, sealed, no heat loss") {
  RotorGeometry g; g.crevice_share = 0;
  auto ch = std::make_shared<RotorChamber>(g, 0, 1.0);
  Cylinder z(ch, tables());
  auto gas = std::make_shared<GasModel>(1.0);
  z.set_gas(gas);
  Calibration c; c.wall_heat = 0;
  z.fill(270 * kDeg, 330, 1e5, 0, 0, 0, 0);
  const auto air = gas->mix(0, 0);
  const double V0 = ch->chamber(270 * kDeg), d = 0.25 * kDeg;
  double worst = 0, top = 0;
  for (int i = 0; i < 2160; i++) {
    const double a = 270 * kDeg + i * d;
    z.step(a, a + d, d / 500, true, Inflow(), NAN, c, Walls(), 4775);
    // T of the same entropy: integral of cv/T dT = -R ln(V/V0), by bisection
    const double want = -air.R * std::log(ch->chamber(a + d) / V0);
    double lo = 200, hi = 1500;
    for (int k = 0; k < 50; k++) { const double T = 0.5 * (lo + hi); double s = 0; const int m = 64; for (int j = 0; j < m; j++) { const double x = 330 * std::pow(T / 330, (j + 0.5) / m); s += air.cv(x) * std::log(T / 330) / m; } if (s < want) lo = T; else hi = T; }
    const double p = 1e5 * V0 / ch->chamber(a + d) * lo / 330;
    worst = std::max(worst, std::fabs(z.p / p - 1)); top = std::max(top, z.p);
  }
  note("10:1, top pressure %.2f bar", top / 1e5);
  check_max("pressure against the isentrope, worst angle", 100 * worst, 0.5, "%");
}

TEST(R(2), "Mass and energy with leaking seals") {
  const EngineSpec s = one_rotor();
  Engine* e = nullptr;
  solve_speed(s, tables(), Calibration(), 6000, {}, &e);
  std::unique_ptr<Engine> own(e);
  auto energy = [&] { double u = 0; for (int i = 0; i < 3; i++) u += e->cylinder(i).energy(); return u; };
  const double E0 = energy(), m0 = e->total_mass(), leak0 = e->leaked_kg(), leakJ0 = e->leaked_J();
  const auto L0 = e->ledger();
  double in = 0, out = 0, turned = 0;
  while (turned < 6 * kPi - 1e-9) {
    const double dt = std::min({e->max_dt() * 0.85, kDeg / e->omega, (6 * kPi - turned) / e->omega + 1e-12});
    e->step(dt); turned += dt * e->omega;
    in += e->inlet_flow() * dt; for (int k = 0; k < e->outlets(); k++) out += e->outlet_flow(k) * dt;
  }
  const auto L1 = e->ledger();
  double fuel = 0; for (int i = 0; i < 3; i++) fuel += e->last(i).fuel_kg;
  const double gone = (L1.port_J - L0.port_J) - (L1.work_J - L0.work_J) - (L1.heat_J - L0.heat_J) - (e->leaked_J() - leakJ0), dE = energy() - E0;
  note("one cycle of three chambers: %.1f J work, %.1f J to the walls, %.2f%% of the gas past the side seals", L1.work_J - L0.work_J, L1.heat_J - L0.heat_J, 100 * (e->leaked_kg() - leak0) / in);
  check_max("energy not accounted for, over the fuel's", 100 * std::fabs(dE - gone) / (fuel * 44.4e6), 0.1, "%");
  double chambers = e->total_mass() - m0;
  note("mass in %.6g kg with its fuel, out %.6g kg", in, out);
  // the injectors add fuel between: what the balance of the whole engine leaves over must be exactly that
  check_range("mass left over, over the fuel for the air that came in", (chambers - in + out) / (in / s.afr), 0.97, 1.03);
}

TEST(R(2), "Leakage") {
  // Three chambers at fixed pressures and shut ports, one short step: every seal against the formula for a nozzle
  const EngineSpec s = one_rotor();
  Engine e(s, tables(), Calibration(), Grid());
  const double p[3] = {20e5, 4e5, 3e5}, T[3] = {900, 600, 500}, dt = 1e-7;
  auto gas = e.cylinder(0).gas();
  double m0[3], u0 = 0, u1 = 0;
  for (int i = 0; i < 3; i++) { e.cylinder_mut(i).fill(kTop + 20 * kDeg, T[i], p[i], 1.0, 0.0, 0, 0); m0[i] = e.cylinder(i).mass(); u0 += e.cylinder(i).energy(); }
  e.leak_seals(0, dt);
  const auto x = e.cylinder(0).fresh_mix();
  auto nozzle = [&](double ph, double Th, double pl, double A) {
    const double g = 1 + x.R / x.cv(Th), r = std::max(pl / ph, std::pow(2 / (g + 1), g / (g - 1)));
    return A * ph / std::sqrt(x.R * Th) * std::sqrt(2 * g / (g - 1) * (std::pow(r, 2 / g) - std::pow(r, (g + 1) / g)));
  };
  const double A = Calibration().rotary.leak_mm2 * 1e-6;
  const double want[3] = {-nozzle(p[0], T[0], p[1], A) - nozzle(p[0], T[0], p[2], A) - nozzle(p[0], T[0], 99000, 0.3 * A),
                          nozzle(p[0], T[0], p[1], A) - nozzle(p[1], T[1], p[2], A) - nozzle(p[1], T[1], 99000, 0.3 * A),
                          nozzle(p[0], T[0], p[2], A) + nozzle(p[1], T[1], p[2], A) - nozzle(p[2], T[2], 99000, 0.3 * A)};
  double worst = 0, sum = 0;
  for (int i = 0; i < 3; i++) { const double got = (e.cylinder(i).mass() - m0[i]) / dt; worst = std::max(worst, std::fabs(got / want[i] - 1)); sum += e.cylinder(i).mass() - m0[i]; u1 += e.cylinder(i).energy(); }
  (void)gas; (void)u0; (void)u1;
  check_max("flow of each chamber against the nozzle formula, worst", 100 * worst, 1, "%");
  check_max("mass of the three chambers and the case", std::fabs(sum + e.leaked_kg()) / m0[0], 1e-9);
  double loss[2];
  for (int k = 0; k < 2; k++) {
    const double rpm = k ? 8000 : 2000;
    Calibration c1, c2; c1.rotary.leak_mm2 = 1; c2.rotary.leak_mm2 = 2;
    const double a = solve_speed(s, tables(), c1, rpm).torque_Nm, b = solve_speed(s, tables(), c2, rpm).torque_Nm;
    loss[k] = 100 * (1 - b / a);
    note("%.0f rpm: %.1f N m with 1 mm2 a seal, %.1f with 2", rpm, a, b);
  }
  check_min("torque lost to twice the seal area at 2000 rpm", loss[0], 0.1, "%");
  check_min("and at 8000 rpm", loss[1], 0.0, "%");
  check_min("2000 rpm loses more, by", loss[0] - loss[1], 0.1, "%");
}

TEST(R(2), "Ports") {
  const RotorGeometry g;
  auto ends = [&](const std::vector<double>& t, double& from, double& to) { int i = 0; while (t[size_t(i)] > 0) i++; while (t[size_t(i % 1080)] <= 0) i++; from = i - 1; while (t[size_t(i % 1080)] > 0) i++; to = i; };
  struct { const char* n; double a, b; bool round; } p[] = {{"Renesis primary", 3, 335, false}, {"Renesis secondary", 12, 306, false}, {"Renesis auxiliary", 38, 350, false}, {"Renesis exhaust", 760, 1077, false}, {"Standard Power exhaust", 770, 1077, false}, {"13B-REW exhaust", 735, 1128, true}};
  double worst = 0;
  for (auto& q : p) {
    const auto t = q.round ? RotorPorts::peripheral(q.a, q.b) : RotorPorts::side(g, q.a, q.b);
    double from, to; ends(t, from, to);
    note("%s: stated %.0f to %.0f, area above nothing from %.0f to %.0f degrees", q.n, q.a, q.b, from, to);
    worst = std::max({worst, std::fabs(from - q.a), std::fabs(to - q.b)});
  }
  check_max("opening and closing against the stated angles, worst", worst, 1, " degrees");
  auto half = [](const std::vector<double>& t, int open) { int i = open; while (t[size_t(i % 1080)] < 0.5) i++; return double(i - open); };
  const double side = half(RotorPorts::side(g, 760, 1077), 760), round = half(RotorPorts::peripheral(760, 1150), 760);
  note("half open after %.0f degrees at the side, %.0f in the housing", side, round);
  check_max("peripheral over side, degrees to half the area", round / side, 0.99);
}

TEST(R(2), "Two plugs, two flames") {
  const double rpm = 5000;
  const Burn both = burn(rpm, true, true, 25), lead = burn(rpm, true, false, 25), trail = burn(rpm, false, true, 25);
  note("10 to 90%% burned: both plugs %.1f, leading alone %.1f, trailing alone %.1f degrees", both.from10to90, lead.from10to90, trail.from10to90);
  note("leading plug alone: last fresh gas on the leading side at %.0f, on the trailing side at %.0f degrees", lead.last_leading, lead.last_trailing);
  check_min("leading plug alone over both", lead.from10to90 / both.from10to90, 1.0001);
  check_min("trailing plug alone over both", trail.from10to90 / both.from10to90, 1.0001);
  check_min("with one plug the trailing side finishes later, by", lead.last_trailing - lead.last_leading, 1, " degrees");
}

TEST(R(2), "Against a piston engine") {
  const EngineSpec r = EngineSpec::load(root_path("data/engines/renesis_hp.json")), k = EngineSpec::load(root_path("data/engines/k20a2.json"));
  for (double rpm : {4000.0, 7000.0}) {
    double burn_deg[2], heat[2];
    for (int i = 0; i < 2; i++) {
      Engine* e = nullptr;
      const EngineReport q = solve_speed(i ? r : k, tables(), Calibration(), rpm, {}, &e);
      std::unique_ptr<Engine> own(e);
      double h = 0, f = 0; for (int c = 0; c < e->cylinders(); c++) { h += e->last(c).heat_J; f += e->last(c).fuel_kg; }
      burn_deg[i] = q.burn_deg; heat[i] = 100 * h / (f * 44.4e6);
    }
    note("%.0f rpm: 10 to 90%% burned in %.1f degrees (K20A2 %.1f); %.1f%% of the fuel's energy to the walls (%.1f%%)", rpm, burn_deg[1], burn_deg[0], heat[1], heat[0]);
    char w[80];
    snprintf(w, sizeof w, "%.0f rpm: burn takes longer than the K20A2's, ratio", rpm); check_min(w, burn_deg[1] / burn_deg[0], 1.0001);
    snprintf(w, sizeof w, "%.0f rpm: more of the fuel's energy to the walls, ratio", rpm); check_min(w, heat[1] / heat[0], 1.0001);
  }
}
