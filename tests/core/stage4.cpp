#include <chrono>
#include <cmath>
#include "pipes.hpp"
#include "test.hpp"
using namespace rl;

namespace {
GasModel constant_gamma(double gamma) {  // a gas with constant heat capacity, for the exact solutions
  GasModel g(1);
  for (int l = 0; l < kLumps; l++) { for (double& e : g.e[l]) e = 0; g.R[l] = 287; g.e[l][1] = 1000 * 287 / (gamma - 1); }
  return g;
}
PipeSpec smooth(double L, double d0, double d1) { PipeSpec s; s.length_m = L; s.d0_m = d0; s.d1_m = d1; s.friction = 0; s.heat = 0; return s; }
double exact_psi(double r, double g) {
  const double rc = std::pow(2 / (g + 1), g / (g - 1));
  r = std::max(r, rc);
  return std::sqrt(2 * g / (g - 1) * (std::pow(r, 2 / g) - std::pow(r, (g + 1) / g)));
}
}  // namespace

TEST(4, "Sod tube") {
  const Csv t = read_csv("sod_exact_t0.2.csv");
  // scaled to ordinary units: density 1 kg/m3, pressure 1e5 Pa, so speeds scale with sqrt(1e5) m/s
  const double us = std::sqrt(1e5);
  PipeNet n(constant_gamma(1.4));
  n.add(smooth(1, .05, .05), 1.0 / 200);
  for (int i = -1; i <= 200; i++) { const bool l = i < 100; const double rho = l ? 1 : .125, p = l ? 1e5 : 1e4; n.set_cell(0, i, p, p / (rho * 287), 0, 0, 0); }
  n.finish();
  double tm = 0;
  while (tm < 0.2 / us) { const double dt = std::min(n.max_dt(0.9), 0.2 / us - tm + 1e-15); n.step(dt); tm += dt; }
  double e = 0, eu = 0, ep = 0;
  for (int i = 0; i < 200; i++) { e += std::fabs(n.density(0, i) - t.num(size_t(i), "rho")) / 200; eu += std::fabs(n.velocity(0, i) / us - t.num(size_t(i), "u")) / 200; ep += std::fabs(n.pressure(0, i) / 1e5 - t.num(size_t(i), "p")) / 200; }
  check_max("mean absolute density error, 200 cells", e, 0.005);
  note("velocity error %.4f, pressure error %.4f", eu, ep);
}

TEST(4, "Order of accuracy") {
  std::vector<std::vector<double>> r;
  for (int N : {100, 200, 400}) {
    PipeNet n(GasModel(1.0));
    n.add(smooth(1, .05, .05), 1.0 / N);
    // a smooth pulse of pressure, density and velocity that stays clear of both ends; cell averages by Gauss points
    for (int i = -1; i <= N; i++) {
      double q = 0;
      for (double g : {-0.2886751345948129, 0.2886751345948129}) { const double x = (i + 0.5 + g) / N - 0.5; q += 0.5 * std::exp(-x * x / 0.0072); }
      const double p = 1e5 * (1 + 0.05 * q);
      n.set_cell(0, i, p, 300 * std::pow(p / 1e5, 0.2857), 0, 0, 40 * q);
    }
    n.finish();
    const double t1 = 0.0006;
    double tm = 0;
    const double dt0 = 0.6 / N / 420;
    while (tm < t1 * (1 - 1e-9)) { const double dt = std::min(dt0, t1 - tm); n.step(dt); tm += dt; }
    std::vector<double> c(100, 0);
    for (int i = 0; i < N; i++) c[size_t(i * 100 / N)] += n.pressure(0, i) * 100 / N;
    r.push_back(c);
  }
  double a = 0, b = 0;
  for (size_t i = 10; i < 90; i++) { a += std::fabs(r[0][i] - r[1][i]); b += std::fabs(r[1][i] - r[2][i]); }
  note("differences 100 to 200 cells: %.4g Pa, 200 to 400 cells: %.4g Pa", a / 80, b / 80);
  check_min("observed order, 100, 200 and 400 cells", std::log2(a / b), 1.7);
}

