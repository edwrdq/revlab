#include "pipes.hpp"
#include <algorithm>
#include <cmath>
#include <type_traits>
#include "simd.hpp"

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

template <class Real> static inline Real limited(Real a, Real b) {  // van Leer
  const Real q = a * b;
  return q > 0 ? 2 * q / (a + b) : Real(0);
}

// ---- building ----
template <class Real> void Cells<Real>::resize(size_t n) {
  for (Vec* v : {&rho, &mom, &E, &rf, &rb, &u, &p, &T, &yf, &yb, &R, &g, &c, &e, &cv, &ef, &eb, &Af, &iV, &V, &dx, &iD, &fric, &floss, &heatk, &Tw, &dA, &qw, &uo, &y1, &y2}) v->resize(n, Real(0));
  for (int k = 0; k < 5; k++) { l[k].resize(n, Real(0)); r[k].resize(n, Real(0)); F[k].resize(n, Real(0)); }
}
int PipeNet::add(const PipeSpec& s, double target_dx, int min_cells) {
  Pipe p;
  p.spec = s; p.wall_K = s.wall_K;
  p.n = std::max(min_cells, single_ ? int(s.length_m / target_dx) : int(std::lround(s.length_m / target_dx)));  // live: never shorter than asked
  p.dx = s.length_m / p.n;
  p.first = total_ + 1;  // one ghost cell each side
  total_ = p.first + p.n + 1;
  pipes.push_back(p);
  auto dia = [&](double f) { return s.d0_m + (s.d1_m - s.d0_m) * f; };
  with([&](auto& q) {
    using Real = typename std::decay_t<decltype(q.rho)>::value_type;
    q.resize(size_t(total_) + 1);
    for (int i = -1; i <= p.n; i++) {
      const size_t c = size_t(p.first + i);
      const double a = std::clamp(double(i) / p.n, 0.0, 1.0), b = std::clamp(double(i + 1) / p.n, 0.0, 1.0), d = dia(0.5 * (a + b));
      const double A0 = kPiPipe / 4 * dia(a) * dia(a), A1 = kPiPipe / 4 * dia(b) * dia(b);
      // frustum volume over length
      const double Am = (A0 + A1 + std::sqrt(A0 * A1)) / 3;
      const bool ghost = i < 0 || i == p.n;  // ghosts never move
      q.Af[c] = Real(i == p.n ? kPiPipe / 4 * dia(1) * dia(1) : A0);
      q.iV[c] = Real(ghost ? 0 : 1 / (Am * p.dx)); q.V[c] = Real(ghost ? 0 : Am * p.dx); q.dx[c] = Real(ghost ? 1 : p.dx); q.iD[c] = Real(1 / d); q.dA[c] = Real(ghost ? 0 : A1 - A0);
      q.fric[c] = Real(ghost ? 0 : s.friction); q.floss[c] = Real(ghost ? 0 : s.loss_K / (2 * s.length_m));
      q.heatk[c] = Real(ghost ? 0 : s.heat); q.Tw[c] = Real(s.wall_K);
    }
  });
  return int(pipes.size()) - 1;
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
  with([&](auto& q) {
    using Real = typename std::decay_t<decltype(q.rho)>::value_type;
    q.rho[c] = Real(r); q.mom[c] = Real(r * u); q.E[c] = Real(r * (m.energy(T) + 0.5 * u * u)); q.rf[c] = Real(r * yf); q.rb[c] = Real(r * yb); q.T[c] = Real(T);
  });
}
void PipeNet::fill(int pipe, double p, double T, double yf, double yb, double u) {
  for (int i = -1; i <= pipes[size_t(pipe)].n; i++) set_cell(pipe, i, p, T, yf, yb, u);
}
void PipeNet::finish(std::vector<size_t> cuts) {
  with([&](auto& q) {
    using Real = typename std::decay_t<decltype(q.rho)>::value_type;
    for (size_t k = 0; k < q.rho.size(); k++) if (q.rho[k] <= 0) {  // padding between pipes
      const auto m = gas_.mix(0, 0);
      q.rho[k] = 1; q.mom[k] = 0; q.E[k] = Real(m.energy(300)); q.T[k] = 300; q.iV[k] = 0; q.dx[k] = 1; q.iD[k] = 1;
    }
    speed_ = double(q.primitives(gas_, 0, total_ + 1));
    ghosts(q, 0, pipes.size());
  });
  cuts.insert(cuts.begin(), 0); cuts.push_back(pipes.size());
  share_.clear(); common_.clear();
  for (size_t k = 0; k < pipes.size(); k++) for (int s = 0; s < 2; s++) if (!pipes[k].end[s].own) common_.push_back({int(k), s});
  for (size_t k = 0; k + 1 < cuts.size(); k++) if (cuts[k + 1] > cuts[k]) {
    Share q{cuts[k], cuts[k + 1], 0, {}, {}, {}, {}};
    for (auto* v : {&q.shut, &q.open, &q.part, &q.in}) v->reserve(2 * (q.last - q.first));
    share_.push_back(std::move(q));
  }
}
void PipeNet::inject(int pipe, int cell, double kg, double J, double burned) {
  const size_t c = idx(pipe, cell);
  with([&](auto& q) {
    using Real = typename std::decay_t<decltype(q.rho)>::value_type;
    const double iV = double(q.iV[c]);
    q.rho[c] += Real((kg + burned) * iV); q.rf[c] += Real(kg * iV); q.rb[c] += Real(burned * iV); q.E[c] += Real(J * iV);
  });
}
void PipeNet::set_wall(int pipe, double K) {
  Pipe& p = pipes[size_t(pipe)];
  p.wall_K = K;
  with([&](auto& q) { using Real = typename std::decay_t<decltype(q.rho)>::value_type; for (int i = 0; i < p.n; i++) q.Tw[size_t(p.first + i)] = Real(K); });
}
double PipeNet::mass() const { double s = 0; with([&](auto& q) { for (auto& p : pipes) for (int i = 0; i < p.n; i++) s += double(q.rho[size_t(p.first + i)]) / double(q.iV[size_t(p.first + i)]); }); return s; }
double PipeNet::energy() const { double s = 0; with([&](auto& q) { for (auto& p : pipes) for (int i = 0; i < p.n; i++) s += double(q.E[size_t(p.first + i)]) / double(q.iV[size_t(p.first + i)]); }); return s; }

