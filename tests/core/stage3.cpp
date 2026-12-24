#include <cmath>
#include "cylinder.hpp"
#include "test.hpp"
using namespace rl;

namespace {
struct Rig {
  std::shared_ptr<const Tables> tab = std::make_shared<Tables>(Tables::load(root_path("data/tables.bin")));
  CrankGeometry g;
  std::shared_ptr<const Chamber> ch = std::make_shared<Chamber>(g);
  Calibration cal;
  double ivc = 230 * kDeg, evo = 500 * kDeg;

  // A full charge of ordinary pump-gas engine conditions. The turbulence left by the intake stroke scales with
  // piston speed, because gas speed through the valves does; the factors are those of stage 6's solved cycles.
  Cylinder charge(double rpm, double phi, double f) const {
    Cylinder z(g, ch, tab);
    z.set_gas(std::make_shared<GasModel>(phi));
    const double Sp = g.mean_piston_speed(rpm);
    z.fill(ivc, 350, 1.15e5, phi, f, 1.8 * Sp, 0.7 * Sp);
    return z;
  }
  template <class F> void run(Cylinder& z, double rpm, double spark, double step_deg, F each, const Calibration& c) const {
    const int n = int(std::lround((evo - ivc) / (step_deg * kDeg)));
    const double d = (evo - ivc) / n, dt = d / (rpm / 60 * 2 * kPi);
    z.begin_cycle();
    for (int i = 0; i < n; i++) { z.step(ivc + i * d, ivc + (i + 1) * d, dt, true, Inflow(), spark, c, Walls(), rpm); each(ivc + (i + 1) * d); }
  }
  // Torque at the shaft over the closed part of the cycle, J per cycle: gas work less friction (the parts of the
  // friction that don't depend on the spark are left out, they move nothing)
  double torque(const Cylinder& z) const { return z.cyc.work_J - Calibration::friction_B * z.cyc.p_max * g.displacement(); }
  Cylinder fired(double rpm, double phi, double f, double spark, double step_deg = 0.25) const {
    Cylinder z = charge(rpm, phi, f);
    run(z, rpm, spark, step_deg, [](double) {}, cal);
    return z;
  }
};
double deg(double r) { return r / kDeg; }
constexpr double kTdc = 2 * kPi;
}  // namespace

TEST(3, "Flame speed function") {
  const Csv t = read_csv("laminar_flame_speed.csv");
  double cool = 0, hot = 0;
  for (size_t r = 0; r < t.rows.size(); r++) {
    const double T = t.num(r, "Tu_K"), p = t.num(r, "p_bar") * 1e5, ref = t.num(r, "S_L_cm_s") / 100, s = laminar_flame_speed(t.num(r, "phi"), T, p, 0);
    note("phi %.1f, %.0f K, %.1f bar: %.3f m/s, reference %.3f, Metghalchi and Keck %.3f", t.num(r, "phi"), T, p / 1e5, s, ref, metghalchi_keck(t.num(r, "phi"), T, p));
    (T < 500 ? cool : hot) = std::max(T < 500 ? cool : hot, std::fabs(s / ref - 1));
  }
  check_max("worst error at 298 and 400 K", 100 * cool, 25, "%");
  check_max("worst error at 700 K and above", 100 * hot, 10, "%");
}