TEST(4, "Pipe resonance") {
  for (int open = 0; open < 2; open++) for (double T : {300.0, 900.0}) {
    const GasModel g(1.0);
    const double L = 0.6;
    PipeNet n(g);
    const double yb = T > 500 ? 1 : 0;
    n.add(smooth(L, .04, .04), 0.01);
    const auto mx = g.mix(0, yb);
    const double c = std::sqrt((1 + mx.R / mx.cv(T)) * mx.R * T);
    Reservoir air; air.set(1e5, T, mx, 0, yb);
    for (int i = -1; i <= n.pipes[0].n; i++) { const double x = (i + .5) * n.pipes[0].dx; n.set_cell(0, i, 1e5 * (1 + 0.01 * std::cos(kPiPipe * x / L * (open ? 0.5 : 1))), T, 0, yb, 0); }
    if (open) n.pipes[0].end[1] = {&air, 1, 0, 0, 1};
    n.finish();
    const double f0 = open ? c / (4 * L) : c / (2 * L);
    double t = 0, last = n.pressure(0, 0) - 1e5, t1 = 0, t2 = 0; int k = 0;
    while (k < 21) {
      const double dt = n.max_dt(0.8);
      n.step(dt); t += dt;
      const double p = n.pressure(0, 0) - 1e5;
      if (last * p < 0) { const double tc = t - dt * p / (p - last); if (k == 0) t1 = tc; t2 = tc; k++; }
      last = p;
    }
    const double f = 20 / (2 * (t2 - t1));
    char w[96];
    snprintf(w, sizeof w, "%s pipe at %.0f K, error from %s", open ? "closed-open" : "closed-closed", T, open ? "c/4L" : "c/2L");
    check_max(w, 100 * std::fabs(f / f0 - 1), open ? 2 : 1, "%");
    note("%.1f Hz, theory %.1f Hz", f, f0);
  }
}

TEST(4, "Steady flow through an area change") {
  const GasModel g(1.0);
  for (double pe : {0.97e5, 0.85e5}) {
    PipeNet n(g);
    n.add(smooth(0.4, .05, .035), 0.008);
    Reservoir in, out;
    in.set(1e5, 300, g.mix(0, 0), 0, 0); out.set(pe, 300, g.mix(0, 0), 0, 0);
    n.pipes[0].end[0] = {&in, 1, 0, 0, 1}; n.pipes[0].end[1] = {&out, 1, 0, 0, 1};
    n.fill(0, pe, 300, 0, 0); n.finish();
    for (double t = 0; t < 0.4;) { const double dt = n.max_dt(0.8); n.step(dt); t += dt; }
    const double gam = 1 + g.R[kAir] / g.mix(0, 0).cv(298), R = g.R[kAir];
    const double m = n.area(0, n.pipes[0].n) * 1e5 / std::sqrt(R * 300) * exact_psi(pe / 1e5, gam);
    double wp = 0, wm = 0;
    for (int i = 0; i < n.pipes[0].n; i++) {
      // the isentropic relation at this cell's area: find the subsonic pressure that passes m
      const double A = 0.5 * (n.area(0, i) + n.area(0, i + 1));
      double lo = std::pow(2 / (gam + 1), gam / (gam - 1)), hi = 1;
      for (int k = 0; k < 60; k++) { const double r = 0.5 * (lo + hi); if (A * 1e5 / std::sqrt(R * 300) * exact_psi(r, gam) > m) lo = r; else hi = r; }
      wp = std::max(wp, std::fabs(n.pressure(0, i) / 1e5 / lo - 1));
      wm = std::max(wm, std::fabs(n.density(0, i) * n.velocity(0, i) * A / m - 1));
    }
    char w[96];
    snprintf(w, sizeof w, "exit at %.2f bar: worst pressure error along the pipe", pe / 1e5); check_max(w, 100 * wp, 1, "%");
    snprintf(w, sizeof w, "exit at %.2f bar: worst mass flow error along the pipe", pe / 1e5); check_max(w, 100 * wm, 1, "%");
  }
}

