#include "field_gas.hpp"
#include <chrono>
#include <cmath>
#include <thread>
#include <cstring>
#include <stdexcept>
#include "crew.hpp"
#include "rotary.hpp"

namespace rl {
void PistonMesh::nodes(double deg, int nx, int ny, double* X, double* Y) const {
  const double R = g_.bore_m / 2, drop = g_.drop(deg * kDeg);
  for (int i = 0; i <= nx; i++) {
    const double x = -R + 2 * R * i / nx, a = 1 - std::fabs(x) / R, top = roof_ * a, low = dome_ * a - gap_ - drop;
    for (int j = 0; j <= ny; j++) { X[j * (nx + 1) + i] = x; Y[j * (nx + 1) + i] = low + (top - low) * j / ny; }
  }
}

RotorMesh::RotorMesh(const RotorGeometry& g) : g_(g), house_(size_t(kPsi) * 2161), flank_(kPsi) {
  cycle_deg = 1080; fire_deg = 540;
  const double span = 2 * kPi / 3 - 2 * kEnd;
  // recess() searches for its depth: ask once and scale the shape, as RotorChamber does
  const double mid = g.recess(kPi / 3) - g.clearance_m;
  for (int i = 0; i < kPsi; i++) { const double psi = kEnd + span * i / (kPsi - 1), x = std::clamp((psi - 20 * kDeg) / (80 * kDeg), 0.0, 1.0), t = std::sin(kPi * x); flank_[size_t(i)] = g.flank_radius(psi) - g.clearance_m - mid * t * t; }
  // The housing looks the same turned by half a turn, which the rotor makes in half the cycle.
  std::vector<std::thread> crew;
  for (int w = 0; w < 4; w++) crew.emplace_back([&, w] { for (int k = w; k < 1080; k += 4) for (int i = 0; i < kPsi; i++) house_[size_t(k) * kPsi + size_t(i)] = float(g.housing_radius(kEnd + span * i / (kPsi - 1), 0.5 * k * kDeg - 3 * kPi)); });
  for (auto& t : crew) t.join();
  for (int k = 1080; k <= 2160; k++) std::copy_n(&house_[size_t(k % 1080) * kPsi], kPsi, &house_[size_t(k) * kPsi]);
  // volume of the mesh as it stands, at top centre
  const float* h = &house_[1080u * kPsi];
  double A = 0, L = 0;
  for (int i = 0; i + 1 < kPsi; i++) { const double d = span / (kPsi - 1), r0 = flank_[size_t(i)], r1 = flank_[size_t(i) + 1]; A += 0.5 * std::sin(d) * (double(h[i]) * h[i + 1] - r0 * r1); L += 0.5 * (r0 + r1) * d; }
  extra_ = (volume(540) / g.b_m - A) / L;
}
void RotorMesh::nodes(double deg, int nx, int ny, double* X, double* Y) const {
  deg = std::fmod(deg, 1080.0); if (deg < 0) deg += 1080;
  const double th = deg * kDeg - 3 * kPi, span = 2 * kPi / 3 - 2 * kEnd, dir = g_.rotor_angle(th) + kEnd, q = 2 * deg;
  const int k = std::min(int(q), 2159); const double w = q - k;
  const float *a = &house_[size_t(k) * kPsi], *b = a + kPsi;
  const Point c = g_.centre(th);
  for (int i = 0; i <= nx; i++) {
    const double s = double(nx - i) / nx * (kPsi - 1); const int n = std::min(int(s), kPsi - 2); const double f = s - n;
    const double h0 = a[n] + f * (a[n + 1] - a[n]), h1 = b[n] + f * (b[n + 1] - b[n]), rf = flank_[size_t(n)] + f * (flank_[size_t(n) + 1] - flank_[size_t(n)]) - extra_;
    const double rh = std::max(h0 + w * (h1 - h0), rf + 1.5e-4), cs = std::cos(dir + span * (nx - i) / nx), sn = std::sin(dir + span * (nx - i) / nx);
    for (int j = 0; j <= ny; j++) { const double r = rf + (rh - rf) * j / ny; X[j * (nx + 1) + i] = c.x + r * cs; Y[j * (nx + 1) + i] = c.y + r * sn; }
  }
}

FieldPorts rotor_field_ports(const EngineSpec& s, const RotorGeometry& g) {
  FieldPorts f;
  auto place = [&](double open, double close, double& at, double& half) {  // the leading apex passes the middle of the hole
    at = g.apex_housing_angle(0.5 * (open + close - 360) * kDeg - 3 * kPi, 1); half = 0.5 * (close - open - 360) / 3 * kDeg;
  };
  for (auto& p : s.intake_ports) {
    f.side_in.emplace_back();
    if (p.peripheral) place(p.open_deg, p.close_deg, f.round_in, f.round_in_half); else RotorPorts::side(g, p.open_deg, p.close_deg, &f.side_in.back());
  }
  const auto& e = s.exhaust_port;
  if (e.peripheral) place(e.open_deg, e.close_deg, f.round_ex, f.round_ex_half); else RotorPorts::side(g, e.open_deg, e.close_deg, &f.side_ex);
  return f;
}

GasField::Mean GasField::at(double d) const {
  const double cycle = mesh->cycle_deg; d = std::fmod(d, cycle); if (d < 0) d += cycle;
  const double q = d / cycle * double(mean.size()); const size_t i = size_t(q) % mean.size(), k = (i + 1) % mean.size(); const double w = q - std::floor(q);
  const Mean &a = mean[i], &b = mean[k];
  return {d, a.p + w * (b.p - a.p), a.T + w * (b.T - a.T), a.m + w * (b.m - a.m), a.burned + w * (b.burned - a.burned)};
}

namespace {
constexpr int kQ = 6;                    // mass, two momenta, energy, burned gas, flame progress
constexpr double kT0 = 200, kDT = 25; constexpr int kNT = 138;
struct Gas {                             // energy and gas constant against temperature, fresh and burned
  double e[2][kNT], R0 = 287, Rb[kNT];
  double eu(double T) const { return look(e[0], T); }
  double eb(double T) const { return look(e[1], T); }
  static double look(const double* t, double T) { const double q = std::clamp((T - kT0) / kDT, 0.0, double(kNT) - 1.001); const int i = int(q); return t[i] + (q - i) * (t[i + 1] - t[i]); }
  double R(double T, double y) const { return (1 - y) * R0 + y * look(Rb, T); }
  double energy(double T, double y) const { return (1 - y) * eu(T) + y * eb(T); }
};
struct Work {
  int nx = 0, ny = 0;
  std::vector<double> X0, Y0, X1, Y1;                         // corners before and after the step
  std::vector<double> V0, V1;                                 // cell volumes
  std::vector<double> ax, ay, as;                             // faces between columns: area vector to the right, volume swept
  std::vector<double> bx, by, bs;                             // faces between rows: upward
  std::vector<double> sx, sy;                                 // area of the front and back walls, which only a slab has
  std::vector<double> U[kQ], Ua[kQ], F[kQ], G[kQ];            // amounts in cells, first stage, flux across columns and rows
  std::vector<double> r, u, v, p, T, y, g, c;                 // density, velocity, pressure, temperature, burned share, flame, ratio of specific heats
  std::vector<double> e, cv, de;                              // internal energy, its slopes against temperature and burned share
  std::vector<double> dn, h0, h1, side;                       // column depth over its width; column weights; area of the bore's wall per height
  std::vector<double> d;                                      // depth at column faces
  size_t cell(int i, int j) const { return size_t(j) * size_t(nx) + size_t(i); }
  size_t node(int i, int j) const { return size_t(j) * size_t(nx + 1) + size_t(i); }
  void size(int nx_, int ny_) {
    nx = nx_; ny = ny_;
    const size_t c0 = size_t(nx) * size_t(ny), n0 = size_t(nx + 1) * size_t(ny + 1);
    for (auto* a : {&X0, &Y0, &X1, &Y1}) a->assign(n0, 0);
    for (auto* a : {&V0, &V1, &sx, &sy, &r, &u, &v, &p, &T, &y, &g, &c, &e, &cv, &de}) a->assign(c0, 0);
    for (auto* a : {&ax, &ay, &as}) a->assign(size_t(nx + 1) * size_t(ny), 0);
    for (auto* a : {&bx, &by, &bs}) a->assign(size_t(nx) * size_t(ny + 1), 0);
    for (int q = 0; q < kQ; q++) { U[q].assign(c0, 0); Ua[q].assign(c0, 0); F[q].assign(size_t(nx + 1) * size_t(ny), 0); G[q].assign(size_t(nx) * size_t(ny + 1), 0); }
  }
};
struct Side { double r, u, v, p, y, g; };

// Not a finite number? This file is compiled under the promise that there are none, so the bits have to say it.
inline bool broken(double x) { uint64_t b; std::memcpy(&b, &x, 8); return (b >> 52 & 0x7ff) == 0x7ff; }
inline double pick(bool c, double a, double b) { return c ? a : b; }
inline double lim(double a, double b) { const double q = a * b; return q > 0 ? 2 * q / (a + b) : 0.0; }  // van Leer
// Flux across a face with unit normal n, face speed w, by HLLC (E. F. Toro, Riemann Solvers, ch. 10). Before that the two
// velocities are brought together in proportion to the Mach number (B. Thornber et al., J. Comput. Phys. 227, 2008): without it
// the scheme damps slow flow far too much. ga, gb: ratio of specific heats, ea, eb: specific internal energy, of each side.
// Written without branches, so that the compiler can do four faces at a time.
inline __attribute__((always_inline)) void hllc(double ra, double ua, double va, double pa, double ya, double fa, double ea, double ga,
                                                double rb, double ub, double vb, double pb, double yb, double fb, double eb, double gb,
                                                double nx, double ny, double w, double& f0, double& f1, double& f2, double& f3, double& f4, double& f5) {
  const double ca = std::sqrt(ga * pa / ra), cb = std::sqrt(gb * pb / rb);
  const double z = std::min(1.0, std::max(std::sqrt(ua * ua + va * va) / ca, std::sqrt(ub * ub + vb * vb) / cb));
  const double mu = 0.5 * (ua + ub), mv = 0.5 * (va + vb), du = 0.5 * z * (ua - ub), dv = 0.5 * z * (va - vb);
  const double u1 = mu + du, u2 = mu - du, v1 = mv + dv, v2 = mv - dv;
  const double qa = u1 * nx + v1 * ny - w, qb = u2 * nx + v2 * ny - w;
  const double sl = std::min(qa - ca, qb - cb), sr = std::max(qa + ca, qb + cb);
  const double sm = (pb - pa + ra * qa * (sl - qa) - rb * qb * (sr - qb)) / (ra * (sl - qa) - rb * (sr - qb));
  const bool left = sm >= 0;
  const double r0 = pick(left, ra, rb), u0 = pick(left, u1, u2), v0 = pick(left, v1, v2), p0 = pick(left, pa, pb), y0 = pick(left, ya, yb), g0 = pick(left, fa, fb), e0 = pick(left, ea, eb), q = pick(left, qa, qb), S = pick(left, sl, sr);
  const double E = r0 * (e0 + 0.5 * (u0 * u0 + v0 * v0));
  const bool star = pick(left, -sl, sr) > 0;  // between the outer waves
  const double k = pick(star, (S - q) / (S - sm), 1.0), mq = pick(star, sm - q, 0.0);
  const double r = r0 * k, p = p0 + r0 * (S - q) * mq, U = r * (u0 + mq * nx), V = r * (v0 + mq * ny), qn = q + mq;
  const double En = k * E + pick(star, (p * (sm + w) - p0 * (q + w)) / (S - sm), 0.0);
  f0 = r * qn; f1 = U * qn + p * nx; f2 = V * qn + p * ny; f3 = En * qn + p * (qn + w); f4 = f0 * y0; f5 = f0 * g0;
}

class Solver {
 public:
  Solver(const SectionMesh& m, int threads) : m_(m), crew(threads) {}
  const SectionMesh& m_;
  Crew crew;
  Work w;
  Gas gas;
  std::vector<char> thin;                      // columns far thinner than they are wide: see level()
  double thin_share = 0;                       // a cell this much lower than wide makes its column thin. 0: never
  bool open_box = false;                       // the outside all round, for the uniform flow test
  Side far{}; double far_e = 0, far_g = 1.4;

