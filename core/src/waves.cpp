#include "waves.hpp"
#include <algorithm>
#include <cmath>

namespace rl {
PortLog log_ports(Engine& e, int cyl) {
  PortLog g;
  const PipeNet& n = e.net();
  const int h = e.header_pipe(cyl), r = e.runner_pipe(cyl), cells = n.pipes[size_t(h)].n, last = n.pipes[size_t(r)].n - 1;
  g.header_m = n.pipes[size_t(h)].spec.length_m; g.rpm = e.crank_rpm(); g.fire_deg = e.chamber().fire() / kDeg; g.evo_deg = e.evo_angle() / kDeg;
  // Two simple waves pass through each other; each alone would leave the gas at a speed of sound c with the pressure
  // X^(2g/(g-1)), X = c / c_outside (Benson, The Thermodynamics and Gas Dynamics of Internal Combustion Engines, vol. 1).
  constexpr double kG = 1.33, kE = (kG - 1) / (2 * kG), kRex = 289;  // hot exhaust gas
  const double cycle = e.chamber().cycle(), p0 = 1e5;
  for (double turned = 0, t = 0; turned < cycle;) {
    const double dt = std::min(e.max_dt(), 0.25 * kDeg / e.omega);
    e.step(dt); turned += dt * e.omega; t += dt;
    PortRow q;
    q.t = t; q.deg = e.local_angle(cyl) / kDeg; q.p_cyl = e.cylinder(cyl).p;
    q.p_ex = n.pressure(h, 0); q.T_ex = n.temperature(h, 0); q.u_ex = n.velocity(h, 0);
    q.p_in = n.pressure(r, last); q.T_in = n.temperature(r, last); q.u_in = n.velocity(r, last);
    q.lift_ex = e.exhaust_lift(cyl); q.lift_in = e.intake_lift(cyl);
    const double X = std::pow(q.p_ex / p0, kE), d = 0.5 * (kG - 1) * q.u_ex * X / std::sqrt(kG * kRex * q.T_ex);
    q.out = std::pow(0.5 * (X + 1 + d), 1 / kE); q.back = std::pow(0.5 * (X + 1 - d), 1 / kE);
    g.row.push_back(q);
    std::vector<float> c, u;
    for (int i = 0; i < cells; i++) { c.push_back(float(std::sqrt(kG * kRex * n.temperature(h, i)))); u.push_back(float(n.velocity(h, i))); }
    g.c.push_back(std::move(c)); g.u.push_back(std::move(u));
  }
  return g;
}

Echo header_echo(const PortLog& g) {
  Echo e;
  const size_t N = g.row.size(), cells = g.c[0].size();
  auto since = [&](size_t a) { return std::fmod(g.row[a].deg - g.evo_deg + 1440, 2 * g.fire_deg); };
  size_t sent = N, back = N;
  for (size_t i = 0; i < N; i++) if (since(i) < 170 && (sent == N || g.row[i].out > g.row[sent].out)) sent = i;
  // looked for until the exhaust valve is shut
  for (size_t k = 1; k < N; k++) { const size_t i = (sent + k) % N; if (g.row[i].lift_ex <= 0) break; if (back == N || g.row[i].back < g.row[back].back) back = i; }
  if (back == N) return e;
  const double cycle_s = g.row.back().t;
  e.sent_deg = g.row[sent].deg; e.back_deg = g.row[back].deg; e.sent_bar = g.row[sent].out; e.back_bar = g.row[back].back;
  e.solved_s = std::fmod(g.row[back].t - g.row[sent].t + cycle_s, cycle_s);
  double mean = 0;
  for (float c : g.c[sent]) mean += double(c) / double(cells);
  e.still_s = 2 * g.header_m / mean;
  bool down = true;
  double x = 0;
  for (size_t k = 0; k < N; k++) {
    const size_t i = (sent + k) % N, j = (i + 1) % N;
    const double dt = j ? g.row[j].t - g.row[i].t : g.row[0].t;
    const size_t at = std::min(cells - 1, size_t(x / g.header_m * double(cells)));
    const double w = down ? double(g.u[i][at] + g.c[i][at]) : double(g.u[i][at] - g.c[i][at]);
    x += w * dt; e.ridden_s += dt;
    if (down && x >= g.header_m) { x = g.header_m; down = false; }
    if (!down && x <= 0) break;
  }
  return e;
}
}  // namespace rl