TEST(4, "Orifice flow") {
  const GasModel g(1.0);
  double sub = 0, choked = 0;
  for (double T : {300.0, 1200.0}) for (double r : {0.98, 0.9, 0.8, 0.7, 0.6, 0.4, 0.2}) {
    const double yb = T > 500;
    const auto m = g.mix(0, yb);
    Reservoir a, b; a.set(3e5, T, m, 0, yb); b.set(3e5 * r, T, m, 0, yb);
    const double gam = 1 + m.R / m.cv(T), ref = 1e-4 * 3e5 / std::sqrt(m.R * T) * exact_psi(r, gam);
    const double e = std::fabs(orifice(a, b, 1e-4, 1e-5) / ref - 1);
    (r > 0.56 ? sub : choked) = std::max(r > 0.56 ? sub : choked, e);
  }
  check_max("between volumes, below choking", 100 * sub, 1, "%");
  check_max("between volumes, choked", 100 * choked, 1, "%");
  // the same through the end of a pipe much wider than the hole, as at a valve
  sub = choked = 0;
  for (double r : {0.9, 0.7, 0.3}) {
    PipeNet n(g);
    n.add(smooth(0.2, .06, .06), 0.01);
    Reservoir a, b; a.set(3e5, 400, g.mix(0, 0), 0, 0); b.set(3e5 * r, 400, g.mix(0, 0), 0, 0);
    const double hole = 1.5e-4;
    n.pipes[0].end[0] = {&a, 1, 0, 0, 1}; n.pipes[0].end[1] = {&b, hole, 0, 0, 1};
    n.fill(0, 3e5, 400, 0, 0); n.finish();
    for (double t = 0; t < 0.3;) { const double dt = n.max_dt(0.8); n.step(dt); t += dt; }
    const double gam = 1 + g.R[kAir] / g.mix(0, 0).cv(400), ref = hole * 3e5 / std::sqrt(g.R[kAir] * 400) * exact_psi(r, gam);
    const double e = std::fabs(n.pipes[0].end[1].mdot / ref - 1);
    (r > 0.56 ? sub : choked) = std::max(r > 0.56 ? sub : choked, e);
  }
  check_max("at a pipe end, below choking", 100 * sub, 1, "%");
  check_max("at a pipe end, choked", 100 * choked, 1, "%");
}

TEST(4, "Closed network") {
  const GasModel g(1.0);
  PipeNet n(g);
  Volume a, b; a.V = 4e-4; b.V = 2e-3;
  for (int i = 0; i < 4; i++) { PipeSpec s; s.length_m = 0.3 + 0.13 * i; s.d0_m = 0.035; s.d1_m = 0.035 + 0.004 * i; s.heat = 0; s.loss_K = 0.5; n.add(s, 0.012); }
  a.fill(g, 1.2e5, 700, 0.0, 0.9); b.fill(g, 0.9e5, 320, 0.03, 0.0);
  for (int i = 0; i < 4; i++) { n.fill(i, 1e5 * (1 + 0.6 * i), 300 + 300 * i, 0.02 * i, 0.3 * i); n.pipes[size_t(i)].end[1] = {&a.res, 1, 0, 0, 1}; }
  n.pipes[0].end[0] = {&b.res, 1, 0, 0, 1}; n.pipes[1].end[0] = {&b.res, 3e-4, 0, 0, 1};
  n.finish();
  const double m0 = n.mass() + a.mass() + b.mass(), e0 = n.energy() + a.U + b.U;
  // energies are absolute and nearly cancel, so the yardstick is the energy above 0 K scale: p V / (gamma - 1)
  double scale = a.p * a.V / .35 + b.p * b.V / .35;
  for (int i = 0; i < 4; i++) for (int k = 0; k < n.pipes[size_t(i)].n; k++) scale += n.pressure(i, k) * n.area(i, k + .5) * n.pipes[size_t(i)].dx / .35;
  int steps = 0;
  for (double t = 0; t < 0.1; steps++) { const double dt = n.max_dt(0.8); n.step(dt); a.update(g, dt); b.update(g, dt); orifice(a.res, b.res, 1e-5, dt); t += dt; }
  a.update(g, 0); b.update(g, 0);
  note("%d steps", steps);
  check_max("mass, relative change", std::fabs((n.mass() + a.mass() + b.mass()) / m0 - 1), 1e-9);
  check_max("energy, relative change", std::fabs(n.energy() + a.U + b.U - e0) / scale, 1e-9);
}

TEST(4, "Cost") {
  const GasModel g(1.0);
  PipeNet n(g);
  Reservoir air; air.set(1e5, 300, g.mix(0, 0), 0, 0);
  for (int i = 0; i < 8; i++) { PipeSpec s; s.length_m = 0.6; n.add(s, 0.025); }
  for (int i = 0; i < 8; i++) { n.fill(i, 1.3e5, 800, 0, 1); n.pipes[size_t(i)].end[1] = {&air, 1e-3, 0, 0, 1}; }
  n.finish();
  const auto t0 = std::chrono::steady_clock::now();
  const int N = 40000;
  for (int i = 0; i < N; i++) n.step(1e-5);
  const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  note("%d cells in 8 pipes: %.1f ns per cell and step, ends included", n.cells(), s / N / n.cells() * 1e9);
  check_max("pipe update cost", s / N / n.cells() * 1e9, 200, " ns per cell");
}