  void columns() {                             // what never changes: depths
    const int nx = w.nx;
    w.d.resize(size_t(nx) + 1); w.dn.resize(size_t(nx)); w.h0.resize(size_t(nx)); w.h1.resize(size_t(nx)); w.side.assign(size_t(nx), 0);
    if (!m_.slab()) { std::fill(w.d.begin(), w.d.end(), m_.depth(0)); std::fill(w.dn.begin(), w.dn.end(), m_.depth(0)); return; }
    for (int i = 0; i <= nx; i++) w.d[size_t(i)] = m_.depth(w.X0[w.node(i, 0)]);
    w.d[0] = w.d[size_t(nx)] = 0;
    const double R = std::fabs(w.X0[w.node(0, 0)]);
    for (int i = 0; i < nx; i++) {
      const double x0 = w.X0[w.node(i, 0)], x1 = w.X0[w.node(i + 1, 0)], dx = x1 - x0;
      auto Fi = [&](double x) { x = std::clamp(x / R, -1.0, 1.0); return R * R * (std::asin(x) + x * std::sqrt(1 - x * x)); };           // integral of the depth
      auto Fx = [&](double x) { x = std::clamp(x / R, -1.0, 1.0); return -2.0 / 3 * R * R * R * std::pow(1 - x * x, 1.5); };           // integral of the depth times x
      const double B0 = Fi(x1) - Fi(x0), B1 = (Fx(x1) - Fx(x0) - x0 * B0) / dx;
      w.dn[size_t(i)] = B0 / dx; w.h1[size_t(i)] = B1; w.h0[size_t(i)] = B0 - B1;
      w.side[size_t(i)] = 2 * R * (std::asin(std::clamp(x1 / R, -1.0, 1.0)) - std::asin(std::clamp(x0 / R, -1.0, 1.0)));
    }
  }
  double volume(const std::vector<double>& X, const std::vector<double>& Y, int i, int j) const {
    const size_t a = w.node(i, j), b = a + 1, d = w.node(i, j + 1), c = d + 1;
    if (m_.slab()) return (Y[d] - Y[a]) * w.h0[size_t(i)] + (Y[c] - Y[b]) * w.h1[size_t(i)];
    return 0.5 * ((X[c] - X[a]) * (Y[d] - Y[b]) - (X[d] - X[b]) * (Y[c] - Y[a])) * w.d[0];
  }
  // Areas are those half way through the step and swept volumes are exact, so the volumes of the faces add up to the change of
  // volume of each cell to the last digits, and a uniform flow stays uniform.
  void faces(int j0, int j1, bool top) {
    const int nx = w.nx; const bool slab = m_.slab();
    auto &X0 = w.X0, &Y0 = w.Y0, &X1 = w.X1, &Y1 = w.Y1;
    auto swept = [&](size_t a, size_t b) { return 0.5 * ((X1[b] - X0[a]) * (Y1[a] - Y0[b]) - (X1[a] - X0[b]) * (Y1[b] - Y0[a])); };
    for (int j = j0; j < j1; j++) for (int i = 0; i <= nx; i++) {  // from the lower corner a to the upper b, normal to the right
      const size_t a = w.node(i, j), b = w.node(i, j + 1), k = size_t(j) * size_t(nx + 1) + size_t(i);
      const double D = w.d[size_t(i)];
      w.ax[k] = 0.5 * D * (Y0[b] - Y0[a] + Y1[b] - Y1[a]); w.ay[k] = -0.5 * D * (X0[b] - X0[a] + X1[b] - X1[a]);
      w.as[k] = slab ? 0 : D * swept(b, a);
    }
    for (int j = j0; j < j1 + (top ? 1 : 0); j++) for (int i = 0; i < nx; i++) {  // from left a to right b, normal upward
      const size_t a = w.node(i, j), b = a + 1, k = size_t(j) * size_t(nx) + size_t(i);
      const double D = w.dn[size_t(i)];
      w.bx[k] = -0.5 * D * (Y0[b] - Y0[a] + Y1[b] - Y1[a]); w.by[k] = 0.5 * D * (X0[b] - X0[a] + X1[b] - X1[a]);
      w.bs[k] = slab ? (Y1[a] - Y0[a]) * w.h0[size_t(i)] + (Y1[b] - Y0[b]) * w.h1[size_t(i)] : D * swept(a, b);
    }
    for (int j = j0; j < j1; j++) for (int i = 0; i < nx; i++) w.V1[w.cell(i, j)] = volume(X1, Y1, i, j);
  }
  void primitives(const std::vector<double>* Us, const std::vector<double>& Vs, int j0, int j1) {
    const double *__restrict U0 = Us[0].data(), *__restrict U1 = Us[1].data(), *__restrict U2 = Us[2].data(), *__restrict U3 = Us[3].data(), *__restrict U4 = Us[4].data(), *__restrict U5 = Us[5].data(), *__restrict V = Vs.data();
    const double *__restrict eu = gas.e[0], *__restrict eb = gas.e[1], *__restrict Rb = gas.Rb;
    double *__restrict wr = w.r.data(), *__restrict wu = w.u.data(), *__restrict wv = w.v.data(), *__restrict wp = w.p.data(), *__restrict wT = w.T.data(), *__restrict wy = w.y.data(), *__restrict wg = w.g.data(), *__restrict wc = w.c.data(), *__restrict we = w.e.data(), *__restrict wcv = w.cv.data(), *__restrict wde = w.de.data();
    const double R0 = gas.R0;
#pragma GCC ivdep
    for (int k = int(w.cell(0, j0)); k < int(w.cell(0, j1)); k++) {
      const double m = U0[k], im = 1 / m, u = U1[k] * im, v = U2[k] * im, y = std::min(std::max(U4[k] * im, 0.0), 1.0), e = U3[k] * im - 0.5 * (u * u + v * v);
      double T = wT[k];
      double q = std::min(std::max((T - kT0) * (1 / kDT), 0.0), kNT - 1.001); int i = int(q);
      double a = (1 - y) * eu[i] + y * eb[i], cv = ((1 - y) * eu[i + 1] + y * eb[i + 1] - a) * (1 / kDT);
      T += (e - a - (q - i) * kDT * cv) / cv; T = std::min(std::max(T, 201.0), 3600.0);
      q = (T - kT0) * (1 / kDT); i = int(q);  // once more, for steps into the next interval
      a = (1 - y) * eu[i] + y * eb[i]; cv = ((1 - y) * eu[i + 1] + y * eb[i + 1] - a) * (1 / kDT);
      T += (e - a - (q - i) * kDT * cv) / cv; T = std::min(std::max(T, 201.0), 3600.0);
      const double R = (1 - y) * R0 + y * (Rb[i] + (q - i) * (Rb[i + 1] - Rb[i])), r = m / V[k];
      wr[k] = r; wu[k] = u; wv[k] = v; wy[k] = y; wg[k] = std::min(std::max(U5[k] * im, 0.0), 1.0); wT[k] = T; wp[k] = r * R * T;
      wc[k] = 1 + R / cv; we[k] = e; wcv[k] = cv; wde[k] = eb[i] - eu[i] + (q - i) * (eb[i + 1] - eu[i + 1] - eb[i] + eu[i]);
    }
  }
  // n faces in a row. k0 to k3: the first one's cells two behind, behind, ahead, two ahead; the same twice where there is none.
  // Reconstruction changes density and pressure a little; the internal energy follows with the cell's own slopes.
  void strip(int n, size_t k0, size_t k1, size_t k2, size_t k3, const double* __restrict Ax, const double* __restrict Ay, const double* __restrict swept, double dt, std::vector<double>* F, size_t to) {
    const double *__restrict r = w.r.data(), *__restrict u = w.u.data(), *__restrict v = w.v.data(), *__restrict p = w.p.data(), *__restrict y = w.y.data(), *__restrict g = w.g.data(), *__restrict e = w.e.data(), *__restrict cv = w.cv.data(), *__restrict de = w.de.data(), *__restrict T = w.T.data(), *__restrict c = w.c.data();
    double *__restrict f0 = F[0].data() + to, *__restrict f1 = F[1].data() + to, *__restrict f2 = F[2].data() + to, *__restrict f3 = F[3].data() + to, *__restrict f4 = F[4].data() + to, *__restrict f5 = F[5].data() + to;
#pragma GCC ivdep
    for (int i = 0; i < n; i++) {
      const size_t a0 = k0 + size_t(i), a = k1 + size_t(i), b = k2 + size_t(i), b0 = k3 + size_t(i);
      const double A = std::sqrt(Ax[i] * Ax[i] + Ay[i] * Ay[i]) + 1e-30, iA = 1 / A;
#define RL_SIDES(x, l, h) const double d##x = x[b] - x[a], l = x[a] + 0.5 * lim(x[a] - x[a0], d##x), h = x[b] - 0.5 * lim(d##x, x[b0] - x[b]);
      RL_SIDES(r, rl_, rh_) RL_SIDES(u, ul, uh) RL_SIDES(v, vl, vh) RL_SIDES(p, pl, ph) RL_SIDES(y, yl, yh) RL_SIDES(g, gl, gh)
#undef RL_SIDES
      const double el = e[a] + cv[a] * T[a] * (pl * r[a] / (p[a] * rl_) - 1) + (yl - y[a]) * de[a], eh = e[b] + cv[b] * T[b] * (ph * r[b] / (p[b] * rh_) - 1) + (yh - y[b]) * de[b];
      double q0, q1, q2, q3, q4, q5;
      hllc(rl_, ul, vl, pl, yl, gl, el, c[a], rh_, uh, vh, ph, yh, gh, eh, c[b], Ax[i] * iA, Ay[i] * iA, swept[i] * iA / dt, q0, q1, q2, q3, q4, q5);
      f0[i] = q0 * A; f1[i] = q1 * A; f2[i] = q2 * A; f3[i] = q3 * A; f4[i] = q4 * A; f5[i] = q5 * A;
    }
  }
  // A wall: nothing crosses it, but it pushes. The pressure on it is the cell's plus that of the sound wave it makes by moving
  // against the gas.
  void wall(size_t k, double Ax, double Ay, double swept, double dt, double sign, double* f[kQ], size_t to, bool still = false) {
    for (int q = 0; q < kQ; q++) f[q][to] = 0;
    const double A = std::sqrt(Ax * Ax + Ay * Ay);
    if (A < 1e-14) return;
    const double ws = swept / (dt * A), un = (w.u[k] * Ax + w.v[k] * Ay) / A, c = std::sqrt(w.c[k] * w.p[k] / w.r[k]);
    const double p = still ? w.p[k] : std::max(w.p[k] + sign * w.r[k] * c * (un - ws), 0.2 * w.p[k]);
    f[1][to] = p * Ax; f[2][to] = p * Ay; f[3][to] = p * swept / dt;
  }
  void beyond(size_t k, double Ax, double Ay, double swept, double dt, double sign, double* f[kQ], size_t to) {
    const double A = std::sqrt(Ax * Ax + Ay * Ay);
    for (int q = 0; q < kQ; q++) f[q][to] = 0;
    if (A < 1e-14) return;
    double o[kQ];
    const double nx = Ax / A, ny = Ay / A, ws = swept / (dt * A);
    if (sign > 0) hllc(w.r[k], w.u[k], w.v[k], w.p[k], w.y[k], w.g[k], w.e[k], w.c[k], far.r, far.u, far.v, far.p, far.y, far.g, far_e, far_g, nx, ny, ws, o[0], o[1], o[2], o[3], o[4], o[5]);
    else hllc(far.r, far.u, far.v, far.p, far.y, far.g, far_e, far_g, w.r[k], w.u[k], w.v[k], w.p[k], w.y[k], w.g[k], w.e[k], w.c[k], nx, ny, ws, o[0], o[1], o[2], o[3], o[4], o[5]);
    for (int q = 0; q < kQ; q++) f[q][to] = o[q] * A;
  }
  void fluxes(int j0, int j1, bool top, double dt) {
    const int nx = w.nx, ny = w.ny;
    double *f[kQ], *g[kQ];
    for (int q = 0; q < kQ; q++) { f[q] = w.F[q].data(); g[q] = w.G[q].data(); }
    auto end = [&](size_t k, double Ax, double Ay, double sw, double sign, double** h, size_t to, bool still = false) { if (open_box) beyond(k, Ax, Ay, sw, dt, sign, h, to); else wall(k, Ax, Ay, sw, dt, sign, h, to, still); };
    for (int j = j0; j < j1; j++) {
      const size_t l = size_t(j) * size_t(nx + 1), c = w.cell(0, j), last = c + size_t(nx) - 1, e = l + size_t(nx);
      end(c, w.ax[l], w.ay[l], w.as[l], -1, f, l); end(last, w.ax[e], w.ay[e], w.as[e], 1, f, e);
      strip(1, c, c, c + 1, c + 2, &w.ax[l + 1], &w.ay[l + 1], &w.as[l + 1], dt, w.F, l + 1);
      strip(nx - 3, c, c + 1, c + 2, c + 3, &w.ax[l + 2], &w.ay[l + 2], &w.as[l + 2], dt, w.F, l + 2);
      strip(1, last - 2, last - 1, last, last, &w.ax[e - 1], &w.ay[e - 1], &w.as[e - 1], dt, w.F, e - 1);
    }
    for (int j = j0; j < j1 + (top ? 1 : 0); j++) {
      const size_t l = size_t(j) * size_t(nx);
      if (j == 0 || j == ny) { for (int i = 0; i < nx; i++) end(w.cell(i, j ? ny - 1 : 0), w.bx[l + size_t(i)], w.by[l + size_t(i)], w.bs[l + size_t(i)], j ? 1 : -1, g, l + size_t(i), thin[size_t(i)]); continue; }
      strip(nx, w.cell(0, std::max(j - 2, 0)), w.cell(0, j - 1), w.cell(0, j), w.cell(0, std::min(j + 1, ny - 1)), &w.bx[l], &w.by[l], &w.bs[l], dt, w.G, l);
      for (int i = 0; i < nx; i++) if (thin[size_t(i)]) for (int q = 0; q < kQ; q++) g[q][l + size_t(i)] = 0;
    }
  }
  // The slot at a rotor's apexes and the squish gap of a piston are far thinner than a cell is wide. Resolved in rows they would
  // set the time step of everything, though sound crosses them many times in one step. Such a column is one well mixed cell:
  // no flux between its rows, and after every stage its amounts are spread evenly over its volume. Nothing is lost by that.
  void find_thin() {
    thin.assign(size_t(w.nx), 0);
    if (thin_share > 0) for (int i = 0; i < w.nx; i++) {
      double lo = 1e9;
      for (auto [X, Y] : {std::pair{&w.X0, &w.Y0}, std::pair{&w.X1, &w.Y1}}) for (int k = i; k <= i + 1; k++) { const size_t a = w.node(k, 0), b = w.node(k, w.ny); lo = std::min(lo, std::hypot((*X)[b] - (*X)[a], (*Y)[b] - (*Y)[a])); }
      const size_t a = w.node(i, 0); thin[size_t(i)] = lo / w.ny < thin_share * std::hypot(w.X0[a + 1] - w.X0[a], w.Y0[a + 1] - w.Y0[a]);
    }
  }
  void level(std::vector<double>* U, const std::vector<double>& V, int i0, int i1, double dt, bool last) {
    const size_t nx = size_t(w.nx);
    for (int i = i0; i < i1; i++) {
      if (!thin[size_t(i)]) continue;
      double Vs = 0, S[kQ] = {};
      for (int j = 0; j < w.ny; j++) { const size_t k = w.cell(i, j); Vs += V[k]; for (int q = 0; q < kQ; q++) S[q] += U[q][k]; }
      if (last) {  // its walls hold the gas: across the slot it moves as they do
        const size_t a = w.node(i, 0), b = w.node(i, w.ny);
        const double x = w.X1[b] - w.X1[a], y = w.Y1[b] - w.Y1[a], L = std::hypot(x, y), nx_ = x / L, ny_ = y / L;
        const double wn = 0.25 / dt * ((w.X1[a] - w.X0[a] + w.X1[b] - w.X0[b] + w.X1[a + 1] - w.X0[a + 1] + w.X1[b + 1] - w.X0[b + 1]) * nx_ + (w.Y1[a] - w.Y0[a] + w.Y1[b] - w.Y0[b] + w.Y1[a + 1] - w.Y0[a + 1] + w.Y1[b + 1] - w.Y0[b + 1]) * ny_);
        const double was = (S[1] * nx_ + S[2] * ny_) / S[0], d = wn - was;
        S[1] += S[0] * d * nx_; S[2] += S[0] * d * ny_; S[3] += 0.5 * S[0] * (wn * wn - was * was);
      }
      for (int j = 0; j < w.ny; j++) { const size_t k = size_t(j) * nx + size_t(i); const double f = V[k] / Vs; for (int q = 0; q < kQ; q++) U[q][k] = f * S[q]; }
    }
  }
  // to = from + dt * (fluxes in - out), or for the second stage the mean of that and the first. In a slab the front and back
  // walls push sideways by what closes the cell's surface.
  void advance(int j0, int j1, double dt, bool second) {
    const size_t nx = size_t(w.nx);
    for (int q = 0; q < kQ; q++) for (int j = j0; j < j1; j++) {
      const size_t k = w.cell(0, j), l = size_t(j) * (nx + 1);
      const double *__restrict F = &w.F[q][l], *__restrict G = &w.G[q][k], *__restrict p = &w.p[k], *__restrict a = q == 1 ? &w.ax[l] : &w.ay[l], *__restrict b = q == 1 ? &w.bx[k] : &w.by[k];
      double *__restrict U = &w.U[q][k], *__restrict Ua = &w.Ua[q][k];
      const double push = q == 1 || q == 2 ? 1 : 0;
#pragma GCC ivdep
      for (size_t i = 0; i < nx; i++) {
        const double d = dt * (F[i] - F[i + 1] + G[i] - G[i + nx] + push * p[i] * (a[i + 1] - a[i] + b[i + nx] - b[i]));
        if (second) U[i] = 0.5 * (U[i] + Ua[i] + d); else Ua[i] = U[i] + d;
      }
    }
  }
  double limit(int j0, int j1, double cfl) const {  // s
    double worst = 1e-9;
    const size_t nx = size_t(w.nx);
    for (int j = j0; j < j1; j++) {
      const size_t k0 = w.cell(0, j), l0 = size_t(j) * (nx + 1);
      const double *__restrict ax = &w.ax[l0], *__restrict ay = &w.ay[l0], *__restrict bx = &w.bx[k0], *__restrict by = &w.by[k0], *__restrict u = &w.u[k0], *__restrict v = &w.v[k0], *__restrict p = &w.p[k0], *__restrict r = &w.r[k0], *__restrict g = &w.c[k0], *__restrict V = &w.V0[k0];
      const char* t = thin.data();
#pragma GCC ivdep
      for (size_t i = 0; i < nx; i++) {
        const double c = std::sqrt(g[i] * p[i] / r[i]), Ax = 0.5 * (ax[i] + ax[i + 1]), Ay = 0.5 * (ay[i] + ay[i + 1]), Bx = 0.5 * (bx[i] + bx[i + nx]), By = 0.5 * (by[i] + by[i + nx]);
        const double most = std::sqrt(std::max(ax[i] * ax[i] + ay[i] * ay[i], ax[i + 1] * ax[i + 1] + ay[i + 1] * ay[i + 1]));
        const double x = (std::fabs(u[i] * Ax + v[i] * Ay) + c * most + (t[i] ? 0.0 : std::fabs(u[i] * Bx + v[i] * By) + c * std::sqrt(Bx * Bx + By * By))) / V[i];
        worst = x > worst ? x : worst;
      }
    }
    return cfl / worst;
  }
  // Twice as many rows, or half as many. Both keep every amount exactly.
  void rows(int ny, double deg) {
    Work o = std::move(w);
    w = Work(); w.d = o.d; w.dn = o.dn; w.h0 = o.h0; w.h1 = o.h1; w.side = o.side;
    w.size(o.nx, ny);
    m_.nodes(deg, w.nx, ny, w.X0.data(), w.Y0.data());
    for (int j = 0; j < ny; j++) for (int i = 0; i < w.nx; i++) w.V0[w.cell(i, j)] = volume(w.X0, w.Y0, i, j);
    for (int j = 0; j < ny; j++) for (int i = 0; i < w.nx; i++) {
      const size_t k = w.cell(i, j);
      if (ny > o.ny) { const size_t s = o.cell(i, j / 2), a = w.cell(i, j & ~1), b = w.cell(i, j | 1); const double f = w.V0[k] / (w.V0[a] + w.V0[b]); for (int q = 0; q < kQ; q++) w.U[q][k] = f * o.U[q][s]; w.T[k] = o.T[s]; }
      else { const size_t a = o.cell(i, 2 * j), b = o.cell(i, 2 * j + 1); for (int q = 0; q < kQ; q++) w.U[q][k] = o.U[q][a] + o.U[q][b]; w.T[k] = 0.5 * (o.T[a] + o.T[b]); }
    }
  }
};
}  // namespace

double uniform_flow_error(const SectionMesh& m, int nx, int ny, double from, double turn, double rpm, double u, double v, int threads) {
  Solver s(m, threads); Work& w = s.w;
  for (int i = 0; i < kNT; i++) { s.gas.e[0][i] = s.gas.e[1][i] = 717.5 * (kT0 + kDT * i); s.gas.Rb[i] = 287; }
  w.size(nx, ny); m.nodes(from, nx, ny, w.X0.data(), w.Y0.data()); s.columns();
  const double T = 400, p = 3e5, r = p / (287 * T), e = s.gas.energy(T, 0.3);
  s.far = {r, u, v, p, 0.3, 0.6}; s.far_e = e; s.open_box = true;
  for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
    const size_t k = w.cell(i, j); const double M = r * (w.V0[k] = s.volume(w.X0, w.Y0, i, j));
    const double q[kQ] = {M, M * u, M * v, M * (e + 0.5 * (u * u + v * v)), 0.3 * M, 0.6 * M};
    for (int n = 0; n < kQ; n++) w.U[n][k] = q[n];
    w.T[k] = T;
  }
  double deg = from; const double om = rpm * 6;
  s.find_thin();
  s.primitives(w.U, w.V0, 0, ny);
  w.X1 = w.X0; w.Y1 = w.Y0; s.faces(0, ny, true);
  while (deg < from + turn) {
    const double dt = std::min(s.limit(0, ny, 0.8), 0.5 / om);
    m.nodes(deg + om * dt, nx, ny, w.X1.data(), w.Y1.data());
    s.crew.run([&](int me) {
      const auto [a, b] = s.crew.part(me, ny); const bool top = me == s.crew.size() - 1;
      s.faces(a, b, top); s.crew.wait();
      s.fluxes(a, b, top, dt); s.crew.wait();
      s.advance(a, b, dt, false);
      s.crew.wait();
      s.primitives(w.Ua, w.V1, a, b); s.crew.wait();
      s.fluxes(a, b, top, dt); s.crew.wait();
      s.advance(a, b, dt, true);
      s.crew.wait();
      s.primitives(w.U, w.V1, a, b);
    });
    std::swap(w.X0, w.X1); std::swap(w.Y0, w.Y1); std::swap(w.V0, w.V1); deg += om * dt;
  }
  double worst = 0;
  const double size = std::max(std::hypot(u, v), 1.0);
  for (size_t k = 0; k < w.r.size(); k++) worst = std::max({worst, std::fabs(w.r[k] / r - 1), std::fabs(w.p[k] / p - 1), std::fabs(w.u[k] - u) / size, std::fabs(w.v[k] - v) / size, std::fabs(w.T[k] / T - 1), std::fabs(w.y[k] - 0.3)});
  return worst;
}