void PipeNet::take_state(const PipeNet& o) {
  o.with([&](const auto& a) { with([&](auto& b) {
    using Real = typename std::decay_t<decltype(b.rho)>::value_type;
    for (size_t k = 0; k < pipes.size(); k++) {
      Pipe& q = pipes[k]; const Pipe& w = o.pipes[k];
      for (int i = 0; i < q.n; i++) {
        const double x0 = double(i) / q.n * w.n, x1 = double(i + 1) / q.n * w.n;  // in cells of the other grid
        double s[5] = {}, V = 0, T = 0, wall[3] = {};  // wall: what the friction of sound remembers of the speed
        for (int j = int(x0); j < w.n && j < x1; j++) {
          const size_t c = size_t(w.first + j);
          const double lo = std::max(x0, double(j)), up = std::min(x1, j + 1.0), part = (up - lo) / double(a.iV[c]);
          if (part <= 0) continue;
          // each old cell holds a straight slope, so that waves keep their shape
          const double off = 0.5 * (lo + up) - j - 0.5;
          auto at = [&](const auto& v) {
            const double m = double(v[c]);
            if (j == 0 || j == w.n - 1) return m + off * limited(j ? m - double(v[c - 1]) : double(v[c + 1]) - m, j ? m - double(v[c - 1]) : double(v[c + 1]) - m);
            return m + off * limited(m - double(v[c - 1]), double(v[c + 1]) - m);
          };
          s[0] += part * at(a.rho); s[1] += part * at(a.mom); s[2] += part * at(a.E); s[3] += part * at(a.rf); s[4] += part * at(a.rb); T += part * at(a.T); V += part;
          if (single_ && o.single_) { wall[0] += part * at(a.uo); wall[1] += part * at(a.y1); wall[2] += part * at(a.y2); }
        }
        const size_t c = size_t(q.first + i);
        b.rho[c] = Real(s[0] / V); b.mom[c] = Real(s[1] / V); b.E[c] = Real(s[2] / V); b.rf[c] = Real(s[3] / V); b.rb[c] = Real(s[4] / V); b.T[c] = Real(T / V);
        if (single_ && o.single_) { b.uo[c] = Real(wall[0] / V); b.y1[c] = Real(wall[1] / V); b.y2[c] = Real(wall[2] / V); }
      }
      for (int e = 0; e < 2; e++) { End& x = q.end[e]; const End& y = w.end[e]; x.area_eff = y.area_eff; x.last_s = y.last_s; x.slope = 0; x.mdot = y.mdot; x.vdot = y.vdot; x.ram = y.ram; x.thrust = y.thrust; x.zp = y.zp; x.zu = y.zu; x.z_dt = y.z_dt; x.z_new = q.n != w.n; }
      set_wall(int(k), w.wall_K);
    }
    speed_ = double(b.primitives(gas_, 0, total_ + 1));
    ghosts(b, 0, pipes.size());
  }); });
}