TEST(4, "Entry loss") {
  const GasModel g(1.0);
  for (double K : {0.0, 0.15, 0.5}) {
    PipeNet n(g);
    n.add(smooth(0.3, .05, .05), 0.01);
    Reservoir a, b; a.set(1.05e5, 300, g.mix(0, 0), 0, 0); b.set(1e5, 300, g.mix(0, 0), 0, 0);
    n.pipes[0].end[0] = {&a, 1, 0, 0, entry_cd(K)}; n.pipes[0].end[1] = {&b, 1, 0, 0, 1};
    n.fill(0, 1e5, 300, 0, 0); n.finish();
    for (double t = 0; t < 0.5;) { const double dt = n.max_dt(0.8); n.step(dt); t += dt; }
    const double q = 0.5 * n.density(0, 15) * std::pow(n.velocity(0, 15), 2);
    char w[64];
    snprintf(w, sizeof w, "K = %.2f: drop from rest in velocity heads, less 1 + K", K);
    check_max(w, std::fabs((1.05e5 - n.pressure(0, 15)) / q - (1 + K)), 0.05);
  }
}

// A pipe full of gas at rest is opened to a low pressure. The exact answer is a centred expansion fan: the end face goes
// to the outside pressure, or to sonic flow if that comes first, and stays there until the wave returns.
TEST(4, "Strong outflow") {
  const GasModel g(1.0);
  for (double ratio : {1.1, 1.5, 1.8, 2.5, 5.0}) {
    PipeNet n(g);
    const double L = 0.5, dx = 0.01, p0 = ratio * 1e5, T0 = 900;
    n.add(smooth(L, .04, .04), dx);
    Reservoir b; b.set(1e5, T0, g.mix(0, 1), 0, 1);
    n.pipes[0].end[1] = {&b, 1, 0, 0, 1};
    n.fill(0, p0, T0, 0, 1); n.finish();
    const auto m = g.mix(0, 1);
    const double cp = (m.enthalpy(T0 + 1) - m.enthalpy(T0 - 1)) / 2, k = cp / (cp - m.R), c0 = std::sqrt(k * m.R * T0), rho0 = p0 / (m.R * T0);
    const double a = std::max(std::pow(1 / ratio, (k - 1) / (2 * k)), 2 / (k + 1));   // sound speed at the face over c0
    const double flux = rho0 * std::pow(a, 2 / (k - 1)) * 2 / (k - 1) * (1 - a) * c0, end = 1.5 * L / c0;
    double t = 0, out = 0;
    while (t < end) { const double dt = std::min(n.max_dt(0.8), end - t + 1e-15); n.step(dt); out += n.pipes[0].end[1].mdot * dt; t += dt; }
    char w[80];
    snprintf(w, sizeof w, "pressure ratio %.1f: mass out of an open end against the exact fan", ratio);
    check_max(w, 100 * std::fabs(out / (flux * n.area(0, 50) * end) - 1), 3.0, "%");
  }
}

// One pipe into a collector and a wider one out. Slow, steady flow loses (1 - a)^2 velocity heads of total pressure, the
// Borda-Carnot loss of a sudden widening; a plain volume loses the whole head.
TEST(4, "Collector") {
  const GasModel g(1.0);
  for (double d2 : {0.045, 0.054, 0.07}) {
    PipeNet n(g);
    n.add(smooth(0.3, .04, .04), 0.01); n.add(smooth(0.3, d2, d2), 0.01);
    Reservoir a, b; a.set(1.03e5, 300, g.mix(0, 0), 0, 0); b.set(1e5, 300, g.mix(0, 0), 0, 0);
    Volume v; v.V = 2e-4; v.fill(g, 1e5, 300, 0, 0);
    n.pipes[0].end[0] = {&a, 1, 0, 0, 1}; n.pipes[0].end[1] = {&v.res, 1, 0, 0, 1};
    n.pipes[1].end[0] = {&v.res, 1, 0, 0, 1}; n.pipes[1].end[1] = {&b, 1, 0, 0, 1};
    n.fill(0, 1e5, 300, 0, 0); n.fill(1, 1e5, 300, 0, 0); n.finish();
    double loss = 0, t = 0; int k = 0;
    while (t < 0.6) {
      const double dt = n.max_dt(0.8);
      n.step(dt); v.update(g, dt);
      n.pipes[1].end[0].ram = collector_ram(v, n.area(1, 0), n.pipes[1].end[0].thrust, 1.0);
      t += dt;
      if (t > 0.5) {
        const double q1 = 0.5 * n.density(0, 29) * std::pow(n.velocity(0, 29), 2), q2 = 0.5 * n.density(1, 0) * std::pow(n.velocity(1, 0), 2);
        loss += (n.pressure(0, 29) + q1 - n.pressure(1, 0) - q2) / q1; k++;
      }
    }
    const double ar = std::pow(0.04 / d2, 2);
    char w[96];
    snprintf(w, sizeof w, "40 to %.0f mm: total pressure lost in velocity heads, less (1 - a)^2 = %.3f", 1e3 * d2, (1 - ar) * (1 - ar));
    check_max(w, std::fabs(loss / k - (1 - ar) * (1 - ar)), 0.1);
  }
}