GasOptions field_mesh(const EngineSpec& s, double rpm) {
  // Work grows with the cube of the cells across and falls with speed, as a slow cycle has more time steps. 48 by 24 at 4,000 rpm
  // takes about 7 s on 4 threads of the i7-13620H this was written on, 96 by 12 of a rotor 20 s. This aims at half a minute.
  GasOptions o;
  const auto even = [](double x, int step) { return step * int(x / step); };
  if (s.rotary()) { o.nx = std::clamp(even(5.6 * std::cbrt(rpm), 8), 64, 128); o.ny = o.nx / 8; }
  else { o.nx = std::clamp(even(4.6 * std::cbrt(rpm), 8), 40, 88); o.ny = o.nx / 2; }
  return o;
}
GasField solve_gas(const EngineSpec& spec, const Tables& tab, const WorkingChamber& ch, const Engine::Trace& t, double leak_m2, const GasOptions& o) {
  const auto began = std::chrono::steady_clock::now();
  GasField out;
  const auto* rc = dynamic_cast<const RotorChamber*>(&ch);
  if (rc) out.mesh = std::make_shared<RotorMesh>(rc->geometry()); else out.mesh = std::make_shared<PistonMesh>(static_cast<const PistonChamber&>(ch));
  const SectionMesh& mesh = *out.mesh;
  const bool rot = rc != nullptr;
  const double cycle = mesh.cycle_deg, om = t.rpm * 6;  // degrees per second
  Solver s(mesh, o.threads); Work& w = s.w;
  s.thin_share = rot ? 0.2 : 0.05;
  // ---- gas ----
  const GasModel gm(std::max(t.phi, 0.3));
  const double Z = t.phi * kStoichFuelAir / (1 + t.phi * kStoichFuelAir);
  const auto fresh = gm.mix(Z, 0), burnt = gm.mix(0, 1);
  BurnedTable::Slice slice; tab.burned.slice(t.phi, slice);
  s.gas.R0 = fresh.R;
  double table_p = 0;
  auto burned_at = [&](double p) {  // with the splitting of hot molecules at this pressure, from 1500 K on
    if (std::fabs(p / std::max(table_p, 1.0) - 1) < 0.02) return;
    table_p = p;
    for (int i = 0; i < kNT; i++) {
      const double T = kT0 + kDT * i, f = std::clamp((T - 1500) / 300, 0.0, 1.0);
      double e = burnt.energy(T), R = burnt.R;
      if (f > 0) { const auto b = slice.state(T, p); e += f * (b.u - e); R += f * (b.R - R); }
      s.gas.e[1][i] = e; s.gas.Rb[i] = R;
    }
  };
  for (int i = 0; i < kNT; i++) s.gas.e[0][i] = fresh.energy(kT0 + kDT * i);
  // ---- start ----
  double deg = o.from_deg >= 0 ? o.from_deg : t.evo_deg;
  const double end = deg + (o.turn_deg > 0 ? o.turn_deg : 1.25 * cycle), first = end - cycle;
  auto want_rows = [&](double d) {  // more rows while the chamber is tall
    const double V = mesh.volume(d), tall = rot ? V / (rc->geometry().b_m * std::sqrt(3.0) * rc->geometry().R_m) : V / static_cast<const PistonChamber&>(ch).geometry().area();
    return tall > (rot ? 0.018 : 0.030) ? 2 * o.ny : o.ny;
  };
  const Engine::Trace::Row r0 = t.at(deg);
  burned_at(r0.p);
  w.size(o.nx, want_rows(deg)); mesh.nodes(deg, w.nx, w.ny, w.X0.data(), w.Y0.data()); s.columns();
  std::vector<double> X2 = w.X0, Y2 = w.Y0; mesh.nodes(deg + 0.01, w.nx, w.ny, X2.data(), Y2.data());
  const double y0 = r0.burned > 0.5 || !o.burn ? (o.burn ? 1.0 : t.yb_fresh) : t.yb_fresh;
  for (int j = 0; j < w.ny; j++) for (int i = 0; i < w.nx; i++) {
    const size_t k = w.cell(i, j), a = w.node(i, j); w.V0[k] = s.volume(w.X0, w.Y0, i, j);
    const double T = r0.T, r = r0.p / (s.gas.R(T, y0) * T), M = r * w.V0[k], u = (X2[a] - w.X0[a]) / 0.01 * om, v = (Y2[a] - w.Y0[a]) / 0.01 * om;
    const double q[kQ] = {M, M * u, M * v, M * (s.gas.energy(T, y0) + 0.5 * (u * u + v * v)), M * y0, 0};
    for (int n = 0; n < kQ; n++) w.U[n][k] = q[n];
    w.T[k] = T;
  }
  const FieldPorts ports = rot ? rotor_field_ports(spec, rc->geometry()) : FieldPorts();
  double balance = 0; for (double m : w.U[0]) balance += m;  // what should be there
  // gas in the gaps round the piston's edge, or along the seals: at the temperature of the metal
  const double Vcr = o.flows ? ch.crevice() : 0, Tcr = 430;
  double crev = Vcr * r0.p / (s.gas.R(Tcr, y0) * Tcr), crev_y = y0;
  bool lit[2] = {false, false}; double S2 = 0;
  const double split = rot ? spec.split_deg : 0;
  const int cols = o.nx, bands = 24;
  std::vector<double> hs[3], hT[3]; for (int k = 0; k < 3; k++) { hs[k].assign(size_t(k == 2 ? bands : k == 1 && rot ? GasField::kAround : cols), 0); hT[k] = hs[k]; }
  // Solve's coefficient belongs to the mean temperature of the chamber, but the cells at a wall are cooler than that. So all of
  // them count as warmer by the difference between the mean gas and the mean of what touches the walls, one step old.
  struct Sum { double V = 0, VT = 0, A = 0, AT = 0; char pad[32]; };
  std::vector<Sum> sums(size_t(o.threads));
  double hot_time = 0, now_h = 0, warmer = 0; bool hot = false;
  const double stroke = rot ? 0 : static_cast<const PistonChamber&>(ch).geometry().stroke_m;
  out.frame.resize(size_t(o.frames)); out.mean.resize(size_t(2 * cycle));
  double dt = 1e-9, next_mean = std::ceil(2 * first) / 2;
  int next_frame = int(std::ceil(first / cycle * o.frames - 1e-9));
  std::vector<double> gx, gy, diff[5];
  bool finished = false, failed = false, stopped = false;
  double p_mean = r0.p;

  // ---- everything that isn't flow across faces: one thread ----
  auto put = [&](size_t k, double dm, double T, double y, double u, double v) {  // gas from outside, with its enthalpy and its speed's energy
    const double H = s.gas.energy(T, y) + s.gas.R(T, y) * T;
    w.U[0][k] += dm; w.U[1][k] += dm * u; w.U[2][k] += dm * v; w.U[3][k] += dm * H; w.U[4][k] += dm * y;
    balance += dm;
  };
  auto draw = [&](size_t k, double dm) {  // gas out of a cell
    dm = std::min(dm, 0.25 * w.U[0][k]);
    const double f = dm / w.U[0][k], e = dm * w.p[k] / w.r[k];
    for (int q = 0; q < kQ; q++) w.U[q][k] *= 1 - f;
    w.U[3][k] -= e; balance -= dm;
    return dm;
  };
  auto through = [&](size_t k, double A, double p0, double T0, double y, double p_out, double dx, double dy, double h, bool area_is_seal = false) {  // a hole between a cell and gas at rest; the jet points along (dx, dy)
    if (A <= 0) return;
    const double p = area_is_seal ? w.p[k] : p_mean;  // areas of ports are measured against the pressure of the whole chamber
    if (p0 > p) {
      const double R = s.gas.R(T0, y), cv = (s.gas.energy(T0 + 10, y) - s.gas.energy(T0 - 10, y)) / 20, g = 1 + R / cv;
      const double dm = std::min(A * p0 / std::sqrt(R * T0) * nozzle_psi(p / p0, nozzle_gamma(g)) * h, 0.25 * w.U[0][k]);
      const double c = std::sqrt(g * R * T0 * 2 / (g + 1)), sp = std::min(std::sqrt(2 * g / (g - 1) * R * T0 * (1 - std::pow(p / p0, (g - 1) / g))), c);
      put(k, dm, T0, y, sp * dx, sp * dy);
    } else draw(k, A * p / std::sqrt(p / w.r[k]) * nozzle_psi(std::min(p_out / p, 1.0), nozzle_gamma(w.c[k])) * h);
  };
  struct Opening { size_t k; double share, dx, dy; };
  std::vector<Opening> hole;
  auto flows = [&](double h) {
    const auto r = t.at(deg);
    if (!rot) {
      // The gas comes past the rim of a valve's head, so the open columns lie at the edges of the head and the jets lean away
      // from it, 45 degrees like the seat.
      const double R = 0.5 * static_cast<const PistonChamber&>(ch).geometry().bore_m;
      for (int side = 0; side < 2; side++) {
        const auto& q = side ? r.ex : r.in[0];
        if (q.area <= 0) continue;
        hole.clear();
        const double mid = (side ? 0.47 : -0.47) * R, half = 0.36 * R, dx = 2 * R / cols;
        for (int i = 0; i < cols; i++) {
          const double x = -R + (i + 0.5) * dx, d = std::fabs(x - mid);
          if (d < half - 2.2 * dx || d > half + 0.3 * dx) continue;
          hole.push_back({w.cell(i, w.ny - 1), w.dn[size_t(i)], x < mid ? -0.707 : 0.707, -0.707});
        }
        double sum = 0; for (auto& a : hole) sum += a.share;
        for (auto& a : hole) through(a.k, q.area * a.share / sum, q.p0, q.T0, q.yb, q.p, a.dx, a.dy, h);
      }
    } else {
      const RotorGeometry& g = rc->geometry(); const double th = deg * kDeg - 3 * kPi; const Point c = g.centre(th);
      auto cells_at = [&](const std::vector<Point>& pts) {  // side ports: the cells over the hole. The gas comes in at right angles to the section
        hole.clear();
        for (auto& q : pts) {
          double psi = std::atan2(q.y - c.y, q.x - c.x) - g.rotor_angle(th); psi -= 2 * kPi * std::floor(psi / (2 * kPi));
          const double sp = (psi - RotorMesh::kEnd) / (2 * kPi / 3 - 2 * RotorMesh::kEnd) * cols; if (sp < 0 || sp >= cols) continue;
          const int i = cols - 1 - int(sp); const size_t a = w.node(i, 0), b = w.node(i, w.ny);
          const double lo = std::hypot(w.X0[a] - c.x, w.Y0[a] - c.y), hi = std::hypot(w.X0[b] - c.x, w.Y0[b] - c.y), f = (std::hypot(q.x - c.x, q.y - c.y) - lo) / (hi - lo);
          if (f >= 0 && f < 1) hole.push_back({w.cell(i, int(f * w.ny)), 1, 0, 0});
        }
      };
      auto cells_round = [&](double at, double half) {  // a hole in the housing
        hole.clear();
        for (int i = 0; i < cols; i++) {
          const size_t a = w.node(i, w.ny), b = a + 1; const double x = 0.5 * (w.X0[a] + w.X0[b]), y = 0.5 * (w.Y0[a] + w.Y0[b]);
          // the apex angle of housing() at a point differs from its direction from the middle; close enough to place a hole
          const double d = std::remainder(std::atan2(y, x) - std::atan2(g.housing(at).y, g.housing(at).x), 2 * kPi);
          if (std::fabs(d) > half) continue;
          const double L = std::hypot(w.X0[b] - w.X0[a], w.Y0[b] - w.Y0[a]);
          hole.push_back({w.cell(i, w.ny - 1), L, (w.Y0[b] - w.Y0[a]) / L, -(w.X0[b] - w.X0[a]) / L});
        }
        for (auto& a : hole) { const Point m{w.X0[w.node(int(a.k % size_t(cols)), w.ny)], w.Y0[w.node(int(a.k % size_t(cols)), w.ny)]}; if (a.dx * m.x + a.dy * m.y > 0) { a.dx = -a.dx; a.dy = -a.dy; } }
      };
      auto open = [&](const Engine::Trace::Port& q) { double sum = 0; for (auto& a : hole) sum += a.share; for (auto& a : hole) through(a.k, q.area * a.share / sum, q.p0, q.T0, q.yb, q.p, a.dx, a.dy, h); };
      for (size_t n = 0; n < r.in.size(); n++) if (r.in[n].area > 0) { if (!ports.side_in[n].empty()) cells_at(ports.side_in[n]); else cells_round(ports.round_in, ports.round_in_half); open(r.in[n]); }
      if (r.ex.area > 0) { if (!ports.side_ex.empty()) cells_at(ports.side_ex); else cells_round(ports.round_ex, ports.round_ex_half); open(r.ex); }
      // apex seals: the chambers ahead and behind are the same chamber, a turn earlier or later in its cycle
      for (int e = 0; e < 2; e++) {
        const auto n = t.at(deg + (e ? -360 : 360));
        for (int j = 0; j < w.ny; j++) through(w.cell(e ? cols - 1 : 0, j), leak_m2 / w.ny, n.p, n.T, n.burned > 0.5 ? 1.0 : r.in[0].yb, n.p, 0, 0, h, true);
      }
      double Mt = 0; for (double m : w.U[0]) Mt += m;  // side seals, to the case, from everywhere alike
      if (p_mean > 101325) { const double x = std::min(0.3 * leak_m2 * p_mean / std::sqrt(p_mean / (Mt / mesh.volume(deg))) * nozzle_psi(101325 / p_mean, nozzle_gamma(1.33)) * h / Mt, 0.01); for (size_t k = 0; k < w.r.size(); k++) draw(k, x * w.U[0][k]); }
    }
    if (Vcr > 0) {
      // The crevices fill and empty with the pressure, over the edge of the piston or the ends of the slot: the mean one. With the
      // pressure of a cell they pump with every sound wave, and each stroke takes hot gas in and gives cold gas back.
      const double p = p_mean, mt = p * Vcr / (s.gas.R(Tcr, crev_y) * Tcr);
      double dm = std::clamp(mt - crev, -0.2 * crev, 0.05 * crev + 1e-12);
      double Vs = 0; const int n = std::max(cols / 12, 2);
      auto edge = [&](auto f) { for (int i = 0; i < cols; i++) if (i < n || i >= cols - n) for (int j = 0; j < 2; j++) f(w.cell(i, j)); };
      edge([&](size_t k) { Vs += w.U[0][k]; });
      if (dm > 0) edge([&](size_t k) { const double y = w.y[k], d = draw(k, dm * w.U[0][k] / Vs); crev_y = (crev_y * crev + y * d) / (crev + d); crev += d; });
      else edge([&](size_t k) { const double d = -dm * w.U[0][k] / Vs; put(k, d, Tcr, crev_y, w.u[k], w.v[k]); crev -= d; });
    }
  };
  auto kernel = [&](double x, double y, double kg) {  // turns the cells nearest to a plug into burned gas, kg in all
    std::vector<std::pair<double, size_t>> near;
    for (int j = 0; j < w.ny; j++) for (int i = 0; i < cols; i++) { const size_t a = w.node(i, j), b = w.node(i + 1, j + 1); near.push_back({std::hypot(0.5 * (w.X0[a] + w.X0[b]) - x, 0.5 * (w.Y0[a] + w.Y0[b]) - y), w.cell(i, j)}); }
    std::sort(near.begin(), near.end());
    for (auto& [d, k] : near) {
      if (kg <= 0) break;
      const double take = std::min(kg, w.U[0][k] - w.U[5][k]);
      const double f = take / std::max(w.U[0][k] - w.U[5][k], 1e-30);
      w.U[4][k] += f * (w.U[0][k] - w.U[4][k]); w.U[5][k] += take; kg -= take;
    }
  };
  // gradients of the flame and turbulent mixing across faces, in rows
  auto grad = [&](int j0, int j1) {
    for (int j = j0; j < j1; j++) for (int i = 0; i < cols; i++) {
      const size_t k = w.cell(i, j), l = i ? k - 1 : k, r = i + 1 < cols ? k + 1 : k, d = j ? k - size_t(cols) : k, u = j + 1 < w.ny ? k + size_t(cols) : k;
      const size_t a = w.node(i, j), b = a + 1, e = w.node(i, j + 1), f = e + 1;
      const double xi = 0.5 * (w.X0[b] + w.X0[f] - w.X0[a] - w.X0[e]), yi = 0.5 * (w.Y0[b] + w.Y0[f] - w.Y0[a] - w.Y0[e]), xj = 0.5 * (w.X0[e] + w.X0[f] - w.X0[a] - w.X0[b]), yj = 0.5 * (w.Y0[e] + w.Y0[f] - w.Y0[a] - w.Y0[b]);
      const double J = std::max(xi * yj - xj * yi, 1e-14), gi = (w.g[r] - w.g[l]) * (l != k && r != k ? 0.5 : 1), gj = (w.g[u] - w.g[d]) * (d != k && u != k ? 0.5 : 1);
      gx[k] = (gi * yj - gj * yi) / J; gy[k] = (gj * xi - gi * xj) / J;
    }
  };
  auto step_alone = [&](double h) {
    const auto r = t.at(deg);
    p_mean = 0; double Vt = 0, Mt = 0, Tm = 0, burned = 0;
    for (size_t k = 0; k < w.r.size(); k++) { p_mean += w.p[k] * w.V0[k]; Vt += w.V0[k]; Mt += w.U[0][k]; Tm += w.U[0][k] * w.T[k]; burned += w.U[5][k]; }
    p_mean /= Vt; Tm /= Mt;
    if (broken(p_mean) || p_mean < 1e3 || p_mean > 1e8) { failed = true; return; }
    burned_at(p_mean);
    // ---- records ----
    while (deg >= next_mean - 1e-9 && next_mean < end - 1e-6) { const size_t n = size_t(std::lround(2 * std::fmod(next_mean, cycle))) % out.mean.size(); out.mean[n] = {0.5 * double(n), p_mean, Tm, Mt + crev, burned / Mt}; next_mean += 0.5; }
    while (deg >= next_frame * cycle / o.frames - 1e-9 && next_frame * cycle / o.frames < end - 1e-6) {
      GasFrame& f = out.frame[size_t(next_frame % o.frames)];
      f.deg = (next_frame % o.frames) * cycle / o.frames; f.nx = cols; f.ny = w.ny;
      auto copy = [&](std::vector<float>& to, const std::vector<double>& from) { to.resize(from.size()); for (size_t k = 0; k < from.size(); k++) to[k] = float(from[k]); };
      copy(f.T, w.T); copy(f.p, w.p); copy(f.u, w.u); copy(f.v, w.v); copy(f.burned, w.g);
      next_frame++;
    }
    if (o.done) o.done->store(std::clamp((deg - (end - (o.turn_deg > 0 ? o.turn_deg : 1.25 * cycle))) / (o.turn_deg > 0 ? o.turn_deg : 1.25 * cycle), 0.0, 1.0));
    if (o.stop && o.stop->load()) { stopped = true; return; }
    if (o.flows) flows(h);
    // ---- flame ----
    const double local = std::fmod(deg, cycle);
    if (o.burn && r.flame_m_s >= 0 && local > t.ivc_deg && local < t.evo_deg) {
      const double M = Mt;
      if (!lit[0] && local > t.spark_deg && r.burned > 0.01) {  // Solve hands over a kernel of 1% of the charge
        lit[0] = true; std::fill(w.U[5].begin(), w.U[5].end(), 0.0);
        if (rot) { const Point q = rc->geometry().housing(100 * kDeg); kernel(q.x, q.y, 0.01 * M); } else kernel(0, 1, 0.01 * M);
      }
      if (rot && lit[0] && !lit[1] && split > 0 && local > t.spark_deg + split + 3) { lit[1] = true; const Point q = rc->geometry().housing(72 * kDeg); kernel(q.x, q.y, 0.003 * M); }
    }
    hot = o.walls && deg >= first; now_h = r.h;
    if (hot) hot_time += h;
    { Sum all; for (auto& q : sums) { all.V += q.V; all.VT += q.VT; all.A += q.A; all.AT += q.AT; } warmer = all.V > 0 ? all.VT / all.V - all.AT / all.A : 0; }
    if (hot && rot) {  // the housing by direction: whichever column lies there now
      auto dir = [&](int i) { const size_t n = w.node(i, w.ny); return std::atan2(w.Y0[n], w.X0[n]); };
      double from = dir(cols);  // the trailing end; directions grow from there to the leading one
      int i = cols;
      const double part = 2 * kPi / GasField::kAround; const int b0 = int(std::ceil((from + 2 * kPi) / part - 0.5));
      double reach = from;
      for (int b = b0; b < b0 + GasField::kAround; b++) {
        const double a = (b + 0.5) * part - 2 * kPi;
        while (i > 0 && reach <= a) { i--; double d = dir(i) - std::fmod(reach, 2 * kPi); while (d < -kPi) d += 2 * kPi; while (d > kPi) d -= 2 * kPi; reach += d; }
        if (reach <= a) break;
        const size_t to = size_t(b % GasField::kAround); hs[1][to] += r.h * h; hT[1][to] += r.h * (w.T[w.cell(i, w.ny - 1)] + warmer) * h;
      }
    }
    if (hot && !rot) for (int b = 0; b < bands; b++) {  // the liner by height, from the gas in the outer columns
      const double yb = -stroke * (b + 0.5) / bands; double T = 0; int n = 0;
      for (int i : {1, cols - 2}) { const double lo = w.Y0[w.node(i, 0)], hi = w.Y0[w.node(i, w.ny)]; if (yb > lo && yb < hi) { T += w.T[w.cell(i, int((yb - lo) / (hi - lo) * w.ny))]; n++; } }
      if (n) { hs[2][size_t(b)] += r.h * h; hT[2][size_t(b)] += r.h * (T / n + warmer) * h; }
    }
  };
  // ---- heat and friction at the walls, row by row ----
  auto losses = [&](int me, int j0, int j1, double h) {
    const double xs = now_h; Sum sum;
    for (int j = j0; j < j1; j++) for (int i = 0; i < cols; i++) {
      const size_t k = w.cell(i, j), n = w.node(i, j), m = w.node(i, j + 1);
      const double dn = w.dn[size_t(i)], Tt = rot && w.Y0[n] <= 0 ? t.wall.K[2] : t.wall.K[0];
      double A, AT;  // m2, and m2 times the metal's temperature
      if (rot) { A = 2 * w.V0[k] / w.d[0]; AT = A * Tt; }
      else { const double H = 0.5 * (w.Y0[m] + w.Y0[m + 1] - w.Y0[n] - w.Y0[n + 1]); A = w.side[size_t(i)] * H; AT = A * t.wall.K[2]; }
      auto face = [&](size_t a, double Tw) { const double x = w.X0[a + 1] - w.X0[a], y = w.Y0[a + 1] - w.Y0[a], q = dn * std::sqrt(x * x + y * y); A += q; AT += q * Tw; };
      if (j == 0) { face(n, t.wall.K[1]); if (hot) { hs[0][size_t(i)] += xs * h; hT[0][size_t(i)] += xs * (w.T[k] + warmer) * h; } }
      if (j == w.ny - 1) { face(m, Tt); if (hot && !rot) { hs[1][size_t(i)] += xs * h; hT[1][size_t(i)] += xs * (w.T[k] + warmer) * h; } }
      const double M = w.U[0][k], x = xs * A * h / (M * w.cv[k]), sp = std::sqrt(w.u[k] * w.u[k] + w.v[k] * w.v[k]);
      w.U[3][k] -= x / (1 + x) * M * w.cv[k] * (w.T[k] + warmer - AT / A);
      sum.V += w.V0[k]; sum.VT += w.V0[k] * w.T[k]; sum.A += A; sum.AT += A * w.T[k];
      const double drag = 1 / (1 + 0.005 * sp * A * h / w.V0[k]);  // friction factor of a rough turbulent layer. Estimate. The lost motion stays as heat: the total energy is kept
      w.U[1][k] *= drag; w.U[2][k] *= drag;
    }
    sums[size_t(me)] = sum;
  };

  mesh.nodes(deg, w.nx, w.ny, w.X1.data(), w.Y1.data()); s.find_thin(); s.primitives(w.U, w.V0, 0, w.ny); s.faces(0, w.ny, true);
  gx.assign(w.r.size(), 0); gy = gx;
  std::vector<double> least(size_t(o.threads), 1), front(size_t(o.threads), 0);
  double flame_rate = 0, r_fresh = 1, nu = 0;
  int since_rows = 0;
  s.crew.run([&](int me) {
    if (o.on_thread) o.on_thread();
    const bool boss = me == 0, top = me == s.crew.size() - 1;
    for (;;) {
      int ny = w.ny; auto [a, b] = s.crew.part(me, ny); const auto [ca, cb] = s.crew.part(me, cols);
      least[size_t(me)] = s.limit(a, b, 0.8);
      s.crew.wait();
      if (boss) {
        dt = 1e9; for (double x : least) dt = std::min(dt, x);
        dt = std::min({dt, 0.25 / om, (end - deg) / om + 1e-12});
        const auto r = t.at(deg);
        nu = o.mix ? 0.047 * r.u_prime : 0;   // m/s, times the height of the column: sqrt(k) times a mixing length of 0.07 of the height (as for a duct)
        if (nu > 0) {                         // the explicit step for mixing
          double lim = 1e9;
          for (int i = 0; i < cols; i++) { if (s.thin[size_t(i)]) continue; const double H = std::hypot(w.X0[w.node(i, ny)] - w.X0[w.node(i, 0)], w.Y0[w.node(i, ny)] - w.Y0[w.node(i, 0)]), d = std::min(H / ny, 1.0); lim = std::min(lim, 0.2 * d * d / (nu * H)); }
          dt = std::min(dt, std::max(lim, 0.3 * dt)); if (lim < dt) nu *= lim / dt;
        }
        mesh.nodes(deg + om * dt, w.nx, ny, w.X1.data(), w.Y1.data());
        s.find_thin();
      }
      s.crew.wait();
      s.faces(a, b, top); s.crew.wait();
      s.fluxes(a, b, top, dt); s.crew.wait();
      s.advance(a, b, dt, false);
      s.crew.wait();
      s.level(w.Ua, w.V1, ca, cb, dt, false); s.crew.wait();
      s.primitives(w.Ua, w.V1, a, b); s.crew.wait();
      s.fluxes(a, b, top, dt); s.crew.wait();
      s.advance(a, b, dt, true);
      s.crew.wait();
      s.level(w.U, w.V1, ca, cb, dt, true); s.crew.wait();
      if (boss) { std::swap(w.X0, w.X1); std::swap(w.Y0, w.Y1); std::swap(w.V0, w.V1); deg += om * dt; out.steps++; }
      s.crew.wait();
      s.primitives(w.U, w.V0, a, b); s.crew.wait();
      // ---- turbulent mixing, across the faces of this thread's rows; the flux arrays are free to use again ----
      if (nu > 0) {
        auto cross = [&](size_t k, size_t n, double Ax, double Ay, double H, double* f[kQ], size_t to) {
          const double A2 = Ax * Ax + Ay * Ay, V = 0.5 * (w.V0[k] + w.V0[n]), D = nu * H * 0.5 * (w.r[k] + w.r[n]) * A2 / V * dt;  // kg
          const double cp = 0.5 * (w.cv[k] * w.c[k] + w.cv[n] * w.c[n]);
          f[1][to] = D * (w.u[n] - w.u[k]); f[2][to] = D * (w.v[n] - w.v[k]);
          const double dT = w.T[n] - w.T[k], dy = w.y[n] - w.y[k], Tm = 0.5 * (w.T[k] + w.T[n]);
          f[3][to] = 1.1 * D * (cp * dT + dy * (0.5 * (w.de[k] + w.de[n]) + (s.gas.Rb[60] - s.gas.R0) * Tm)) + D * 0.5 * (w.u[n] * w.u[n] + w.v[n] * w.v[n] - w.u[k] * w.u[k] - w.v[k] * w.v[k]);
          f[4][to] = 1.1 * D * dy; f[5][to] = 1.1 * D * (w.g[n] - w.g[k]); f[0][to] = 0;
        };
        double *f[kQ], *g[kQ]; for (int q = 0; q < kQ; q++) { f[q] = w.F[q].data(); g[q] = w.G[q].data(); }
        auto tall = [&](int i) { return std::hypot(w.X0[w.node(i, ny)] - w.X0[w.node(i, 0)], w.Y0[w.node(i, ny)] - w.Y0[w.node(i, 0)]); };
        for (int j = a; j < b; j++) for (int i = 0; i <= cols; i++) { const size_t to = size_t(j) * size_t(cols + 1) + size_t(i); if (i == 0 || i == cols) { for (int q = 0; q < kQ; q++) f[q][to] = 0; continue; } cross(w.cell(i - 1, j), w.cell(i, j), w.ax[to], w.ay[to], tall(i), f, to); }
        for (int j = a; j < b + (top ? 1 : 0); j++) for (int i = 0; i < cols; i++) { const size_t to = w.cell(i, 0) + size_t(j) * size_t(cols); if (j == 0 || j == ny || s.thin[size_t(i)]) { for (int q = 0; q < kQ; q++) g[q][to] = 0; continue; } cross(w.cell(i, j - 1), w.cell(i, j), w.bx[to], w.by[to], tall(i), g, to); }
        s.crew.wait();
        for (int q = 1; q < kQ; q++) for (int j = a; j < b; j++) for (int i = 0; i < cols; i++) { const size_t k = w.cell(i, j), l = size_t(j) * size_t(cols + 1) + size_t(i); w.U[q][k] += w.F[q][l + 1] - w.F[q][l] + w.G[q][k + size_t(cols)] - w.G[q][k]; }
        s.crew.wait();
      }
      // ---- flame ----
      if (o.burn && lit[0]) {
        grad(a, b);
        double A = 0; for (size_t k = w.cell(0, a); k < w.cell(0, b); k++) A += std::sqrt(gx[k] * gx[k] + gy[k] * gy[k]) * w.V0[k];
        front[size_t(me)] = A; s.crew.wait();
        if (boss) {
          const auto r = t.at(deg); double A2 = 0, Vb = 0, V = 0; for (double x : front) A2 += x;
          r_fresh = p_mean / (s.gas.R(r.T_u, t.yb_fresh) * r.T_u);
          const double tau = std::max(r.T_b / r.T_u, 1.0);  // burned gas takes this much more room, so a cell half burned by mass is mostly burned by volume
          for (size_t k = 0; k < w.r.size(); k++) { V += w.V0[k]; Vb += w.V0[k] * w.g[k] * tau / (1 + w.g[k] * (tau - 1)); }
          flame_rate = r.flame_m_s > 0 ? S2 = r.flame_m_s : S2;
          // In the real chamber the flame starts as a ball; in the section it is as deep as the chamber at once. The speed is the
          // zone model's, scaled by that model's front over this one at the same burned volume, both as the front that a speed acts on.
          WorkingChamber::Flame f = r.flame; const double at = std::fmod(deg, cycle) * kDeg, ball = ch.front(f, Vb, V, ch.position(V, at), r.v_u);
          flame_rate *= std::clamp(ball / std::max(A2, 1e-9), 0.1, 2.0);
          const double local = std::fmod(deg, cycle); if (local > t.evo_deg || local < t.ivc_deg) { flame_rate = 0; lit[0] = lit[1] = false; }
        }
        s.crew.wait();
        for (size_t k = w.cell(0, a); k < w.cell(0, b); k++) {
          const double M = w.U[0][k], g = w.U[5][k] / M; if (g >= 1) continue;
          const double gain = std::min(dt * flame_rate * r_fresh / w.r[k] * std::sqrt(gx[k] * gx[k] + gy[k] * gy[k]), 1 - g);
          w.U[5][k] += gain * M; w.U[4][k] += (M - w.U[4][k]) * gain / std::max(1 - g, 1e-12);
        }
        s.crew.wait();
      }
      if (boss) {
        step_alone(dt);
        finished = failed || stopped || deg >= end - 1e-9;
        if (!finished && ++since_rows > 50) { const int want = want_rows(std::fmod(deg, cycle)); if (want != w.ny) { s.rows(want, deg); w.X1 = w.X0; w.Y1 = w.Y0; gx.assign(w.r.size(), 0); gy = gx; since_rows = 0; } }
      }
      s.crew.wait();
      std::tie(a, b) = s.crew.part(me, w.ny);
      if (since_rows == 0) { s.primitives(w.U, w.V0, a, b); s.crew.wait(); }
      if (o.walls) losses(me, a, b, dt);
      s.primitives(w.U, w.V0, a, b); s.crew.wait();
      if (since_rows == 0) { s.faces(a, b, top); s.crew.wait(); }
      if (finished) break;
    }
  });
  if (stopped) throw std::runtime_error("stopped");
  if (failed) throw std::runtime_error("the gas field came apart at " + std::to_string(int(deg)) + " degrees");
  double M = 0; for (double m : w.U[0]) M += m;
  out.mass_error = std::fabs(M - balance) / balance;
  for (int k = 0; k < 3; k++) {
    auto &h = k == 0 ? out.h_low : k == 1 ? out.h_top : out.h_side, &T = k == 0 ? out.T_low : k == 1 ? out.T_top : out.T_side;
    h = hs[k]; T = hT[k];
    for (size_t i = 0; i < h.size(); i++) { T[i] = h[i] > 0 ? T[i] / h[i] : 400; h[i] /= std::max(hot_time, 1e-12); }
  }
  out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
  return out;
}
}  // namespace rl