TEST(3, "Chamber geometry") {
  Rig r;
  double e = 0;
  for (double th = 0; th < 4 * kPi; th += 0.01) {
    const double h = 1e-5;
    e = std::max(e, std::fabs((r.g.drop(th + h) - r.g.drop(th - h)) / (2 * h) - r.g.drop_rate(th)) / r.g.stroke_m);
    e = std::max(e, std::fabs((r.g.drop_rate(th + h) - r.g.drop_rate(th - h)) / (2 * h) - r.g.drop_accel(th)) / r.g.stroke_m);
  }
  check_max("piston speed and acceleration against differences", e, 1e-6);
  check_max("volume ratio against the compression ratio", std::fabs(r.g.volume(kPi) / r.g.volume(0) / 11 - 1), 1e-12);
  // a free ball far from any wall has the area of a hemisphere cut by the roof, so between 1/4 and 1/2 of a sphere
  const double rr = 0.02, V = r.g.volume(kPi), q = 0.25, v = q * q * q * V;
  const auto a = r.ch->at(q, r.g.stroke_m);
  note("roof %.1f mm, dome %.1f mm, gap %.2f mm; flame area %.1f cm2 at %.1f cm3 burned", r.ch->roof_height() * 1e3, r.ch->dome_height() * 1e3, r.ch->gap() * 1e3, a.flame * 1e4, v * 1e6);
  (void)rr;
  check_range("flame area, relative to a free sphere of the same volume", a.flame / (std::cbrt(36 * kPi * v * v)), 0.4, 1.0);
  // integrating volume over area must be consistent: dV = A dr, so the time to cross at 1 m/s is a real distance
  double dist = 0;
  for (int i = 1; i <= 4000; i++) { const double q0 = (i - 1) / 4000.0, q1 = i / 4000.0, Af = r.ch->at(0.5 * (q0 + q1), 0).flame; if (q1 < 0.995 && Af > 0) dist += (q1 * q1 * q1 - q0 * q0 * q0) * r.g.volume(0) / Af; }
  check_range("flame path from plug to the far wall at top centre", dist * 1e3, 35, 50, " mm");
}

TEST(3, "Motored compression") {
  Rig r;
  r.g.crevice_ratio = 0;  // crevices cool the gas they take in, so "no heat loss" means none of them either
  Calibration c; c.wall_heat = 0;
  for (double phi : {0.0, 1.0}) {
    Cylinder z = r.charge(3000, phi, 0);
    const double V0 = z.V, T0 = z.T, p0 = z.p;
    const Moles n = fuel_air(phi);
    double worst = 0;
    r.run(z, 3000, NAN, 0.25, [&](double) {
      const TP e = isentropic_compression(n, T0, p0, V0 / z.V);
      worst = std::max({worst, std::fabs(z.p / e.p_Pa - 1), std::fabs(z.T / e.T_K - 1)});
    }, c);
    check_max(phi == 0 ? "air, worst departure from the isentrope at any angle" : "fuel and air, worst departure from the isentrope at any angle", 100 * worst, 0.5, "%");
  }
  note("energy polynomials: worst fit error %.3f%%", 100 * GasModel(1).fit_error);
}

TEST(3, "Energy and mass balance") {
  Rig r;
  for (double phi : {0.8, 1.0, 1.2}) for (double step : {0.25, 1.0}) {
    Cylinder z = r.charge(3000, phi, 0.05);
    const double U0 = z.energy(), M0 = z.mass(), fuel = z.m[kFuel];
    r.run(z, 3000, kTdc - 25 * kDeg, step, [](double) {}, r.cal);
    // measure the end state from its temperatures and composition, not from the running total
    BurnedTable::Slice s; r.tab->burned.slice(z.phi_cyl, s);
    const auto b = s.state(z.T_b, z.p);
    const double mcr = z.crevice_mass(), mu = z.chamber_mass() - z.m_b, Ucr = z.energy() - z.U;
    const double U1 = z.m_b * b.u + (mu > 0 ? mu * (z.h_u - z.fresh_mix().R * z.T_u) : 0) + Ucr;
    char w[96];
    snprintf(w, sizeof w, "phi %.1f, %.2f degree steps: work + heat + energy change over fuel energy", phi, step);
    check_max(w, 100 * std::fabs(U1 - U0 + z.cyc.work_J + z.cyc.heat_J) / (fuel * 44.3e6), 0.1, "%");
    snprintf(w, sizeof w, "phi %.1f, %.2f degree steps: mass from volumes and temperatures", phi, step);
    // mass as pressure, volume and temperature give it, zone by zone
    const double Vu = mu > 0 ? mu * z.fresh_mix().R * z.T_u / z.p : 0, m_pvt = z.p * (z.V - Vu) / (b.R * z.T_b) + mu + mcr;
    const double M1 = z.mass();
    check_max(w, std::max(std::fabs(m_pvt / M0 - 1), std::fabs(M1 / M0 - 1)), 1e-10);
    z.step(r.evo, r.evo + 1e-3, 1e-6, false, Inflow(), NAN, r.cal, Walls(), 3000);  // valve opens, nothing flows yet
    snprintf(w, sizeof w, "phi %.1f, %.2f degree steps: mass after the zones merge", phi, step);
    check_max(w, std::fabs(z.mass() / M0 - 1), 1e-10);
    note("burned %.4f, work %.1f J, heat %.1f J, NO %.0f ppm", 1 - z.cyc.unburned, z.cyc.work_J, z.cyc.heat_J, 1e6 * z.nNO / (z.p * z.V / (kR * z.T)));
  }
}

