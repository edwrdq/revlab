#include "tables.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <thread>

namespace rl {
static constexpr unsigned kNoNitrogenOxides = 1u << NO | 1u << N;
static constexpr double kFreeze_K = 1700, kFreeze_Pa = 5e5;

Moles burned_frozen(double phi) {
  constexpr unsigned radicals = 1u << O | 1u << H | 1u << OH | 1u << HO2;
  return equilibrium_TP(fuel_air(phi), kFreeze_K, kFreeze_Pa, kNoNitrogenOxides | radicals);
}
Moles charge_moles(double phi, double f) {
  Moles a = fuel_air(phi), b = burned_frozen(phi);
  for (int k = 0; k < kSpecies; k++) a[size_t(k)] = (1 - f) * a[size_t(k)] + f * b[size_t(k)];
  return a;
}

namespace {
template <class F> void parallel(size_t n, int threads, F f) {
  std::atomic<size_t> next{0};
  std::vector<std::thread> th;
  for (int i = 0; i < threads; i++) th.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
  for (auto& t : th) t.join();
}
// Four point Lagrange weights at x inside the axis; at the ends the stencil shifts inward.
void cubic(const Axis& a, double x, int& i0, double w[4]) {
  const double s = std::clamp((x - a.x0) / a.dx, 0.0, double(a.n - 1));
  i0 = std::clamp(int(s) - 1, 0, a.n - 4);
  const double t = s - i0;
  w[0] = -(t - 1) * (t - 2) * (t - 3) / 6; w[1] = t * (t - 2) * (t - 3) / 2;
  w[2] = -t * (t - 1) * (t - 3) / 2; w[3] = t * (t - 1) * (t - 2) / 6;
}
}  // namespace

// ---- ignition ----
IgnitionTable::IgnitionTable() { lnp = {std::log(4e5), std::log(180.0 / 4.0) / 9, 10}; }
void IgnitionTable::node(size_t i, double& T, double& p, double& ph, double& f) const {
  T = 1000 / invT.at(int(i % size_t(invT.n))); i /= size_t(invT.n);
  p = std::exp(lnp.at(int(i % size_t(lnp.n)))); i /= size_t(lnp.n);
  ph = phi.at(int(i % size_t(phi.n))); i /= size_t(phi.n);
  f = res.at(int(i));
}
double IgnitionTable::solve_node(const Mechanism& m, size_t i) const {
  double T, p, ph, f;
  node(i, T, p, ph, f);
  const IgnitionResult r = ignite(m, charge_moles(ph, f), T, p, 1e4, 0, 1e-5);
  if (!r.ignited) throw std::runtime_error("ignition table: a point did not ignite");
  return std::log(r.delay_s);
}
void IgnitionTable::build(const Mechanism& m, int threads) {
  v.assign(size(), 0);
  std::atomic<bool> bad{false};
  parallel(size(), threads, [&](size_t i) { try { v[i] = float(solve_node(m, i)); } catch (const std::exception& e) { if (!bad.exchange(true)) fprintf(stderr, "point %zu: %s\n", i, e.what()); } });
  if (bad) throw std::runtime_error("ignition table: some points failed");
}
IgnitionTable::Slice IgnitionTable::slice(double ph, double f) const {
  int ip, ir; double wp[4], wr[4];
  cubic(phi, ph, ip, wp); cubic(res, f, ir, wr);
  Slice s{invT, lnp, {}};
  if (s.v.size() != size_t(invT.n) * size_t(lnp.n)) throw std::logic_error("ignition table and slice differ in size");
  const size_t n2 = s.v.size();
  for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) {
    const float w = float(wp[a] * wr[b]);
    const float* src = &v[n2 * (size_t(ip + a) + size_t(phi.n) * size_t(ir + b))];
    for (size_t i = 0; i < n2; i++) s.v[i] += w * src[i];
  }
  return s;
}
double IgnitionTable::Slice::ln_delay(double T, double p) const {
  const double x = 1000 / T, y = std::log(p);
  int i0, j0; double wx[4], wy[4];
  cubic(lnp, y, j0, wy);
  auto row = [&](int i) { double s = 0; for (int j = 0; j < 4; j++) s += wy[j] * v[size_t(i) + size_t(invT.n) * size_t(j0 + j)]; return s; };
  cubic(invT, x, i0, wx);
  double r = 0;
  for (int i = 0; i < 4; i++) r += wx[i] * row(i0 + i);
  const double x1 = invT.at(invT.n - 1);
  if (x > x1) r += (x - x1) / invT.dx * (row(invT.n - 1) - row(invT.n - 2));
  if (x < invT.x0) r += (x - invT.x0) / invT.dx * (row(1) - row(0));
  // pressure outside the table: the delay falls about as 1/p there
  const double ye = std::clamp(y, lnp.x0, lnp.at(lnp.n - 1));
  return r - (y - ye);
}
double IgnitionTable::delay_s(double T, double p, double ph, double f) const { return std::exp(slice(ph, f).ln_delay(T, p)); }

