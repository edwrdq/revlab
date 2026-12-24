#include "pipes.hpp"
#include "team.hpp"
#include <algorithm>
#include <cmath>

namespace rl {
NozzleGamma nozzle_gamma(double g) {
  // exact expressions tabulated once: psi_c = sqrt(g) (2/(g+1))^((g+1)/(2(g-1))), r_c = (2/(g+1))^(g/(g-1))
  constexpr int n = 81;
  constexpr double g0 = 1.05, dg = 0.01;
  static const struct Tab { NozzleGamma v[n]; Tab() { for (int i = 0; i < n; i++) { const double q = g0 + dg * i; v[i] = {std::sqrt(q) * std::pow(2 / (q + 1), (q + 1) / (2 * (q - 1))), std::pow(2 / (q + 1), q / (q - 1))}; } } } t;
  const double x = std::clamp((g - g0) / dg, 0.0, n - 1.001);
  const int i = int(x);
  const double f = x - i;
  return {t.v[i].psi_c + f * (t.v[i + 1].psi_c - t.v[i].psi_c), t.v[i].r_c + f * (t.v[i + 1].r_c - t.v[i].r_c)};
}
double nozzle_psi(double r, const NozzleGamma& g) {
  if (r >= 1) return 0;
  if (r <= g.r_c) return g.psi_c;
  const double x = (r - g.r_c) / (1 - g.r_c);
  // the ellipse, corrected to the exact limit sqrt(2 (1 - r)) as the pressure drop vanishes
  const double end = std::sqrt(1 - g.r_c) / g.psi_c - 1;
  return g.psi_c * std::sqrt(1 - x * x) * (1 + end * x * x);
}
double orifice(Reservoir& a, Reservoir& b, double area, double dt, double head) {
  const double pa = a.p + head;
  const bool on = pa >= b.p;  // head is never negative, so otherwise a.p < b.p and the flow goes back
  Reservoir &hi = on ? a : b, &lo = on ? b : a;
  const double ph = on ? pa : b.p, pl = on ? b.p : a.p;
  const double m = area * ph / std::sqrt(hi.R * hi.T) * nozzle_psi(pl / ph, nozzle_gamma(hi.gamma));
  const double d = m * dt;
  hi.dm -= d; hi.dmf -= d * hi.yf; hi.dmb -= d * hi.yb; hi.dH -= d * hi.h; hi.out += d;
  lo.dm += d; lo.dmf += d * hi.yf; lo.dmb += d * hi.yb; lo.dH += d * hi.h;
  return on ? m : -m;
}

void Volume::fill(const GasModel& g, double p0, double T0, double yf, double yb) {
  const auto x = g.mix(yf, yb);
  const double M = p0 * V / (x.R * T0);
  m[kFuel] = M * yf; m[kBurned] = M * yb; m[kAir] = M - m[kFuel] - m[kBurned];
  U = M * x.energy(T0); T = T0; p = p0;
  res.set(p, T, x, yf, yb); res.clear();
}
void Volume::update(const GasModel& g, double dt) {
  m[kAir] += res.dm - res.dmf - res.dmb; m[kFuel] += res.dmf; m[kBurned] += res.dmb;
  U += res.dH + h_W_m2K * wall_area * (wall_K - T) * dt;
  const double res0_in = res.dm + res.out, res0_out = res.out, res0_push = res.push, res0_jet = res.jet;
  res.clear();
  const double M = mass();
  // what came in replaces what was there, at the rate the volume is swept
  const double in = std::max(res0_in, 0.0), f = std::min(std::max(in, res0_out) / M, 1.0);
  push += f * (res0_push / dt - push);
  if (in > 0) head += f * (res0_jet / in * M / V - head); else head -= f * head;
  const double yf = m[kFuel] / M, yb = m[kBurned] / M;
  const auto x = g.mix(yf, yb);
  T = x.T_from_energy(U / M, T);
  p = M * x.R * T / V;
  res.set(p, T, x, yf, yb);
}

// ---- building ----
int PipeNet::add(const PipeSpec& s, double target_dx, int min_cells) {
  Pipe p;
  p.spec = s; p.wall_K = s.wall_K;
  p.n = std::max(min_cells, int(std::lround(s.length_m / target_dx)));
  p.dx = s.length_m / p.n;
  p.first = total_ + 1;  // one ghost cell each side
  total_ = p.first + p.n + 1;
  pipes.push_back(p);
  const size_t n = size_t(total_) + 1;
  for (Vec* v : {&rho_, &mom_, &E_, &rf_, &rb_, &u_, &p_, &T_, &yf_, &yb_, &R_, &g_, &c_, &e_, &cv_, &ef_, &eb_, &Af_, &iV_, &dx_, &iD_, &fric_, &floss_, &heatk_, &Tw_, &dA_, &qw_}) v->resize(n, 0.0);
  for (auto& v : l_) v.resize(n, 0.0);
  for (auto& v : r_) v.resize(n, 0.0);
  for (auto& v : F_) v.resize(n, 0.0);
  const int id = int(pipes.size()) - 1;
  auto dia = [&](double f) { return s.d0_m + (s.d1_m - s.d0_m) * f; };
  for (int i = -1; i <= p.n; i++) {
    const size_t c = size_t(p.first + i);
    const double a = std::clamp(double(i) / p.n, 0.0, 1.0), b = std::clamp(double(i + 1) / p.n, 0.0, 1.0), d = dia(0.5 * (a + b));
    Af_[c] = kPiPipe / 4 * dia(a) * dia(a);
    const double A1 = kPiPipe / 4 * dia(b) * dia(b);
    // frustum volume over length
    const double Am = (Af_[c] + A1 + std::sqrt(Af_[c] * A1)) / 3;
    iV_[c] = 1 / (Am * p.dx); dx_[c] = p.dx; iD_[c] = 1 / d; dA_[c] = A1 - Af_[c];
    fric_[c] = s.friction; floss_[c] = s.loss_K / (2 * s.length_m);
    heatk_[c] = s.heat; Tw_[c] = s.wall_K;
    if (i == p.n) Af_[c] = kPiPipe / 4 * dia(1) * dia(1);
    if (i < 0 || i == p.n) { iV_[c] = 0; dx_[c] = 1; dA_[c] = 0; fric_[c] = floss_[c] = heatk_[c] = 0; }  // ghosts never move
  }
  return id;
}
double PipeNet::area(int pipe, double face) const {
  const Pipe& p = pipes[size_t(pipe)];
  const double d = p.spec.d0_m + (p.spec.d1_m - p.spec.d0_m) * face / p.n;
  return kPiPipe / 4 * d * d;
}
void PipeNet::set_cell(int pipe, int i, double p, double T, double yf, double yb, double u) {
  const size_t c = idx(pipe, i);
  const auto m = gas_.mix(yf, yb);
  const double r = p / (m.R * T);
  rho_[c] = r; mom_[c] = r * u; E_[c] = r * (m.energy(T) + 0.5 * u * u); rf_[c] = r * yf; rb_[c] = r * yb;
  T_[c] = T;
}
void PipeNet::fill(int pipe, double p, double T, double yf, double yb, double u) {
  for (int i = -1; i <= pipes[size_t(pipe)].n; i++) set_cell(pipe, i, p, T, yf, yb, u);
}
void PipeNet::finish() {
  for (size_t k = 0; k < rho_.size(); k++) if (rho_[k] <= 0) {  // padding between pipes
    const auto m = gas_.mix(0, 0);
    rho_[k] = 1; mom_[k] = 0; E_[k] = m.energy(300); T_[k] = 300; iV_[k] = 0; dx_[k] = 1; iD_[k] = 1;
  }
  speed_ = primitives(0, total_ + 1);
  // shares of about equal work: a pipe costs its cells and two ends, and an end takes about as long as nine cells
  double all = 0, part = 0;
  for (const Pipe& q : pipes) all += q.n + 18;
  share_.clear();
  for (size_t k = 0; k < pipes.size(); k++) {
    if (k == 0 || part >= all / 12) { share_.push_back({k, k, 0}); part = 0; }
    share_.back().last = k + 1; part += pipes[k].n + 18;
  }
}
void PipeNet::inject(int pipe, int cell, double kg, double J, double burned) {
  const size_t c = idx(pipe, cell);
  rho_[c] += (kg + burned) * iV_[c]; rf_[c] += kg * iV_[c]; rb_[c] += burned * iV_[c]; E_[c] += J * iV_[c];
}
void PipeNet::set_wall(int pipe, double K) {
  Pipe& p = pipes[size_t(pipe)];
  p.wall_K = K;
  for (int i = 0; i < p.n; i++) Tw_[size_t(p.first + i)] = K;
}
double PipeNet::mass() const { double s = 0; for (auto& p : pipes) for (int i = 0; i < p.n; i++) s += rho_[size_t(p.first + i)] / iV_[size_t(p.first + i)]; return s; }
double PipeNet::energy() const { double s = 0; for (auto& p : pipes) for (int i = 0; i < p.n; i++) s += E_[size_t(p.first + i)] / iV_[size_t(p.first + i)]; return s; }

// ---- stepping ----
#define RESTRICT __restrict
double PipeNet::primitives(int lo, int hi) {
  // Temperature follows energy by one Newton step from its last value: the change in one time step is a few kelvin,
  // so the leftover is far below a tenth of a kelvin and is taken up by the next step. Energy itself stays exact.
  double* RESTRICT rho = rho_.data(); double* RESTRICT mom = mom_.data(); double* RESTRICT E = E_.data();
  double* RESTRICT rf = rf_.data(); double* RESTRICT rb = rb_.data();
  double* RESTRICT u = u_.data(); double* RESTRICT p = p_.data(); double* RESTRICT T = T_.data();
  double* RESTRICT yf = yf_.data(); double* RESTRICT yb = yb_.data(); double* RESTRICT Rm = R_.data(); double* RESTRICT gm = g_.data();
  double* RESTRICT c = c_.data(); double* RESTRICT e = e_.data(); double* RESTRICT cv = cv_.data(); double* RESTRICT ef = ef_.data(); double* RESTRICT eb = eb_.data();
  const double* RESTRICT dx = dx_.data();
  const double(&A)[kLumps][GasModel::kDeg + 1] = gas_.e;
  static_assert(GasModel::kDeg == 6);
  double a0[7], f0[7], b0[7];
  for (int i = 0; i < 7; i++) { a0[i] = A[kAir][i]; f0[i] = A[kFuel][i] - A[kAir][i]; b0[i] = A[kBurned][i] - A[kAir][i]; }
  const double Ra = gas_.R[kAir], Rf = gas_.R[kFuel] - Ra, Rb = gas_.R[kBurned] - Ra;
  double smax = 0;
#pragma GCC ivdep
  for (int i = lo; i < hi; i++) {
    const double ir = 1 / rho[i], uu = mom[i] * ir, y1 = rf[i] * ir, y2 = rb[i] * ir;
    const double en = E[i] * ir - 0.5 * uu * uu, x = T[i] * 1e-3;
    const double pf = f0[0] + x * (f0[1] + x * (f0[2] + x * (f0[3] + x * (f0[4] + x * (f0[5] + x * f0[6])))));
    const double pb = b0[0] + x * (b0[1] + x * (b0[2] + x * (b0[3] + x * (b0[4] + x * (b0[5] + x * b0[6])))));
    const double c1 = a0[1] + y1 * f0[1] + y2 * b0[1], c2 = a0[2] + y1 * f0[2] + y2 * b0[2], c3 = a0[3] + y1 * f0[3] + y2 * b0[3];
    const double c4 = a0[4] + y1 * f0[4] + y2 * b0[4], c5 = a0[5] + y1 * f0[5] + y2 * b0[5], c6 = a0[6] + y1 * f0[6] + y2 * b0[6];
    const double em = a0[0] + y1 * f0[0] + y2 * b0[0] + x * (c1 + x * (c2 + x * (c3 + x * (c4 + x * (c5 + x * c6)))));
    const double cvm = 1e-3 * (c1 + x * (2 * c2 + x * (3 * c3 + x * (4 * c4 + x * (5 * c5 + x * 6 * c6)))));
    double Tn = T[i] + (en - em) / cvm;
    Tn = Tn < 120 ? 120 : Tn; Tn = Tn > 3500 ? 3500 : Tn;
    const double R = Ra + y1 * Rf + y2 * Rb, g = 1 + R / cvm, cc = std::sqrt(g * R * Tn);
    T[i] = Tn; u[i] = uu; yf[i] = y1; yb[i] = y2; Rm[i] = R; gm[i] = g; c[i] = cc; p[i] = rho[i] * R * Tn;
    e[i] = en; cv[i] = cvm; ef[i] = pf; eb[i] = pb;
    const double s = (std::fabs(uu) + cc) / dx[i];
    smax = s > smax ? s : smax;
  }
  return smax;
}

static inline double limited(double a, double b) {  // van Leer
  const double q = a * b;
  return q > 0 ? 2 * q / (a + b) : 0.0;
}

void PipeNet::face_state(int cell, int side, double& r, double& u, double& p, double& yf, double& yb) const {
  const size_t c = size_t(cell);
  const Vec* v = side ? r_ : l_;
  r = v[0][c]; u = v[1][c]; p = v[2][c]; yf = v[3][c]; yb = v[4][c];
}

void PipeNet::step(double dt, Team* team) {
  auto part = [&](int k) { share_[size_t(k)].speed = step_pipes(share_[size_t(k)].first, share_[size_t(k)].last, dt); };
  Team::each(team, int(share_.size()), part);
  speed_ = 0;
  for (const Share& q : share_) speed_ = std::max(speed_, q.speed);
  for (Pipe& q : pipes) for (End& e : q.end) if (e.res && e.area_eff > 0) {
    Reservoir& r = *e.res;
    r.dm += e.got.dm; r.dmf += e.got.dmf; r.dmb += e.got.dmb; r.dH += e.got.dH; r.out += e.got.out; r.jet += e.got.jet; r.push += e.got.push;
  }
}

double PipeNet::step_pipes(size_t first, size_t last, double dt) {
  if (first >= last) return 0;
  const int lo = pipes[first].first, hi = pipes[last - 1].first + pipes[last - 1].n;
  // ghosts: a mirror at closed ends; elsewhere a copy, which makes the end slope zero
  for (size_t k = first; k < last; k++) for (int s = 0; s < 2; s++) {
    const Pipe& q = pipes[k];
    const size_t in = size_t(s ? q.first + q.n - 1 : q.first), gh = size_t(s ? q.first + q.n : q.first - 1);
    for (Vec* v : {&rho_, &p_, &T_, &yf_, &yb_, &R_, &g_, &c_, &e_, &cv_, &ef_, &eb_}) (*v)[gh] = (*v)[in];
    u_[gh] = q.end[s].res && q.end[s].area_eff > 0 ? u_[in] : -u_[in];
  }
  {
    const double* RESTRICT rho = rho_.data(); const double* RESTRICT u = u_.data(); const double* RESTRICT p = p_.data();
    const double* RESTRICT yf = yf_.data(); const double* RESTRICT yb = yb_.data(); const double* RESTRICT c = c_.data();
    const double* RESTRICT dx = dx_.data(); const double* RESTRICT dA = dA_.data(); const double* RESTRICT iV = iV_.data();
    double *RESTRICT l0 = l_[0].data(), *RESTRICT l1 = l_[1].data(), *RESTRICT l2 = l_[2].data(), *RESTRICT l3 = l_[3].data(), *RESTRICT l4 = l_[4].data();
    double *RESTRICT r0 = r_[0].data(), *RESTRICT r1 = r_[1].data(), *RESTRICT r2 = r_[2].data(), *RESTRICT r3 = r_[3].data(), *RESTRICT r4 = r_[4].data();
#pragma GCC ivdep
    for (int i = lo; i < hi; i++) {
      const double d0 = limited(rho[i] - rho[i - 1], rho[i + 1] - rho[i]), d1 = limited(u[i] - u[i - 1], u[i + 1] - u[i]);
      const double d2 = limited(p[i] - p[i - 1], p[i + 1] - p[i]), d3 = limited(yf[i] - yf[i - 1], yf[i + 1] - yf[i]), d4 = limited(yb[i] - yb[i - 1], yb[i + 1] - yb[i]);
      const double h = 0.5 * dt / dx[i], rc2 = rho[i] * c[i] * c[i], ui = u[i];
      const double div = h * d1 + 0.5 * dt * ui * dA[i] * iV[i];  // velocity divergence with the area change
      double q0 = rho[i] - h * ui * d0 - rho[i] * div, q2 = p[i] - h * ui * d2 - rc2 * div;
      const double q1 = ui - h * (ui * d1 + d2 / rho[i]), q3 = yf[i] - h * ui * d3, q4 = yb[i] - h * ui * d4;
      q0 = q0 < 0.2 * rho[i] ? 0.2 * rho[i] : q0; q2 = q2 < 0.2 * p[i] ? 0.2 * p[i] : q2;
      const double m0 = 0.2 * rho[i], m2 = 0.2 * p[i];
      const double a0 = q0 - 0.5 * d0, b0 = q0 + 0.5 * d0, a2 = q2 - 0.5 * d2, b2 = q2 + 0.5 * d2;
      l0[i] = a0 < m0 ? m0 : a0; r0[i] = b0 < m0 ? m0 : b0;
      l1[i] = q1 - 0.5 * d1; r1[i] = q1 + 0.5 * d1;
      l2[i] = a2 < m2 ? m2 : a2; r2[i] = b2 < m2 ? m2 : b2;
      l3[i] = q3 - 0.5 * d3; r3[i] = q3 + 0.5 * d3;
      l4[i] = q4 - 0.5 * d4; r4[i] = q4 + 0.5 * d4;
    }
  }
  {
    // HLLC (Toro, Riemann Solvers and Numerical Methods for Fluid Dynamics, ch. 10) between cell i-1 and cell i
    const double *RESTRICT l0 = l_[0].data(), *RESTRICT l1 = l_[1].data(), *RESTRICT l2 = l_[2].data(), *RESTRICT l3 = l_[3].data(), *RESTRICT l4 = l_[4].data();
    const double *RESTRICT r0 = r_[0].data(), *RESTRICT r1 = r_[1].data(), *RESTRICT r2 = r_[2].data(), *RESTRICT r3 = r_[3].data(), *RESTRICT r4 = r_[4].data();
    const double *RESTRICT T = T_.data(), *RESTRICT R = R_.data(), *RESTRICT g = g_.data(), *RESTRICT e = e_.data(), *RESTRICT cv = cv_.data(), *RESTRICT ef = ef_.data(), *RESTRICT eb = eb_.data(), *RESTRICT yf = yf_.data(), *RESTRICT yb = yb_.data();
    double *RESTRICT F0 = F_[0].data(), *RESTRICT F1 = F_[1].data(), *RESTRICT F2 = F_[2].data(), *RESTRICT F3 = F_[3].data(), *RESTRICT F4 = F_[4].data();
    const double Ra = gas_.R[kAir], Rf = gas_.R[kFuel] - Ra, Rb = gas_.R[kBurned] - Ra;
    (void)R;
#pragma GCC ivdep
    for (int i = lo + 1; i < hi; i++) {
      const double rl = r0[i - 1], ul = r1[i - 1], pl = r2[i - 1], yfl = r3[i - 1], ybl = r4[i - 1];
      const double rr = l0[i], ur = l1[i], pr = l2[i], yfr = l3[i], ybr = l4[i];
      // energy at the face, expanded about the cell it came from
      const double Tl = pl / (rl * (Ra + yfl * Rf + ybl * Rb)), Tr = pr / (rr * (Ra + yfr * Rf + ybr * Rb));
      const double el = e[i - 1] + cv[i - 1] * (Tl - T[i - 1]) + (yfl - yf[i - 1]) * ef[i - 1] + (ybl - yb[i - 1]) * eb[i - 1];
      const double er = e[i] + cv[i] * (Tr - T[i]) + (yfr - yf[i]) * ef[i] + (ybr - yb[i]) * eb[i];
      const double El = rl * (el + 0.5 * ul * ul), Er = rr * (er + 0.5 * ur * ur);
      const double cl = std::sqrt(g[i - 1] * pl / rl), cr = std::sqrt(g[i] * pr / rr);
      const double s1 = ul - cl, s2 = ur - cr, s3 = ul + cl, s4 = ur + cr;
      const double SL = s1 < s2 ? s1 : s2, SR = s3 > s4 ? s3 : s4;
      const double ml = rl * (SL - ul), mr = rr * (SR - ur);
      const double Ss = (pr - pl + ul * ml - ur * mr) / (ml - mr);
      const bool left = Ss >= 0;
      const double rk = left ? rl : rr, uk = left ? ul : ur, pk = left ? pl : pr, Ek = left ? El : Er, Sk = left ? SL : SR, y1 = left ? yfl : yfr, y2 = left ? ybl : ybr;
      const double fac = rk * (Sk - uk) / (Sk - Ss);
      const double inside = left ? (SL < 0 ? 1.0 : 0.0) : (SR > 0 ? 1.0 : 0.0), w = inside * Sk;
      const double f0 = rk * uk, f1 = rk * uk * uk + pk, f2 = uk * (Ek + pk);
      const double g0 = f0 + w * (fac - rk);
      F0[i] = g0;
      F1[i] = f1 + w * (fac * Ss - rk * uk);
      F2[i] = f2 + w * (fac * (Ek / rk + (Ss - uk) * (Ss + pk / (rk * (Sk - uk)))) - Ek);
      F3[i] = g0 * y1; F4[i] = g0 * y2;
    }
  }
  for (size_t k = first; k < last; k++) for (int s = 0; s < 2; s++) end_flux(pipes[k], s, dt);
  {
    double* RESTRICT rho = rho_.data(); double* RESTRICT mom = mom_.data(); double* RESTRICT E = E_.data(); double* RESTRICT rf = rf_.data(); double* RESTRICT rb = rb_.data();
    const double *RESTRICT F0 = F_[0].data(), *RESTRICT F1 = F_[1].data(), *RESTRICT F2 = F_[2].data(), *RESTRICT F3 = F_[3].data(), *RESTRICT F4 = F_[4].data();
    const double *RESTRICT Af = Af_.data(), *RESTRICT iV = iV_.data(), *RESTRICT dA = dA_.data(), *RESTRICT iD = iD_.data(), *RESTRICT fr = fric_.data(), *RESTRICT fl = floss_.data(), *RESTRICT hk = heatk_.data(), *RESTRICT Tw = Tw_.data();
    const double *RESTRICT p = p_.data(), *RESTRICT u = u_.data(), *RESTRICT T = T_.data(), *RESTRICT cv = cv_.data(), *RESTRICT R = R_.data();
    const double *RESTRICT l2 = l_[2].data(), *RESTRICT r2 = r_[2].data();
    double* RESTRICT qw = qw_.data();
#pragma GCC ivdep
    for (int i = lo; i < hi; i++) {
      const double k = dt * iV[i], a = Af[i], b = Af[i + 1];
      // wall friction: Blasius, f = 0.0791 Re^-1/4 (Fanning); heat by the Colburn analogy, h = f/2 rho u cp Pr^-2/3
      const double au = std::fabs(u[i]) + 1e-3, th = T[i] * (1 / 273.15);
      const double mu = 1.716e-5 * th * std::sqrt(th) * 383.55 / (T[i] + 110.4);
      const double f = fr[i] * 0.0791 * std::sqrt(std::sqrt(mu * iD[i] / (rho[i] * au)));
      const double drag = dt * au * (2 * f * iD[i] + fl[i]);  // relative momentum loss
      const double q = hk[i] * 0.5 * f * rho[i] * au * (cv[i] + R[i]) * 1.26 * 4 * iD[i] * (Tw[i] - T[i]);  // W/m3
      qw[i] = q;
      rho[i] += k * (a * F0[i] - b * F0[i + 1]);
      const double pm = 0.5 * (l2[i] + r2[i]);  // pressure at the half step, as the fluxes use
      (void)p;
      mom[i] = (mom[i] + k * (a * F1[i] - b * F1[i + 1] + pm * dA[i])) / (1 + drag);
      E[i] += k * (a * F2[i] - b * F2[i + 1]) + dt * q;
      rf[i] += k * (a * F3[i] - b * F3[i + 1]);
      rb[i] += k * (a * F4[i] - b * F4[i + 1]);
    }
  }
  for (size_t k = first; k < last; k++) { Pipe& q = pipes[k]; double w = 0; for (int i = 0; i < q.n; i++) w += qw_[size_t(q.first + i)] / iV_[size_t(q.first + i)]; q.heat_W = w; }
  return primitives(lo, hi);
}

// The state at the end face is joined to the last cell by an isentropic wave: u + 2 c / (g - 1) keeps its value. With
// s = (u_cell - u_face) / c, both pressure and density are powers of 1 + (g - 1) s / 2; these are their series.
// They are within 1% for -0.9 < s < 0.6, which covers everything from sonic outflow to a closing valve.
static inline double wave_p(double g, double s) { return std::max(1 + g * s * (1 + (g + 1) * s * (0.25 + s * (1.0 / 12 + (3 - g) / 96 * s))), 0.02); }
static inline double wave_r(double g, double s) { return std::max(1 + s * (1 + (3 - g) * s * (0.25 + (2 - g) / 12 * s)), 0.05); }

// Root of a rising function between lo and hi. Starts from the last step's root and slope, which are nearly right, so two
// or three evaluations are usual; falls back to false position with bisection.
template <class F> static inline double rising_root(F&& f, double lo, double hi, double x, double& slope, double tol) {
  if (x > lo && x < hi && slope > 0) {
    double f0 = f(x);
    for (int i = 0; i < 5; i++) {
      if (f0 < 0) lo = x; else hi = x;
      double nx = x - f0 / slope;
      // The slope of the last step may be far too steep now, which would make a wrong start look like the answer. So the
      // first correction is never trusted: it moves at least far enough to measure the slope again.
      if (i == 0 && std::fabs(nx - x) < 1e-4) nx = x + (f0 < 0 ? 1e-4 : -1e-4);
      if (!(nx > lo && nx < hi)) break;
      if (std::fabs(nx - x) < tol) return nx;
      const double f1 = f(nx), k = (f1 - f0) / (nx - x);
      if (k > 0) slope = k;
      x = nx; f0 = f1;
    }
  }
  double fl = f(lo), fh = f(hi);
  x = 0.5 * (lo + hi);
  for (int i = 0; i < 40; i++) {
    const double v = f(x);
    if (v < 0) { lo = x; fl = v; } else { hi = x; fh = v; }
    double nx = fh > fl ? lo - fl * (hi - lo) / (fh - fl) : 0.5 * (lo + hi);
    if (i % 3 == 2) nx = 0.5 * (lo + hi);
    const bool done = std::fabs(nx - x) < tol || hi - lo < tol;
    x = nx;
    if (done) break;
  }
  if (hi > lo && fh > fl) slope = (fh - fl) / (hi - lo);
  return x;
}

// The flow through the face is what the orifice passes. Going out, the face speed is searched only up to the speed of
// sound: beyond it the flow per area falls again and the search would find a false answer.
void PipeNet::end_flux(Pipe& q, int side, double dt) {
  const int cell = side ? q.first + q.n - 1 : q.first;
  const size_t face = size_t(side ? cell + 1 : cell), ci = size_t(cell);
  const double sgn = side ? 1 : -1, A = Af_[face];
  double r, u, p, yf, yb;
  face_state(cell, side, r, u, p, yf, yb);
  const double un = u * sgn, g = g_[ci], c = std::sqrt(g * p / r);
  End& e = q.end[side];
  const double p_wall = p * wave_p(g, un / c);
  auto put = [&](double mdotA, double pf, double uf, double H, double y1, double y2) {  // per area, outward
    F_[0][face] = mdotA * sgn; F_[1][face] = pf + mdotA * uf; F_[2][face] = H * sgn; F_[3][face] = mdotA * y1 * sgn; F_[4][face] = mdotA * y2 * sgn;
  };
  e.mdot = 0; e.got = Got();
  if (!e.res || e.area_eff <= 0) { put(0, p_wall, 0, 0, 0, 0); return; }
  Reservoir& res = *e.res;
  const double sr = std::min(e.area_eff / A, 1.0), pr = res.p + e.ram;
  e.thrust = 0;
  if (p_wall > pr) {  // out of the pipe
    const NozzleGamma ng = nozzle_gamma(g);
    // sonic face: u = c_face, so 1 + (g - 1) s / 2 = m - s with m = un / c
    const double m = un / c, us = m >= 1 ? un : c * (m - (m - 1) * 2 / (g + 1));
    const double lo = 0, hi = us;
    double pf = 0, rf = 0, G = 0;
    auto eval = [&](double uf) {
      const double s = m - uf / c;
      pf = p * wave_p(g, s); rf = r * wave_r(g, s); G = rf * uf;
      const double M2 = uf * uf * rf / (g * pf), p0 = pf * (1 + 0.5 * g * M2 * (1 + 0.25 * M2)), a02 = pf / rf * (1 + 0.5 * (g - 1) * M2);  // R T0
      return G - sr * p0 / std::sqrt(a02) * nozzle_psi(pr / p0, ng);
    };
    double uf;
    if (sr >= 1) {  // a full opening: the face is at the outside pressure, unless it is sonic first
      double s = m - us / c;
      if (p * wave_p(g, s) >= pr) uf = us;
      else {
        s = (pr / p - 1) / g;
        for (int i = 0; i < 4; i++) { const double d = (p * wave_p(g, s) - pr) / (p * g * (1 + 0.5 * (g + 1) * s)); s -= d; if (std::fabs(d) < 1e-8) break; }
        uf = std::clamp(un - s * c, 0.0, us);
      }
    } else if (eval(hi) <= 0) uf = hi;  // sonic at the face
    else uf = c * rising_root([&](double x) { return eval(x * c); }, lo / c, hi / c, e.last_s, e.slope, 1e-7);
    e.last_s = sr >= 1 ? 0 : uf / c;
    eval(uf);
    const double Rg = R_[ci] + (yf - yf_[ci]) * (gas_.R[kFuel] - gas_.R[kAir]) + (yb - yb_[ci]) * (gas_.R[kBurned] - gas_.R[kAir]);
    const double Tf = pf / (rf * Rg), en = e_[ci] + cv_[ci] * (Tf - T_[ci]) + (yf - yf_[ci]) * ef_[ci] + (yb - yb_[ci]) * eb_[ci];
    const double H = G * (en + pf / rf + 0.5 * uf * uf);
    put(G, pf, uf, H, yf, yb);
    const double k = A * dt;
    e.got.dm = G * k; e.got.dmf = G * yf * k; e.got.dmb = G * yb * k; e.got.dH = H * k;
    if (G > 0) {  // speed through the orifice, for the jet energy: continuity at the downstream pressure, at most sonic
      const double v = std::min(G / sr * Rg * Tf / std::max(res.p, 0.53 * pf), c);
      e.got.jet = 0.5 * G * k * v * v;
      e.got.push = G * k * uf;
    }
    e.mdot = G * A;
  } else {  // into the pipe
    const NozzleGamma ng = nozzle_gamma(res.gamma);
    const double G0 = sr * e.cd_in * pr / std::sqrt(res.R * res.T), cp = res.gamma / (res.gamma - 1) * res.R;
    // searched in s, from the closed end to where the face would be at reservoir pressure (the series lies above 1 + g s)
    const double lo = un / c, hi = std::max((pr / p - 1) / g, lo);
    double G = 0, uf = 0, rf = 0, pf = 0;
    auto eval = [&](double s) {  // rises with s
      uf = s * c - un;  // inward speed
      pf = p * wave_p(g, s);
      const double Tf = std::max(res.T - 0.5 * uf * uf / cp, 0.4 * res.T);
      rf = pf / (res.R * Tf);
      G = G0 * nozzle_psi(pf / pr, ng);
      return rf * uf - G;
    };
    const double s = hi > lo ? rising_root(eval, lo, hi, e.last_s, e.slope, 1e-8) : lo;
    eval(s);
    e.last_s = s;
    e.thrust = G * uf;
    const double H = G * res.h;
    put(-G, pf, -uf, -H, res.yf, res.yb);
    const double k = A * dt;
    e.got.dm = -G * k; e.got.dmf = -G * res.yf * k; e.got.dmb = -G * res.yb * k; e.got.dH = -H * k; e.got.out = G * k;
    e.mdot = -G * A;
  }
}
}  // namespace rl