TEST(3, "Spark timing") {
  Rig r;
  for (double rpm : {2000.0, 4000.0, 6000.0}) {
    std::vector<double> W;
    double best = -1, bs = 0;
    for (double a = -70; a <= 20; a += 1) { const Cylinder z = r.fired(rpm, 1.0, 0.05, kTdc + a * kDeg); W.push_back(r.torque(z)); if (W.back() > best) { best = W.back(); bs = a; } }
    int maxima = 0;
    for (size_t i = 1; i + 1 < W.size(); i++) maxima += W[i] > W[i - 1] && W[i] >= W[i + 1];
    double lo = bs - 1, hi = bs + 1;
    for (int i = 0; i < 25; i++) { const double a = lo + (hi - lo) / 3, b = hi - (hi - lo) / 3; if (r.torque(r.fired(rpm, 1, .05, kTdc + a * kDeg)) < r.torque(r.fired(rpm, 1, .05, kTdc + b * kDeg))) lo = a; else hi = b; }
    const Cylinder z = r.fired(rpm, 1.0, 0.05, kTdc + lo * kDeg);
    char w[96];
    snprintf(w, sizeof w, "%.0f rpm: number of torque maxima over the sweep", rpm); check_range(w, maxima, 1, 1);
    snprintf(w, sizeof w, "%.0f rpm: peak pressure after top centre at best torque", rpm); check_range(w, deg(z.cyc.th_pmax - kTdc), 8, 22, " deg");
    snprintf(w, sizeof w, "%.0f rpm: half burned after top centre at best torque", rpm); check_range(w, deg(z.cyc.th_50 - kTdc), 4, 14, " deg");
    note("best spark %.1f deg, peak %.1f bar, 10 to 90%% in %.1f deg, u' at spark %.2f m/s (%.2f piston speeds), knock %.2f", lo, z.cyc.p_max / 1e5, deg(z.cyc.th_90 - z.cyc.th_10), z.cyc.u_prime_spark, z.cyc.u_prime_spark / r.g.mean_piston_speed(rpm), z.cyc.knock);
  }
}

TEST(3, "Burn duration") {
  Rig r;
  auto dur = [&](double rpm, double phi, double f) {
    const SparkResult s = best_spark(r.charge(rpm, phi, f), r.ivc, r.evo, rpm, r.cal, Walls(), 0.25 * kDeg);
    const Cylinder z = r.fired(rpm, phi, f, s.mbt);
    return deg(z.cyc.th_90 - z.cyc.th_10);
  };
  const double d2 = dur(2000, 1, .05), d6 = dur(6000, 1, .05);
  note("10 to 90%%: %.1f deg at 2000 rpm, %.1f at 4000, %.1f at 6000", d2, dur(4000, 1, .05), d6);
  check_max("rise in burn duration from 2000 to 6000 rpm", 100 * (d6 / d2 - 1), 40, "%");
  const double phis[] = {0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4};
  double d[8]; int imin = 0;
  for (int i = 0; i < 8; i++) { d[i] = dur(4000, phis[i], .05); if (d[i] < d[imin]) imin = i; }
  note("4000 rpm, phi 0.7 to 1.4: %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f deg", d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
  check_range("equivalence ratio that burns fastest", phis[imin], 1.0, 1.2);
  bool mono = true;
  for (int i = 1; i < 8; i++) mono &= i <= imin ? d[i] < d[i - 1] : d[i] > d[i - 1];
  check_true("slower the further from there, both ways", mono);
  const double r0 = dur(4000, 1, 0), r1 = dur(4000, 1, .1), r2 = dur(4000, 1, .2);
  note("residual 0, 10, 20%%: %.1f %.1f %.1f deg", r0, r1, r2);
  check_true("more residual gas burns slower", r0 < r1 && r1 < r2);
}