// ---- stepping ----
#define RESTRICT __restrict
template <class Real> Real Cells<Real>::primitives(const GasModel& gas, int lo, int hi) {
  // Temperature follows energy by one Newton step from its last value: the change in one time step is a few kelvin,
  // so the leftover is far below a tenth of a kelvin and is taken up by the next step. Energy itself stays exact.
  const Real* RESTRICT qr = rho.data(); const Real* RESTRICT qm = mom.data(); const Real* RESTRICT qE = E.data();
  const Real* RESTRICT qf = rf.data(); const Real* RESTRICT qb = rb.data();
  Real* RESTRICT wu = u.data(); Real* RESTRICT wp = p.data(); Real* RESTRICT wT = T.data();
  Real* RESTRICT wyf = yf.data(); Real* RESTRICT wyb = yb.data(); Real* RESTRICT wR = R.data(); Real* RESTRICT wg = g.data();
  Real* RESTRICT wc = c.data(); Real* RESTRICT we = e.data(); Real* RESTRICT wcv = cv.data(); Real* RESTRICT wef = ef.data(); Real* RESTRICT web = eb.data();
  const Real* RESTRICT qdx = dx.data();
  const double(&A)[kLumps][GasModel::kDeg + 1] = gas.e;
  static_assert(GasModel::kDeg == 6);
  Real a0[7], f0[7], b0[7];
  for (int i = 0; i < 7; i++) { a0[i] = Real(A[kAir][i]); f0[i] = Real(A[kFuel][i] - A[kAir][i]); b0[i] = Real(A[kBurned][i] - A[kAir][i]); }
  const Real Ra = Real(gas.R[kAir]), Rf = Real(gas.R[kFuel] - gas.R[kAir]), Rb = Real(gas.R[kBurned] - gas.R[kAir]);
  Real smax = 0;
#pragma GCC ivdep
  for (int i = lo; i < hi; i++) {
    const Real ir = 1 / qr[i], uu = qm[i] * ir, y1 = qf[i] * ir, y2 = qb[i] * ir;
    const Real en = qE[i] * ir - Real(0.5) * uu * uu, x = wT[i] * Real(1e-3);
    const Real pf = f0[0] + x * (f0[1] + x * (f0[2] + x * (f0[3] + x * (f0[4] + x * (f0[5] + x * f0[6])))));
    const Real pb = b0[0] + x * (b0[1] + x * (b0[2] + x * (b0[3] + x * (b0[4] + x * (b0[5] + x * b0[6])))));
    const Real c1 = a0[1] + y1 * f0[1] + y2 * b0[1], c2 = a0[2] + y1 * f0[2] + y2 * b0[2], c3 = a0[3] + y1 * f0[3] + y2 * b0[3];
    const Real c4 = a0[4] + y1 * f0[4] + y2 * b0[4], c5 = a0[5] + y1 * f0[5] + y2 * b0[5], c6 = a0[6] + y1 * f0[6] + y2 * b0[6];
    const Real em = a0[0] + y1 * f0[0] + y2 * b0[0] + x * (c1 + x * (c2 + x * (c3 + x * (c4 + x * (c5 + x * c6)))));
    const Real cvm = Real(1e-3) * (c1 + x * (2 * c2 + x * (3 * c3 + x * (4 * c4 + x * (5 * c5 + x * 6 * c6)))));
    Real Tn = wT[i] + (en - em) / cvm;
    Tn = Tn < 120 ? 120 : Tn; Tn = Tn > 3500 ? 3500 : Tn;
    const Real Rm = Ra + y1 * Rf + y2 * Rb, gm = 1 + Rm / cvm, cc = std::sqrt(gm * Rm * Tn);
    wT[i] = Tn; wu[i] = uu; wyf[i] = y1; wyb[i] = y2; wR[i] = Rm; wg[i] = gm; wc[i] = cc; wp[i] = qr[i] * Rm * Tn;
    we[i] = en; wcv[i] = cvm; wef[i] = pf; web[i] = pb;
    const Real s = (std::fabs(uu) + cc) / qdx[i];
    smax = s > smax ? s : smax;
  }
  return smax;
}

template <class Real> void Cells<Real>::faces(int lo, int hi, Real dt) {
  const Real *RESTRICT qr = rho.data(), *RESTRICT qu = u.data(), *RESTRICT qp = p.data(), *RESTRICT qyf = yf.data(), *RESTRICT qyb = yb.data(), *RESTRICT qc = c.data();
  const Real *RESTRICT qdx = dx.data(), *RESTRICT qdA = dA.data(), *RESTRICT qiV = iV.data();
  Real *RESTRICT l0 = l[0].data(), *RESTRICT l1 = l[1].data(), *RESTRICT l2 = l[2].data(), *RESTRICT l3 = l[3].data(), *RESTRICT l4 = l[4].data();
  Real *RESTRICT r0 = r[0].data(), *RESTRICT r1 = r[1].data(), *RESTRICT r2 = r[2].data(), *RESTRICT r3 = r[3].data(), *RESTRICT r4 = r[4].data();
  const Real H = Real(0.5), F = Real(0.2);
#pragma GCC ivdep
  for (int i = lo; i < hi; i++) {
    const Real d0 = limited(qr[i] - qr[i - 1], qr[i + 1] - qr[i]), d1 = limited(qu[i] - qu[i - 1], qu[i + 1] - qu[i]);
    const Real d2 = limited(qp[i] - qp[i - 1], qp[i + 1] - qp[i]), d3 = limited(qyf[i] - qyf[i - 1], qyf[i + 1] - qyf[i]), d4 = limited(qyb[i] - qyb[i - 1], qyb[i + 1] - qyb[i]);
    const Real h = H * dt / qdx[i], rc2 = qr[i] * qc[i] * qc[i], ui = qu[i];
    const Real div = h * d1 + H * dt * ui * qdA[i] * qiV[i];  // velocity divergence with the area change
    const Real q0 = qr[i] - h * ui * d0 - qr[i] * div, q2 = qp[i] - h * ui * d2 - rc2 * div;
    const Real q1 = ui - h * (ui * d1 + d2 / qr[i]), q3 = qyf[i] - h * ui * d3, q4 = qyb[i] - h * ui * d4;
    const Real m0 = F * qr[i], m2 = F * qp[i];
    const Real c0 = q0 < m0 ? m0 : q0, c2 = q2 < m2 ? m2 : q2;
    const Real a0 = c0 - H * d0, b0 = c0 + H * d0, a2 = c2 - H * d2, b2 = c2 + H * d2;
    l0[i] = a0 < m0 ? m0 : a0; r0[i] = b0 < m0 ? m0 : b0;
    l1[i] = q1 - H * d1; r1[i] = q1 + H * d1;
    l2[i] = a2 < m2 ? m2 : a2; r2[i] = b2 < m2 ? m2 : b2;
    l3[i] = q3 - H * d3; r3[i] = q3 + H * d3;
    l4[i] = q4 - H * d4; r4[i] = q4 + H * d4;
  }
}