// ---- burned gas ----
BurnedTable::BurnedTable() { lnp = {std::log(0.2e5), std::log(250.0 / 0.2) / 23, 24}; }
void BurnedTable::solve(double T_K, double p, double ph, double out[kFields]) {
  const Moles n = T_K <= kFreeze_K ? burned_frozen(ph) : equilibrium_TP(fuel_air(ph), T_K, p, kNoNitrogenOxides);
  out[U] = internal_energy_J(n, T_K); out[R] = total_mol(n) * kR;
  out[XO] = n[O]; out[XO2] = n[O2]; out[XOH] = n[OH]; out[XH] = n[H]; out[XN2] = n[N2];
}
void BurnedTable::build(int threads) {
  v.assign(size() * kFields, 0);
  parallel(size_t(phi.n), threads, [&](size_t k) {
    for (int j = 0; j < lnp.n; j++) for (int i = 0; i < T.n; i++) {
      double o[kFields];
      solve(T.at(i), std::exp(lnp.at(j)), phi.at(int(k)), o);
      float* d = &v[kFields * (size_t(i) + size_t(T.n) * (size_t(j) + size_t(lnp.n) * k))];
      for (int f = 0; f < kFields; f++) d[f] = float(o[f]);
    }
  });
}
void BurnedTable::slice(double ph, Slice& s) const {
  const double q = std::clamp((ph - phi.x0) / phi.dx, 0.0, double(phi.n - 1));
  const int k = std::min(int(q), phi.n - 2);
  const size_t n = size_t(T.n) * size_t(lnp.n) * kFields;
  s.T = T; s.lnp = lnp; s.phi = ph; s.w = q - k;
  s.a = &v[n * size_t(k)]; s.b = s.a + n;
}
BurnedTable::State BurnedTable::Slice::state(double Tk, double p) const {
  const double x = (Tk - T.x0) / T.dx, y = (std::log(p) - lnp.x0) / lnp.dx;
  const int i = std::clamp(int(x), 0, T.n - 2), j = std::clamp(int(y), 0, lnp.n - 2);
  const double fx = x - i, fy = std::clamp(y - j, 0.0, 1.0);  // temperature continues in a straight line, pressure is held
  const size_t at = kFields * (size_t(i) + size_t(T.n) * size_t(j)), up = kFields * size_t(T.n);
  State s;
  auto two = [&](size_t f, double& val, double& dT, double& dp) {
    auto node = [&](size_t k) { return double(a[k + f]) + w * (double(b[k + f]) - double(a[k + f])); };
    const double a0 = node(at), a1 = node(at + kFields), b0 = node(at + up), b1 = node(at + up + kFields);
    const double lo = a0 + fx * (a1 - a0), hi = b0 + fx * (b1 - b0);
    val = lo + fy * (hi - lo);
    dT = ((a1 - a0) + fy * ((b1 - b0) - (a1 - a0))) / T.dx;
    dp = (hi - lo) / (lnp.dx * p);
  };
  two(U, s.u, s.du_dT, s.du_dp); two(R, s.R, s.dR_dT, s.dR_dp);
  return s;
}
void BurnedTable::Slice::radicals(double Tk, double p, double out[5]) const {
  const double x = std::clamp((Tk - T.x0) / T.dx, 0.0, T.n - 1.0001), y = std::clamp((std::log(p) - lnp.x0) / lnp.dx, 0.0, lnp.n - 1.0001);
  const int i = int(x), j = int(y);
  const double fx = x - i, fy = y - j;
  const size_t at = kFields * (size_t(i) + size_t(T.n) * size_t(j)), up = kFields * size_t(T.n);
  for (size_t f = 0; f < 5; f++) {
    auto node = [&](size_t k) { return double(a[k + XO + f]) + w * (double(b[k + XO + f]) - double(a[k + XO + f])); };
    const double lo = node(at) + fx * (node(at + kFields) - node(at)), hi = node(at + up) + fx * (node(at + up + kFields) - node(at + up));
    out[f] = lo + fy * (hi - lo);
  }
}

// ---- file ----
static const char kMagic[8] = {'R', 'L', 'T', 'A', 'B', '0', '0', '2'};
void Tables::save(const std::string& path) const {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) throw std::runtime_error("cannot write " + path);
  fwrite(kMagic, 1, 8, f);
  for (const auto* t : {&ignition.v, &burned.v}) { const uint64_t n = t->size(); fwrite(&n, 8, 1, f); fwrite(t->data(), 4, n, f); }
  if (fclose(f)) throw std::runtime_error("cannot write " + path);
}
Tables Tables::load(const std::string& path) {
  Tables t;
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) throw std::runtime_error("cannot open " + path + ". Run: revlab-tool tables");
  char m[8];
  bool ok = fread(m, 1, 8, f) == 8 && !memcmp(m, kMagic, 8);
  const size_t want[2] = {t.ignition.size(), t.burned.size() * BurnedTable::kFields};
  std::vector<float>* dst[2] = {&t.ignition.v, &t.burned.v};
  for (int i = 0; i < 2 && ok; i++) {
    uint64_t n = 0;
    ok = fread(&n, 8, 1, f) == 1 && n == want[i];
    if (ok) { dst[i]->resize(n); ok = fread(dst[i]->data(), 4, n, f) == n; }
  }
  fclose(f);
  if (!ok) throw std::runtime_error(path + " is not a table this version can read. Run: revlab-tool tables");
  return t;
}
}  // namespace rl
