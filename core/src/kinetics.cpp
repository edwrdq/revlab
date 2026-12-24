#include "kinetics.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <stdexcept>
#include "json.hpp"

namespace rl {
// ---- reading ----
namespace {
using Map = std::vector<std::pair<std::string, std::string>>;
std::string trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
// "{a: 1, b: 2}" after key, from a block joined to one line
Map flow_map(const std::string& block, const std::string& key) {
  Map m;
  const size_t k = block.find(" " + key + ": {");
  if (k == std::string::npos) return m;
  const size_t a = block.find('{', k), b = block.find('}', a);
  std::istringstream in(block.substr(a + 1, b - a - 1));
  std::string item;
  while (std::getline(in, item, ',')) {
    const size_t c = item.rfind(':');
    if (c == std::string::npos) throw std::runtime_error("mechanism: bad map near " + key);
    m.emplace_back(trim(item.substr(0, c)), trim(item.substr(c + 1)));
  }
  return m;
}
double val(const Map& m, const std::string& k) {
  for (auto& e : m) if (e.first == k) return strtod(e.second.c_str(), nullptr);
  throw std::runtime_error("mechanism: missing " + k);
}
bool has(const Map& m, const std::string& k) { for (auto& e : m) if (e.first == k) return true; return false; }
std::vector<double> number_list(const std::string& s, size_t from, size_t* after) {
  const size_t a = s.find('[', from), b = s.find(']', a);
  if (a == std::string::npos || b == std::string::npos) throw std::runtime_error("mechanism: expected a list");
  std::vector<double> v;
  std::istringstream in(s.substr(a + 1, b - a - 1));
  std::string t;
  while (std::getline(in, t, ',')) v.push_back(strtod(t.c_str(), nullptr));
  *after = b;
  return v;
}
}  // namespace

int Mechanism::index(const std::string& n) const {
  for (size_t i = 0; i < species.size(); i++) if (species[i].name == n) return int(i);
  return -1;
}

Mechanism Mechanism::load(const std::string& path) {
  std::istringstream in(read_file(path));
  Mechanism m;
  std::string line, block;
  int section = 0;  // 1 species, 2 reactions
  std::map<std::string, int> id;
  double cal = 0;   // J per activation energy unit
  bool units_ok = false;
  auto finish = [&] {
    if (block.empty()) return;
    const size_t note = block.find(" note:");
    const std::string b = note == std::string::npos ? block : block.substr(0, note);
    if (section == 1) {
      Sp s;
      const size_t e = b.find(' ', 8);
      s.name = trim(b.substr(8, e - 8));
      for (auto& kv : flow_map(b, "composition")) {
        const int i = kv.first == "C" ? EC : kv.first == "H" ? EH : kv.first == "O" ? EO : kv.first == "N" ? EN : -1;
        if (i < 0) throw std::runtime_error("mechanism: unknown element " + kv.first);
        s.atoms[i] = atoi(kv.second.c_str());
      }
      static const double aw[kElements] = {0.012011, 0.001008, 0.015999, 0.014007, 0.03995};
      for (int i = 0; i < kElements; i++) s.W += aw[i] * s.atoms[i];
      size_t at = b.find("temperature-ranges:");
      if (at == std::string::npos) throw std::runtime_error("mechanism: no thermo data for " + s.name);
      const auto r = number_list(b, at, &at);
      s.T_mid = r.at(1);
      const auto lo = number_list(b, b.find("data:", at), &at);
      const auto hi = r.size() > 2 ? number_list(b, at, &at) : lo;
      if (lo.size() != 7 || hi.size() != 7) throw std::runtime_error("mechanism: need 7 coefficients for " + s.name);
      std::copy(lo.begin(), lo.end(), s.lo); std::copy(hi.begin(), hi.end(), s.hi);
      id[s.name] = int(m.species.size());
      m.species.push_back(s);
    } else if (section == 2) {
      Reaction r;
      const size_t a = b.find("equation:") + 9;
      size_t end = b.size();
      for (const char* k : {" rate-constant:", " type:", " duplicate:", " low-P-rate-constant:"}) end = std::min(end, b.find(k, a));
      std::string eq = trim(b.substr(a, end - a));
      if (eq.size() > 1 && eq.front() == '\'') eq = eq.substr(1, eq.size() - 2);
      r.reversible = eq.find("<=>") != std::string::npos;
      const size_t arrow = r.reversible ? eq.find("<=>") : eq.find("=>");
      if (arrow == std::string::npos) throw std::runtime_error("mechanism: no arrow in " + eq);
      auto side = [&](std::string s, std::vector<int>& out) {
        bool body = false;
        size_t p = s.find("(+M)");
        if (p != std::string::npos) { s = s.substr(0, p); body = true; }
        std::istringstream ts(s);
        std::string t;
        int mult = 1;
        while (ts >> t) {
          if (t == "+") continue;
          if (t == "M") { body = true; continue; }
          char* e;
          const double c = strtod(t.c_str(), &e);
          if (!*e) { if (c != std::floor(c)) throw std::runtime_error("mechanism: fractional coefficient in " + eq); mult = int(c); continue; }
          auto it = id.find(t);
          if (it == id.end()) throw std::runtime_error("mechanism: unknown species " + t);
          for (int i = 0; i < mult; i++) out.push_back(it->second);
          mult = 1;
        }
        return body;
      };
      const bool body = side(eq.substr(0, arrow), r.reac);
      side(eq.substr(arrow + (r.reversible ? 3 : 2)), r.prod);
      const std::string type = b.find(" type: falloff") != std::string::npos ? "falloff" : b.find(" type: three-body") != std::string::npos ? "three-body" : "";
      if (b.find(" type: ") != std::string::npos && type.empty()) throw std::runtime_error("mechanism: unsupported type in " + eq);
      if (body != !type.empty()) throw std::runtime_error("mechanism: third body mismatch in " + eq);
      auto arr = [&](const char* key, size_t order) {
        const Map q = flow_map(b, key);
        return Arrhenius{val(q, "A") * std::pow(1e-6, double(order) - 1), val(q, "b"), val(q, "Ea") * cal / kR};
      };
      const size_t nr = r.reac.size();
      if (type == "falloff") {
        r.type = Reaction::Falloff;
        r.k = arr("high-P-rate-constant", nr); r.low = arr("low-P-rate-constant", nr + 1);
        const Map t = flow_map(b, "Troe");
        if (!t.empty()) { r.troe = true; r.troe_A = val(t, "A"); r.troe_T3 = val(t, "T3"); r.troe_T1 = val(t, "T1"); r.has_T2 = has(t, "T2"); if (r.has_T2) r.troe_T2 = val(t, "T2"); }
      } else {
        r.type = type.empty() ? Reaction::Elementary : Reaction::ThreeBody;
        r.k = arr("rate-constant", nr + (type.empty() ? 0 : 1));
      }
      for (auto& kv : flow_map(b, "efficiencies")) {
        auto it = id.find(kv.first);
        if (it == id.end()) throw std::runtime_error("mechanism: unknown species " + kv.first);
        r.eff.emplace_back(it->second, strtod(kv.second.c_str(), nullptr) - 1);
      }
      m.reactions.push_back(std::move(r));
    }
    block.clear();
  };
  while (std::getline(in, line)) {
    if (line.rfind("units:", 0) == 0) {
      units_ok = line.find("length: cm") != std::string::npos && line.find("time: s") != std::string::npos && line.find("quantity: mol") != std::string::npos && line.find("activation-energy: cal/mol") != std::string::npos;
      cal = 4.184;
    }
    const size_t hash = line.find(" #");
    if (hash != std::string::npos) line.resize(hash);
    if (line.rfind("species:", 0) == 0) { finish(); section = 1; continue; }
    if (line.rfind("reactions:", 0) == 0) { finish(); section = 2; continue; }
    if (!section) continue;
    if (line.rfind("- ", 0) == 0) { finish(); block = line; }
    else block += " " + trim(line);
  }
  finish();
  if (!units_ok) throw std::runtime_error("mechanism: units are not the ones this reader knows");
  if (m.species.empty() || m.reactions.empty()) throw std::runtime_error("mechanism: nothing read");
  return m;
}

// ---- rates ----
void Mechanism::thermo(double T, Work& w) const {
  const size_t n = species.size();
  w.cp_R.resize(n); w.h_RT.resize(n); w.g_RT.resize(n);
  const double lnT = std::log(T);
  for (size_t k = 0; k < n; k++) {
    const double* a = T < species[k].T_mid ? species[k].lo : species[k].hi;
    w.cp_R[k] = a[0] + T * (a[1] + T * (a[2] + T * (a[3] + T * a[4])));
    w.h_RT[k] = a[0] + T * (a[1] / 2 + T * (a[2] / 3 + T * (a[3] / 4 + T * a[4] / 5))) + a[5] / T;
    w.g_RT[k] = w.h_RT[k] - (a[0] * lnT + T * (a[1] + T * (a[2] / 2 + T * (a[3] / 3 + T * a[4] / 4))) + a[6]);
  }
}

void Mechanism::rates(double T, const double* c, double* wdot, double* J, Work& w) const {
  const size_t n = species.size();
  std::fill(wdot, wdot + n, 0.0);
  if (J) std::fill(J, J + n * n, 0.0);
  double ctot = 0;
  for (size_t k = 0; k < n; k++) ctot += c[k];
  const double lnT = std::log(T), iT = 1 / T, ln_c0 = std::log(kAtm_Pa / (kR * T));
  auto arrh = [&](const Arrhenius& a) { return a.A * std::exp(a.b * lnT - a.Ea_R * iT); };
  for (const Reaction& r : reactions) {
    double k = arrh(r.k), M = 1, dk_dM = 0;  // dk_dM: change of the effective k with M (falloff)
    if (r.type != Reaction::Elementary) {
      M = ctot;
      for (auto& e : r.eff) M += e.second * c[e.first];
    }
    if (r.type == Reaction::Falloff) {
      const double kl = arrh(r.low), Pr = std::max(kl * M / k, 1e-300);
      double F = 1, dlnF = 0;  // dlnF = d ln F / d ln Pr
      if (r.troe) {
        double Fc = (1 - r.troe_A) * std::exp(-T / r.troe_T3) + r.troe_A * std::exp(-T / r.troe_T1);
        if (r.has_T2) Fc += std::exp(-r.troe_T2 * iT);
        const double lF = std::log10(std::max(Fc, 1e-300)), lP = std::log10(Pr);
        const double C = -0.4 - 0.67 * lF, N = 0.75 - 1.27 * lF, u = lP + C, den = N - 0.14 * u, f1 = u / den, q = 1 + f1 * f1;
        F = std::pow(10, lF / q);
        const double df1 = (den + 0.14 * u) / (den * den);
        dlnF = -lF * 2 * f1 * df1 / (q * q);
      }
      const double kinf = k;
      k = kinf * Pr / (1 + Pr) * F;
      dk_dM = k / M * (1 / (1 + Pr) + dlnF);
    }
    double qf = k, qr = 0, kr = 0;
    for (int s : r.reac) qf *= c[s];
    if (r.reversible) {
      double dg = 0;
      for (int s : r.prod) dg += w.g_RT[size_t(s)];
      for (int s : r.reac) dg -= w.g_RT[size_t(s)];
      kr = k * std::exp(dg - ln_c0 * (double(r.prod.size()) - double(r.reac.size())));
      qr = kr;
      for (int s : r.prod) qr *= c[s];
    }
    const double tb = r.type == Reaction::ThreeBody ? M : 1;
    const double q = (qf - qr) * tb;
    for (int s : r.reac) wdot[s] -= q;
    for (int s : r.prod) wdot[s] += q;
    if (!J) continue;
    auto add = [&](size_t j, double d) {
      if (d == 0) return;
      for (int s : r.reac) J[size_t(s) * n + j] -= d;
      for (int s : r.prod) J[size_t(s) * n + j] += d;
    };
    for (size_t i = 0; i < r.reac.size(); i++) {
      double d = k * tb;
      for (size_t l = 0; l < r.reac.size(); l++) if (l != i) d *= c[r.reac[l]];
      add(size_t(r.reac[i]), d);
    }
    if (r.reversible) for (size_t i = 0; i < r.prod.size(); i++) {
      double d = -kr * tb;
      for (size_t l = 0; l < r.prod.size(); l++) if (l != i) d *= c[r.prod[l]];
      add(size_t(r.prod[i]), d);
    }
    // d/dM for the few species with a large efficiency; the common part is left out of the Newton matrix
    const double dqdM = r.type == Reaction::ThreeBody ? qf - qr : r.type == Reaction::Falloff ? q / k * dk_dM : 0;
    if (dqdM != 0) for (auto& e : r.eff) add(size_t(e.first), dqdM * (e.second + 1));
  }
}

// ---- implicit integration ----
namespace {
struct Lu {
  size_t n = 0; std::vector<double> a; std::vector<int> piv;
  void factor() {
    piv.resize(n);
    for (size_t c = 0; c < n; c++) {
      size_t p = c;
      for (size_t r = c + 1; r < n; r++) if (std::fabs(a[r * n + c]) > std::fabs(a[p * n + c])) p = r;
      piv[c] = int(p);
      if (p != c) std::swap_ranges(&a[c * n], &a[c * n] + n, &a[p * n]);
      const double d = 1 / a[c * n + c];
      const double* rc = &a[c * n];
      for (size_t r = c + 1; r < n; r++) {
        double* rr = &a[r * n];
        if (rr[c] == 0) continue;
        const double f = rr[c] *= d;
        for (size_t j = c + 1; j < n; j++) rr[j] -= f * rc[j];
      }
    }
  }
  void solve(double* b) const {
    for (size_t c = 0; c < n; c++) std::swap(b[c], b[size_t(piv[c])]);
    for (size_t r = 1; r < n; r++) { double s = b[r]; for (size_t j = 0; j < r; j++) s -= a[r * n + j] * b[j]; b[r] = s; }
    for (size_t r = n; r-- > 0;) { double s = b[r]; for (size_t j = r + 1; j < n; j++) s -= a[r * n + j] * b[j]; b[r] = s / a[r * n + r]; }
  }
};
constexpr int kMaxOrder = 5;
// Rescales the backward differences for a new step (Shampine and Reichelt, SIAM J. Sci. Comput. 18, 1997)
void change_D(std::vector<std::vector<double>>& D, int order, double factor) {
  double R[kMaxOrder + 1][kMaxOrder + 1], U[kMaxOrder + 1][kMaxOrder + 1], RU[kMaxOrder + 1][kMaxOrder + 1];
  auto build = [&](double f, double (*M)[kMaxOrder + 1]) {
    for (int j = 0; j <= order; j++) M[0][j] = 1;
    for (int i = 1; i <= order; i++) { M[i][0] = 0; for (int j = 1; j <= order; j++) M[i][j] = M[i - 1][j] * (i - 1 - f * j) / i; }
  };
  build(factor, R); build(1, U);
  for (int i = 0; i <= order; i++) for (int j = 0; j <= order; j++) { RU[i][j] = 0; for (int k = 0; k <= order; k++) RU[i][j] += R[i][k] * U[k][j]; }
  const size_t n = D[0].size();
  double t[kMaxOrder + 1];
  for (size_t s = 0; s < n; s++) {
    for (int j = 0; j <= order; j++) { t[j] = 0; for (int i = 0; i <= order; i++) t[j] += RU[i][j] * D[size_t(i)][s]; }
    for (int j = 0; j <= order; j++) D[size_t(j)][s] = t[j];
  }
}
}  // namespace

IgnitionResult ignite(const Mechanism& m, const Moles& moles, double T0, double p0, double t_max, double t_after, double rtol) {
  const size_t ns = m.size(), n = ns + 1;
  std::vector<double> y(n, 0.0);
  const double scale = p0 / (kR * T0) / total_mol(moles);
  for (int k = 0; k < kSpecies; k++) {
    if (moles[size_t(k)] <= 0) continue;
    const int i = m.index(kSpeciesData[k].name);
    if (i < 0) { if (moles[size_t(k)] * scale > 1e-6) throw std::runtime_error(std::string("ignite: not in the mechanism: ") + kSpeciesData[k].name); continue; }
    y[size_t(i)] = moles[size_t(k)] * scale;
  }
  y[ns] = T0;
  double atoms0[kElements] = {};
  for (size_t k = 0; k < ns; k++) for (int e = 0; e < kElements; e++) atoms0[e] += y[k] * m.species[k].atoms[e];
  const double ctot0 = p0 / (kR * T0), atol_c = 1e-13 * ctot0, atol_T = 1e-3;

  Mechanism::Work w;
  IgnitionResult res;
  auto rhs = [&](const double* s, double* f, double* J) {
    const double T = s[ns];
    m.thermo(T, w);
    m.rates(T, s, f, J, w);
    double cv = 0, e = 0;
    for (size_t k = 0; k < ns; k++) { cv += s[k] * (w.cp_R[k] - 1); e += f[k] * (w.h_RT[k] - 1); }
    f[ns] = -e * T / cv;
  };
  static const double kappa[6] = {0, -0.1850, -1.0 / 9, -0.0823, -0.0415, 0};
  double gamma[6] = {}, alpha[6], err_c[6];
  for (int k = 1; k <= 5; k++) gamma[k] = gamma[k - 1] + 1.0 / k;
  for (int k = 0; k <= 5; k++) { alpha[k] = (1 - kappa[k]) * gamma[k]; err_c[k] = kappa[k] * gamma[k] + 1.0 / (k + 1); }

  std::vector<std::vector<double>> D(kMaxOrder + 3, std::vector<double>(n, 0.0));
  std::vector<double> f(n), f2(n), Jc(ns * ns), J(n * n), yp(n), psi(n), d(n), yn(n), dy(n), sc(n);
  auto tol = [&](size_t i, double v) { return (i == ns ? atol_T : atol_c) + rtol * std::fabs(v); };
  auto norm = [&](const std::vector<double>& v) { double s = 0; for (size_t i = 0; i < n; i++) { const double q = v[i] / sc[i]; s += q * q; } return std::sqrt(s / double(n)); };
  auto jacobian = [&](const std::vector<double>& s) {
    rhs(s.data(), f.data(), Jc.data());
    const double T = s[ns];
    double cv = 0;
    std::vector<double> u(ns), cvk(ns);
    for (size_t k = 0; k < ns; k++) { cvk[k] = w.cp_R[k] - 1; cv += s[k] * cvk[k]; u[k] = (w.h_RT[k] - 1) * T; }
    for (size_t i = 0; i < ns; i++) std::copy(&Jc[i * ns], &Jc[i * ns] + ns, &J[i * n]);
    double* last = &J[ns * n];
    std::fill(last, last + n, 0.0);
    for (size_t i = 0; i < ns; i++) for (size_t j = 0; j < ns; j++) last[j] -= u[i] * Jc[i * ns + j];
    for (size_t j = 0; j < ns; j++) last[j] = (last[j] - f[ns] * cvk[j]) / cv;
    std::vector<double> s2 = s;
    const double dT = 1e-4 * T;
    s2[ns] += dT;
    rhs(s2.data(), f2.data(), nullptr);
    for (size_t i = 0; i < n; i++) J[i * n + ns] = (f2[i] - f[i]) / dT;
  };

  const double T_hot = T0 + 0.5 * (equilibrium_UV(moles, T0, p0).T_K - T0);  // half way to complete burning: past any cool flame
  double t = 0, h = 1e-10;
  int order = 1, equal = 0;
  jacobian(y);
  D[0] = y;
  for (size_t i = 0; i < n; i++) D[1][i] = f[i] * h;
  Lu lu; lu.n = n;
  bool have_lu = false, fresh = true;
  double best_rate = 0, t_best = 0, rate_prev = f[ns], t_prev = 0, rate_prev2 = 0, t_prev2 = 0, t_stop = t_max;
  while (t < t_stop && res.steps < 200000) {
    bool accepted = false;
    double err = 0, safety = 0.9;
    while (!accepted) {
      if (h < 1e-18) throw std::runtime_error("ignite: step size too small");
      const double tn = t + h;
      for (size_t i = 0; i < n; i++) {
        yp[i] = 0; psi[i] = 0;
        for (int k = 0; k <= order; k++) yp[i] += D[size_t(k)][i];
        for (int k = 1; k <= order; k++) psi[i] += gamma[k] * D[size_t(k)][i];
        psi[i] /= alpha[order];
        sc[i] = tol(i, yp[i]);
      }
      const double c = h / alpha[order];
      bool conv = false;
      int it = 0;
      while (!conv) {
        if (!have_lu) {
          lu.a.resize(n * n);
          for (size_t i = 0; i < n * n; i++) lu.a[i] = -c * J[i];
          for (size_t i = 0; i < n; i++) lu.a[i * n + i] += 1;
          lu.factor(); have_lu = true; res.factorisations++;
        }
        std::fill(d.begin(), d.end(), 0.0);
        yn = yp;
        double old = 0;
        const double newton_tol = std::max(1e-10 / rtol, std::min(0.03, std::sqrt(rtol)));
        for (it = 0; it < 4; it++) {
          rhs(yn.data(), f2.data(), nullptr);
          bool finite = std::isfinite(f2[ns]);
          if (!finite) break;
          for (size_t i = 0; i < n; i++) dy[i] = c * f2[i] - psi[i] - d[i];
          lu.solve(dy.data());
          const double nn = norm(dy);
          const double rate = old > 0 ? nn / old : 0;
          if (!std::isfinite(nn) || (old > 0 && (rate >= 1 || std::pow(rate, 4 - it) / (1 - rate) * nn > newton_tol))) break;
          for (size_t i = 0; i < n; i++) { yn[i] += dy[i]; d[i] += dy[i]; }
          if (nn == 0 || (old > 0 && rate / (1 - rate) * nn < newton_tol)) { conv = true; break; }
          old = nn;
        }
        if (!conv) {
          if (fresh) break;
          jacobian(yp); fresh = true; have_lu = false;
        }
      }
      if (!conv) { change_D(D, order, 0.5); h *= 0.5; equal = 0; have_lu = false; continue; }
      safety = 0.9 * (2 * 4 + 1.0) / (2 * 4 + it + 1);
      for (size_t i = 0; i < n; i++) { sc[i] = tol(i, yn[i]); dy[i] = err_c[order] * d[i]; }
      err = norm(dy);
      if (err > 1) {
        const double fac = std::max(0.2, safety * std::pow(err, -1.0 / (order + 1)));
        change_D(D, order, fac); h *= fac; equal = 0; have_lu = false;
      } else { accepted = true; t = tn; }
    }
    res.steps++; equal++;
    y = yn; fresh = false;
    for (size_t i = 0; i < n; i++) {
      D[size_t(order) + 2][i] = d[i] - D[size_t(order) + 1][i];
      D[size_t(order) + 1][i] = d[i];
    }
    for (int k = order; k >= 0; k--) for (size_t i = 0; i < n; i++) D[size_t(k)][i] += D[size_t(k) + 1][i];

    // follow the temperature rise rate; the peak is refined with a parabola through three steps
    rhs(y.data(), f2.data(), nullptr);
    const double rate = f2[ns];
    if (rate > best_rate) { best_rate = rate; t_best = t; }
    else if (t_prev == t_best && rate_prev == best_rate && t_prev2 > 0) {
      const double a = t_prev - t_prev2, b = t_prev - t, fa = rate_prev - rate_prev2, fb = rate_prev - rate;
      const double den = 2 * (a * fb - b * fa);
      if (den != 0) { const double x = t_prev - (a * a * fb - b * b * fa) / den; if (x > t_prev2 && x < t) res.delay_s = x; }
    }
    if (rate < best_rate && t_best > 0 && res.delay_s < t_prev2 * 0.5) res.delay_s = t_best;
    // hot ignition is over once most of the heat is out and heating has all but stopped
    if (!res.ignited && y[ns] > T_hot && rate < 0.05 * best_rate) {
      res.ignited = true;
      if (std::fabs(res.delay_s / t_best - 1) > 0.05) res.delay_s = t_best;
      t_stop = std::min(t_max, res.delay_s + t_after);
      if (t >= t_stop) break;
    }
    t_prev2 = t_prev; rate_prev2 = rate_prev; t_prev = t; rate_prev = rate;

    if (equal < order + 1) continue;
    double em = 1e300, ep = 1e300;
    if (order > 1) { for (size_t i = 0; i < n; i++) dy[i] = err_c[order - 1] * D[size_t(order)][i]; em = norm(dy); }
    if (order < kMaxOrder) { for (size_t i = 0; i < n; i++) dy[i] = err_c[order + 1] * D[size_t(order) + 2][i]; ep = norm(dy); }
    auto fac_of = [](double e, int o) { return std::pow(std::max(e, 1e-20), -1.0 / (o + 1)); };
    const double f0 = fac_of(err, order), fm = order > 1 ? fac_of(em, order - 1) : 0, fp = order < kMaxOrder ? fac_of(ep, order + 1) : 0;
    double best = f0;
    if (fm > best) best = fm;
    if (fp > best) { best = fp; order++; } else if (best == fm && fm > f0) order--;
    const double fac = std::min(10.0, safety * best);
    change_D(D, order, fac); h *= fac; equal = 0; have_lu = false;
  }
  double ctot = 0, atoms[kElements] = {};
  for (size_t k = 0; k < ns; k++) { ctot += y[k]; for (int e = 0; e < kElements; e++) atoms[e] += y[k] * m.species[k].atoms[e]; }
  for (int e = 0; e < kElements; e++) if (atoms0[e] > 0) res.atom_error = std::max(res.atom_error, std::fabs(atoms[e] / atoms0[e] - 1));
  res.T_K = y[ns]; res.p_Pa = ctot * kR * y[ns];
  return res;
}

// ---- NO ----
NoRates zeldovich_rates(double T) {
  // GRI-Mech 3.0 reactions 178 to 180, http://combustion.berkeley.edu/gri-mech/
  NoRates k;
  k.k1f = 2.70e13 * 1e-6 * std::exp(-178.6 / T);
  k.k2f = 9.00e9 * 1e-6 * T * std::exp(-3270.9 / T);
  k.k3f = 3.36e13 * 1e-6 * std::exp(-193.7 / T);
  auto g = [T](int s) { const Nasa q = nasa(s, T); return q.h_RT - q.s_R; };
  const double gN = g(N), gNO = g(NO), gO = g(O);
  k.k1r = k.k1f * std::exp(g(N2) + gO - gN - gNO);
  k.k2r = k.k2f * std::exp(gNO + gO - gN - g(O2));
  k.k3r = k.k3f * std::exp(gNO + g(H) - gN - g(OH));
  return k;
}
double zeldovich_dNO(const NoRates& k, double cO, double cO2, double cOH, double cH, double cN2, double cNO) {
  const double cN = (k.k1r * cN2 * cO + k.k2r * cNO * cO + k.k3r * cNO * cH) / (k.k1f * cNO + k.k2f * cO2 + k.k3f * cOH + 1e-30);
  return k.k1r * cN2 * cO - k.k1f * cN * cNO + k.k2f * cN * cO2 - k.k2r * cNO * cO + k.k3f * cN * cOH - k.k3r * cNO * cH;
}
}  // namespace rl