template <class Real> void Cells<Real>::fluxes(const GasModel& gas, int lo, int hi) {
  // HLLC (Toro, Riemann Solvers and Numerical Methods for Fluid Dynamics, ch. 10) between cell i-1 and cell i
  const Real *RESTRICT l0 = l[0].data(), *RESTRICT l1 = l[1].data(), *RESTRICT l2 = l[2].data(), *RESTRICT l3 = l[3].data(), *RESTRICT l4 = l[4].data();
  const Real *RESTRICT r0 = r[0].data(), *RESTRICT r1 = r[1].data(), *RESTRICT r2 = r[2].data(), *RESTRICT r3 = r[3].data(), *RESTRICT r4 = r[4].data();
  const Real *RESTRICT qT = T.data(), *RESTRICT qg = g.data(), *RESTRICT qe = e.data(), *RESTRICT qcv = cv.data(), *RESTRICT qef = ef.data(), *RESTRICT qeb = eb.data(), *RESTRICT qyf = yf.data(), *RESTRICT qyb = yb.data();
  Real *RESTRICT F0 = F[0].data(), *RESTRICT F1 = F[1].data(), *RESTRICT F2 = F[2].data(), *RESTRICT F3 = F[3].data(), *RESTRICT F4 = F[4].data();
  const Real Ra = Real(gas.R[kAir]), Rf = Real(gas.R[kFuel] - gas.R[kAir]), Rb = Real(gas.R[kBurned] - gas.R[kAir]), H = Real(0.5);
#pragma GCC ivdep
  for (int i = lo; i < hi; i++) {
    const Real rl = r0[i - 1], ul = r1[i - 1], pl = r2[i - 1], yfl = r3[i - 1], ybl = r4[i - 1];
    const Real rr = l0[i], ur = l1[i], pr = l2[i], yfr = l3[i], ybr = l4[i];
    // energy at the face, expanded about the cell it came from
    const Real Tl = pl / (rl * (Ra + yfl * Rf + ybl * Rb)), Tr = pr / (rr * (Ra + yfr * Rf + ybr * Rb));
    const Real el = qe[i - 1] + qcv[i - 1] * (Tl - qT[i - 1]) + (yfl - qyf[i - 1]) * qef[i - 1] + (ybl - qyb[i - 1]) * qeb[i - 1];
    const Real er = qe[i] + qcv[i] * (Tr - qT[i]) + (yfr - qyf[i]) * qef[i] + (ybr - qyb[i]) * qeb[i];
    const Real El = rl * (el + H * ul * ul), Er = rr * (er + H * ur * ur);
    const Real cl = std::sqrt(qg[i - 1] * pl / rl), cr = std::sqrt(qg[i] * pr / rr);
    const Real s1 = ul - cl, s2 = ur - cr, s3 = ul + cl, s4 = ur + cr;
    const Real SL = s1 < s2 ? s1 : s2, SR = s3 > s4 ? s3 : s4;
    const Real ml = rl * (SL - ul), mr = rr * (SR - ur);
    const Real Ss = (pr - pl + ul * ml - ur * mr) / (ml - mr);
    const bool left = Ss >= 0;
    const Real rk = left ? rl : rr, uk = left ? ul : ur, pk = left ? pl : pr, Ek = left ? El : Er, Sk = left ? SL : SR, y1 = left ? yfl : yfr, y2 = left ? ybl : ybr;
    const Real fac = rk * (Sk - uk) / (Sk - Ss);
    const Real inside = left ? (SL < 0 ? Real(1) : Real(0)) : (SR > 0 ? Real(1) : Real(0)), w = inside * Sk;
    const Real f0 = rk * uk, f1 = rk * uk * uk + pk, f2 = uk * (Ek + pk);
    const Real g0 = f0 + w * (fac - rk);
    F0[i] = g0;
    F1[i] = f1 + w * (fac * Ss - rk * uk);
    F2[i] = f2 + w * (fac * (Ek / rk + (Ss - uk) * (Ss + pk / (rk * (Sk - uk)))) - Ek);
    F3[i] = g0 * y1; F4[i] = g0 * y2;
  }
}

// Only the live engine carries the sound losses: Solve is calibrated without them.
template <class Real> static constexpr bool kWallLoss = std::is_same_v<Real, float>;