// A duct without losses that runs straight into a throttle plate: the plate must pass what a nozzle fed from the outside air passes.
TEST(4, "Throttle at the end of a duct") {
  const GasModel g(1.0);
  for (double open : {0.2, 0.5, 0.75}) {
    PipeNet n(g);
    n.add(smooth(0.5, .07, .07), 0.02);
    Reservoir a, b; a.set(1e5, 300, g.mix(0, 0), 0, 0); b.set(0.97e5, 300, g.mix(0, 0), 0, 0);
    Volume v; v.V = 2.5e-4; v.fill(g, 1e5, 300, 0, 0);
    n.pipes[0].end[0] = {&a, 1, 0, 0, 1}; n.pipes[0].end[1] = {&v.res, 1, 0, 0, 1};
    n.fill(0, 1e5, 300, 0, 0); n.finish();
    const double A = open * n.area(0, 0);
    double t = 0, sum = 0; int k = 0;
    while (t < 1.0) {
      const double dt = n.max_dt(0.8);
      n.step(dt);
      const double q = orifice(v.res, b, A, dt, v.head);
      v.update(g, dt); t += dt;
      if (t > 0.8) { sum += q; k++; }
    }
    const double exact = 1e5 / std::sqrt(a.R * 300) * A * exact_psi(0.97, a.gamma);
    char w[80];
    snprintf(w, sizeof w, "plate open to %.0f%% of the duct: flow %.4f kg/s, exact %.4f, error", 100 * open, sum / k, exact);
    check_max(w, 100 * std::fabs(sum / k / exact - 1), 1, "%");
  }
}

// A valve end is solved from the last step's answer. Whatever the last step was, the answer must be the one a cold start gives.
TEST(4, "Pipe end after a sudden change") {
  const GasModel g(1.0);
  uint32_t s = 7;
  auto rnd = [&](double a, double b) { s = s * 1664525u + 1013904223u; return a + (b - a) * (s / 4294967296.0); };
  double worst = 0;
  int big = 0;
  for (int k = 0; k < 4000; k++) {
    const double p1 = std::exp(rnd(std::log(0.4e5), std::log(4e5))), p2 = std::exp(rnd(std::log(0.4e5), std::log(4e5))), T1 = rnd(300, 1400), T2 = rnd(300, 1400);
    // half of the first states are close to balance, where the flow changes most steeply with pressure
    const double r1 = k % 2 ? p1 * (1 + (rnd(0, 1) < 0.5 ? -1 : 1) * std::pow(10, rnd(-9, -2))) : std::exp(rnd(std::log(0.03e5), std::log(60e5))), r2 = std::exp(rnd(std::log(0.03e5), std::log(60e5)));
    const double a1 = std::exp(rnd(std::log(1e-6), std::log(2e-3))), a2 = std::exp(rnd(std::log(1e-6), std::log(2e-3))), u = rnd(-150, 150);
    double m[2];
    for (int cold = 0; cold < 2; cold++) {
      PipeNet n(g);
      n.add(smooth(0.1, .04, .04), 0.01);
      Reservoir a;
      auto put = [&](double p, double T, double pr, double Tr, double area, double v) {
        a.set(pr, Tr, g.mix(0, 0), 0, 0);
        n.pipes[0].end[1].res = &a; n.pipes[0].end[1].area_eff = area;
        n.fill(0, p, T, 0, 0, v); n.finish();
        n.step(1e-9);
      };
      if (!cold) put(p1, T1, r1, T2, a1, 0);
      put(p2, T2, r2, T1, a2, u);
      m[cold] = n.pipes[0].end[1].mdot;
    }
    const double e = std::fabs(m[0] - m[1]) / std::max(std::fabs(m[1]), 1e-4);
    worst = std::max(worst, e); big += e > 1e-3;
  }
  note("4000 random pairs of states, %d differ by more than 0.1%%", big);
  check_max("largest difference between a warm and a cold start", 100 * worst, 0.1, "%");
}