template <class Real> void Cells<Real>::update(int lo, int hi, Real dt) {
  Real* RESTRICT qr = rho.data(); Real* RESTRICT qm = mom.data(); Real* RESTRICT qE = E.data(); Real* RESTRICT qf = rf.data(); Real* RESTRICT qb = rb.data();
  const Real *RESTRICT F0 = F[0].data(), *RESTRICT F1 = F[1].data(), *RESTRICT F2 = F[2].data(), *RESTRICT F3 = F[3].data(), *RESTRICT F4 = F[4].data();
  const Real *RESTRICT A = Af.data(), *RESTRICT qiV = iV.data(), *RESTRICT qdA = dA.data(), *RESTRICT qiD = iD.data(), *RESTRICT fr = fric.data(), *RESTRICT fl = floss.data(), *RESTRICT hk = heatk.data(), *RESTRICT qTw = Tw.data();
  const Real *RESTRICT qu = u.data(), *RESTRICT qT = T.data(), *RESTRICT qcv = cv.data(), *RESTRICT qR = R.data();
  const Real *RESTRICT l2 = l[2].data(), *RESTRICT r2 = r[2].data();
  Real* RESTRICT w = qw.data();
  Real *RESTRICT qo = uo.data(), *RESTRICT w1 = y1.data(), *RESTRICT w2 = y2.data();
  const Real k1 = std::exp(-dt * Real(377)), k2 = std::exp(-dt * Real(18850));
#pragma GCC ivdep
  for (int i = lo; i < hi; i++) {
    const Real k = dt * qiV[i], a = A[i], b = A[i + 1];
    // wall friction: Blasius, f = 0.0791 Re^-1/4 (Fanning); heat by the Colburn analogy, h = f/2 rho u cp Pr^-2/3
    const Real au = std::fabs(qu[i]) + Real(1e-3), th = qT[i] * Real(1 / 273.15);
    const Real mu = Real(1.716e-5) * th * std::sqrt(th) * Real(383.55) / (qT[i] + Real(110.4));
    const Real f = fr[i] * Real(0.0791) * std::sqrt(std::sqrt(mu * qiD[i] / (qr[i] * au)));
    const Real drag = dt * au * (2 * f * qiD[i] + fl[i]);  // relative momentum loss
    Real fast = 0;
    if constexpr (kWallLoss<Real>) {
      // Sound also loses energy in the thin layer at the wall that can't follow it: Kirchhoff, alpha = sqrt(omega nu / 2)
      // (1 + (g - 1) / sqrt(Pr)) / (r c) (Morse and Ingard, Theoretical Acoustics, ch. 9). The square root of the frequency is made of two high
      // passes at 60 Hz and 3 kHz, within 22% from 40 to 4000 Hz. Friction and heat are taken together, as a force.
      const Real du = qu[i] - qo[i], s1 = k1 * (w1[i] + du), s2 = k2 * (w2[i] + du);
      qo[i] = qu[i]; w1[i] = s1; w2[i] = s2;
      fast = dt * Real(4.186) * std::sqrt(mu / qr[i]) * qiD[i] * (Real(40.12) * s1 + Real(228.3) * s2) * qr[i];
    }
    const Real q = hk[i] * Real(0.5) * f * qr[i] * au * (qcv[i] + qR[i]) * Real(1.26) * 4 * qiD[i] * (qTw[i] - qT[i]);  // W/m3
    w[i] = q;
    qr[i] += k * (a * F0[i] - b * F0[i + 1]);
    const Real pm = Real(0.5) * (l2[i] + r2[i]);  // pressure at the half step, as the fluxes use
    qm[i] = (qm[i] + k * (a * F1[i] - b * F1[i + 1] + pm * qdA[i]) - fast) / (1 + drag);
    qE[i] += k * (a * F2[i] - b * F2[i + 1]) + dt * q;
    qf[i] += k * (a * F3[i] - b * F3[i + 1]);
    qb[i] += k * (a * F4[i] - b * F4[i + 1]);
  }
}

template <class Real> double Cells<Real>::wall_heat(int lo, int hi) const {
  const Real *RESTRICT w = qw.data(), *RESTRICT v = V.data();
  Real s = 0;
  for (int i = lo; i < hi; i++) s += w[i] * v[i];
  return double(s);
}

static inline void hand_over(PipeNet::End& e) {
  Reservoir& r = *e.res;
  r.dm += e.got.dm; r.dmf += e.got.dmf; r.dmb += e.got.dmb; r.dH += e.got.dH; r.out += e.got.out; r.jet += e.got.jet; r.push += e.got.push;
}
// Copies of the end cells, for the slopes. Written as soon as they are known: a wide read right after a narrow write to
// the same place makes the processor wait, and there are hundreds of them.
template <class Real> void PipeNet::ghosts(Cells<Real>& c, size_t first, size_t last) {
  for (size_t k = first; k < last; k++) for (int s = 0; s < 2; s++) {
    const Pipe& w = pipes[k];
    const size_t in = size_t(s ? w.first + w.n - 1 : w.first), gh = size_t(s ? w.first + w.n : w.first - 1);
    for (auto* v : {&c.rho, &c.p, &c.yf, &c.yb}) (*v)[gh] = (*v)[in];
  }
}
template <class Real> void PipeNet::step_cells(Cells<Real>& c, Share& q, double dt) {
  const int lo = pipes[q.first].first, hi = pipes[q.last - 1].first + pipes[q.last - 1].n;
  // the speed in the ghost cells: a mirror at closed ends, a copy elsewhere, which makes the end slope zero
  for (size_t k = q.first; k < q.last; k++) for (int s = 0; s < 2; s++) {
    const Pipe& w = pipes[k];
    const size_t in = size_t(s ? w.first + w.n - 1 : w.first), gh = size_t(s ? w.first + w.n : w.first - 1);
    c.u[gh] = w.end[s].res && w.end[s].area_eff > 0 ? c.u[in] : -c.u[in];
  }
  c.faces(lo, hi, Real(dt));
  c.fluxes(gas_, lo + 1, hi);
  ends(c, q, dt);
  for (size_t k = q.first; k < q.last; k++) for (End& e : pipes[k].end) if (e.mouth_m > 0) { const double A = &e == &pipes[k].end[1] ? area(int(k), pipes[k].n) : area(int(k), 0); e.zu = e.vdot / A; e.zp = e.za * e.zu + e.zb; }
  c.update(lo, hi, Real(dt));
  for (size_t k = q.first; k < q.last; k++) pipes[k].heat_W = c.wall_heat(pipes[k].first, pipes[k].first + pipes[k].n);
  q.speed = double(c.primitives(gas_, lo, hi));
  ghosts(c, q.first, q.last);
}
void PipeNet::step_share(int k, double dt) {
  Share& q = share_[size_t(k)];
  with([&](auto& c) { step_cells(c, q, dt); });
  for (size_t i = q.first; i < q.last; i++) for (End& e : pipes[i].end) if (e.own && e.area_eff > 0) hand_over(e);
}
void PipeNet::gather() {
  speed_ = 0;
  for (const Share& q : share_) speed_ = std::max(speed_, q.speed);
  for (const EndRef& r : common_) { End& e = pipes[size_t(r.pipe)].end[r.side]; if (e.res && !e.own && e.area_eff > 0) hand_over(e); }
}
void PipeNet::step(double dt) {
  for (int k = 0; k < shares(); k++) step_share(k, dt);
  gather();
}

// ---- pipe ends, four at a time ----
// The state at the end face is joined to the last cell by an isentropic wave: u + 2 c / (g - 1) keeps its value. With
// s = (u_cell - u_face) / c, both pressure and density are powers of 1 + (g - 1) s / 2; these are their series.
// They are within 1% for -0.9 < s < 0.6, which covers everything from sonic outflow to a closing valve.
template <class V> static inline V wave_p(V g, V s) { return vmax(1 + g * s * (1 + (g + 1) * s * (0.25 + s * (1.0 / 12 + (3 - g) / 96 * s))), 0.02); }
template <class V> static inline V wave_r(V g, V s) { return vmax(1 + s * (1 + (3 - g) * s * (0.25 + (2 - g) / 12 * s)), 0.05); }
template <class V> static inline V psi_of(V r, V psi_c, V r_c, V end) {  // nozzle_psi with its end correction worked out before
  const V x = vmax((r - r_c) / (1 - r_c), 0.0), x2 = vmin(x * x, 1.0);
  return psi_c * vsqrt(1 - x2) * (1 + end * x2);
}

// Root of a rising function between lo and hi. Starts from the last step's root and slope, which are nearly right, so two
// or three evaluations are usual; falls back to Ridders' method, which at least halves the bracket every round. Plain false
// position won't do: next to the steep end of an orifice it creeps, and the small steps look like an answer.
template <class F> static inline double slow_root(F&& f, double lo, double hi, double& slope, double tol) {
  double fl = f(lo), fh = f(hi), x = 0.5 * (lo + hi);
  if (fl >= 0) return lo;
  if (fh <= 0) return hi;
  double last = 1e99;
  for (int i = 0; i < 40; i++) {
    const double m = 0.5 * (lo + hi), fm = f(m), q = std::sqrt(fm * fm - fl * fh);
    if (q <= 0) return m;
    x = std::clamp(m - (m - lo) * fm / q, lo, hi);  // rising: fl < 0 < fh
    const double fx = f(x);
    if (fm < 0) { lo = m; fl = fm; } else { hi = m; fh = fm; }
    if (x > lo && x < hi) { if (fx < 0) { lo = x; fl = fx; } else { hi = x; fh = fx; } }
    if (std::fabs(x - last) < tol || hi - lo < tol || fx == 0) break;
    last = x;
  }
  if (hi > lo && fh > fl) slope = (fh - fl) / (hi - lo);
  return x;
}
// Four roots together. eval takes four values, one those of a single lane. skip: lanes that need no root.
template <class F, class G> static inline D4 rising_roots(F&& eval, G&& one, D4 lo, D4 hi, D4 x, D4& slope, double tol, M4 skip) {
  M4 live = ~skip & (x > lo) & (x < hi) & (slope > 0.0), slow = ~skip & ~live;
  const D4 lo0 = lo, hi0 = hi;
  D4 out = x;
  if (any(live)) {
    D4 f0 = eval(x);
    for (int i = 0; i < 5; i++) {
      const M4 neg = f0 < 0.0;
      lo = sel(neg, x, lo); hi = sel(neg, hi, x);
      D4 nx = x - f0 / slope;
      // The slope of the last step may be far too steep now, which would make a wrong start look like the answer. So the
      // first correction is never trusted: it moves at least far enough to measure the slope again.
      if (i == 0) nx = sel(vabs(nx - x) < 1e-4, x + sel(neg, broadcast(1e-4), broadcast(-1e-4)), nx);
      const M4 fits = (nx > lo) & (nx < hi);
      slow |= live & ~fits; live &= fits;
      const M4 done = live & (vabs(nx - x) < tol);
      out = sel(done, nx, out); live &= ~done;
      if (!any(live)) break;
      const D4 f1 = eval(sel(live, nx, x)), k = (f1 - f0) / sel(live, nx - x, broadcast(1.0));
      slope = sel(live & (k > 0.0), k, slope);
      x = sel(live, nx, x); f0 = sel(live, f1, f0);
    }
    slow |= live;
  }
  for (int i = 0; i < 4; i++) if (slow[i]) { double s = slope[i]; out[i] = slow_root([&](double v) { return one(i, v); }, lo0[i], hi0[i], s, tol); slope[i] = s; }
  return out;
}

// The flow through the face is what the orifice passes. Going out, the face speed is searched only up to the speed of
// sound: beyond it the flow per area falls again and the search would find a false answer.
template <class Real> void PipeNet::ends(Cells<Real>& c, Share& q, double dt) {
  q.shut.clear(); q.open.clear(); q.part.clear(); q.in.clear();
  auto cell_of = [&](const EndRef& r) { const Pipe& w = pipes[size_t(r.pipe)]; return size_t(r.side ? w.first + w.n - 1 : w.first); };
  auto put = [&](const EndRef& r, size_t ci, double mdotA, double pf, double uf, double H, double y1, double y2) {  // per area, outward
    const size_t face = r.side ? ci + 1 : ci; const double sgn = r.side ? 1 : -1;
    c.F[0][face] = Real(mdotA * sgn); c.F[1][face] = Real(pf + mdotA * uf); c.F[2][face] = Real(H * sgn); c.F[3][face] = Real(mdotA * y1 * sgn); c.F[4][face] = Real(mdotA * y2 * sgn);
  };
  for (size_t k = q.first; k < q.last; k++) for (int s = 0; s < 2; s++) {
    End& e = pipes[k].end[s];
    const EndRef r{int(k), s};
    const size_t ci = cell_of(r);
    const auto* v = s ? c.r : c.l;
    const double rho0 = double(v[0][ci]), un = double(v[1][ci]) * (s ? 1 : -1), p0 = double(v[2][ci]), g0 = double(c.g[ci]), p_wall = p0 * wave_p(g0, un / std::sqrt(g0 * p0 / rho0));
    e.mdot = e.vdot = 0; e.got = Got();
    if (!e.res || e.area_eff <= 0) { put(r, ci, 0, p_wall, 0, 0, 0, 0); continue; }
    e.thrust = 0;
    if (e.mouth_m > 0) {
      // The open air answers a moving pipe mouth with a mass and a loss side by side: Z = j w L R / (R + j w L) with L =
      // 0.6133 rho a and R chosen so that the loss at low frequency is rho c (k a)^2 / 4 (Levine and Schwinger 1948; as a network, Silva et al., J. Sound
      // Vib. 322, 2009). One backward step: p + tau p' = L u'.
      const Reservoir& o = *e.res;
      const double co = std::sqrt(o.gamma * o.R * o.T), L = 0.6133 * e.mouth_m * o.p / (o.R * o.T), tau = 0.4077 * e.mouth_m / co;
      if (e.z_new) { e.za = 0; e.zb = e.zp; e.z_new = false; }  // just taken over from another grid: there is no last speed to compare with
      else {
        // speeds belong to the middle of their steps, so after a step of another length the last one is not dt ago
        const double gap = e.z_dt > 0 ? 0.5 * (e.z_dt + dt) : dt;
        e.za = L / (gap + tau); e.zb = (tau * e.zp - L * e.zu) / (gap + tau);
      }
      e.z_dt = dt;
    }
    const double A = double(c.Af[s ? ci + 1 : ci]);
    if (p_wall > e.res->p + e.ram + e.zb) (e.area_eff >= A ? q.open : q.part).push_back(r); else q.in.push_back(r);
  }
  // ---- out of the pipe ----
  for (auto* list : {&q.open, &q.part}) for (size_t at = 0; at < list->size(); at += 4) {
    const int n = int(std::min<size_t>(4, list->size() - at));
    const bool full = list == &q.open;
    D4 rho, un, p, yf, yb, g, A, sr, pr, psi_c, r_c, end, x0, slope, za;
    size_t ci[4]; End* e[4];
    for (int i = 0; i < 4; i++) {
      const EndRef& r = (*list)[at + size_t(std::min(i, n - 1))];
      ci[i] = cell_of(r); e[i] = &pipes[size_t(r.pipe)].end[r.side];
      const auto* v = r.side ? c.r : c.l; const size_t k = ci[i];
      rho[i] = double(v[0][k]); un[i] = double(v[1][k]) * (r.side ? 1 : -1); p[i] = double(v[2][k]); yf[i] = double(v[3][k]); yb[i] = double(v[4][k]); g[i] = double(c.g[k]);
      A[i] = double(c.Af[r.side ? k + 1 : k]); sr[i] = std::min(e[i]->area_eff / A[i], 1.0); pr[i] = e[i]->res->p + e[i]->ram + e[i]->zb; za[i] = e[i]->za;
      const NozzleGamma ng = nozzle_gamma(g[i]);
      psi_c[i] = ng.psi_c; r_c[i] = ng.r_c; end[i] = std::sqrt(1 - ng.r_c) / ng.psi_c - 1; x0[i] = e[i]->last_s; slope[i] = e[i]->slope;
    }
    const D4 cc = vsqrt(g * p / rho), m = un / cc;
    // sonic face: u = c_face, so 1 + (g - 1) s / 2 = m - s with m = un / c
    const D4 us = sel(m >= 1.0, un, cc * (m - (m - 1) * 2 / (g + 1)));
    D4 pf, rf, G;
    auto eval = [&](D4 uf) {
      const D4 s = m - uf / cc;
      pf = p * wave_p(g, s); rf = rho * wave_r(g, s); G = rf * uf;
      const D4 M2 = uf * uf * rf / (g * pf), pt = pf * (1 + 0.5 * g * M2 * (1 + 0.25 * M2)), a02 = pf / rf * (1 + 0.5 * (g - 1) * M2);  // R T0
      return G - sr * pt / vsqrt(a02) * psi_of(pr / pt, psi_c, r_c, end);
    };
    D4 uf;
    if (full) {  // the face is at the outside pressure, unless it is sonic first
      const M4 sonic = p * wave_p(g, m - us / cc) >= pr + za * us;
      const D4 zc = za * cc;  // outside pressure pr + za (un - s cc)
      D4 s = ((pr + za * un) / p - 1) / (g + zc / p);
      for (int i = 0; i < 4; i++) s -= (p * wave_p(g, s) - pr - za * un + zc * s) / (p * g * (1 + 0.5 * (g + 1) * s) + zc);
      uf = sel(sonic, us, vmin(vmax(un - s * cc, 0.0), us));
    } else {
      const M4 sonic = eval(us) <= 0.0;
      const D4 root = cc * rising_roots([&](D4 x) { return eval(x * cc); }, [&](int i, double x) { return eval(broadcast(x) * cc)[i]; }, broadcast(0.0), us / cc, x0, slope, 1e-7, sonic);
      uf = sel(sonic, us, root);
    }
    eval(uf);
    for (int i = 0; i < n; i++) {
      const size_t k = ci[i]; End& w = *e[i];
      w.last_s = full ? 0 : uf[i] / cc[i]; w.slope = slope[i];
      const double Rg = double(c.R[k]) + (yf[i] - double(c.yf[k])) * (gas_.R[kFuel] - gas_.R[kAir]) + (yb[i] - double(c.yb[k])) * (gas_.R[kBurned] - gas_.R[kAir]);
      const double Tf = pf[i] / (rf[i] * Rg), en = double(c.e[k]) + double(c.cv[k]) * (Tf - double(c.T[k])) + (yf[i] - double(c.yf[k])) * double(c.ef[k]) + (yb[i] - double(c.yb[k])) * double(c.eb[k]);
      const double H = G[i] * (en + pf[i] / rf[i] + 0.5 * uf[i] * uf[i]), kk = A[i] * dt;
      put((*list)[at + size_t(i)], k, G[i], pf[i], uf[i], H, yf[i], yb[i]);
      w.got.dm = G[i] * kk; w.got.dmf = G[i] * yf[i] * kk; w.got.dmb = G[i] * yb[i] * kk; w.got.dH = H * kk;
      if (G[i] > 0) {  // speed through the orifice, for the jet energy: continuity at the downstream pressure, at most sonic
        const double v = std::min(G[i] / sr[i] * Rg * Tf / std::max(w.res->p, 0.53 * pf[i]), cc[i]);
        w.got.jet = 0.5 * G[i] * kk * v * v;
        w.got.push = G[i] * kk * uf[i];
      }
      w.mdot = G[i] * A[i]; w.vdot = uf[i] * A[i];
    }
  }
  // ---- into the pipe ----
  for (size_t at = 0; at < q.in.size(); at += 4) {
    const int n = int(std::min<size_t>(4, q.in.size() - at));
    D4 rho, un, p, g, A, sr, pr, psi_c, r_c, end, x0, slope, cd, rT, rR, rg, za;
    size_t ci[4]; End* e[4];
    for (int i = 0; i < 4; i++) {
      const EndRef& r = q.in[at + size_t(std::min(i, n - 1))];
      ci[i] = cell_of(r); e[i] = &pipes[size_t(r.pipe)].end[r.side];
      const auto* v = r.side ? c.r : c.l; const size_t k = ci[i]; const Reservoir& res = *e[i]->res;
      rho[i] = double(v[0][k]); un[i] = double(v[1][k]) * (r.side ? 1 : -1); p[i] = double(v[2][k]); g[i] = double(c.g[k]);
      A[i] = double(c.Af[r.side ? k + 1 : k]); sr[i] = std::min(e[i]->area_eff / A[i], 1.0); pr[i] = res.p + e[i]->ram + e[i]->zb; za[i] = e[i]->za; cd[i] = e[i]->cd_in; rT[i] = res.T; rR[i] = res.R; rg[i] = res.gamma;
      const NozzleGamma ng = nozzle_gamma(res.gamma);
      psi_c[i] = ng.psi_c; r_c[i] = ng.r_c; end[i] = std::sqrt(1 - ng.r_c) / ng.psi_c - 1; x0[i] = e[i]->last_s; slope[i] = e[i]->slope;
    }
    const D4 cc = vsqrt(g * p / rho), G1 = sr * cd / vsqrt(rR * rT), cp = rg / (rg - 1) * rR;
    // searched in s, from the closed end to where the face would be at reservoir pressure (the series lies above 1 + g s)
    const D4 lo = un / cc, hi = vmax((pr / p - 1) / g, lo);
    D4 G, uf, rf, pf;
    auto eval = [&](D4 s) {  // rises with s
      uf = s * cc - un;  // inward speed
      pf = p * wave_p(g, s);
      const D4 Tf = vmax(rT - 0.5 * uf * uf / cp, 0.4 * rT);
      rf = pf / (rR * Tf);
      const D4 po = pr - za * uf;  // the air outside gives way a little
      G = G1 * po * psi_of(pf / po, psi_c, r_c, end);
      return rf * uf - G;
    };
    const M4 none = ~(hi > lo);
    const D4 s = sel(none, lo, rising_roots(eval, [&](int i, double x) { return eval(broadcast(x))[i]; }, lo, hi, x0, slope, 1e-8, none));
    eval(s);
    // The root is where both flows agree. Near no flow the orifice is infinitely steep in pressure, and what is left of the
    // search would show in its flow as up to 0.05 m/s; the flow at the face is good to a few um/s everywhere.
    G = rf * uf;
    for (int i = 0; i < n; i++) {
      End& w = *e[i]; const Reservoir& res = *w.res;
      w.last_s = s[i]; w.slope = slope[i]; w.thrust = G[i] * uf[i];
      const double H = G[i] * res.h, kk = A[i] * dt;
      put(q.in[at + size_t(i)], ci[i], -G[i], pf[i], -uf[i], -H, res.yf, res.yb);
      w.got.dm = -G[i] * kk; w.got.dmf = -G[i] * res.yf * kk; w.got.dmb = -G[i] * res.yb * kk; w.got.dH = -H * kk; w.got.out = G[i] * kk;
      w.mdot = -G[i] * A[i]; w.vdot = -uf[i] * A[i];
    }
  }
}
template struct Cells<double>;
template struct Cells<float>;
}  // namespace rl
