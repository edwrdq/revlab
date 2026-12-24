#include "thermo.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace rl {
// Coefficients: GRI-Mech 3.0 thermodynamic data (G. P. Smith et al., http://combustion.berkeley.edu/gri-mech/)
// as shipped in Cantera 3.2.0 gri30.yaml. Iso-octane: Burcat's entry "X 4/85" from Cantera's nasa_gas.yaml.
// Low range first, up to T_mid, then the high range.
const SpeciesData kSpeciesData[kSpecies] = {
  {"IC8H18", {8, 18, 0, 0, 0}, 0.114232, 1000,
   {0.815737338, 0.0732643959, 1.78300688e-05, -6.9358962e-08, 3.21629382e-11, -3.04772862e+04, 24.1509994},
   {15.9899273, 0.055318479, -1.95267072e-05, 3.11779172e-09, -1.85312577e-13, -3.58757973e+04, -60.1161414}},
  {"O2", {0, 0, 2, 0, 0}, 0.031998, 1000,
   {3.78245636, -2.99673416e-03, 9.84730201e-06, -9.68129509e-09, 3.24372837e-12, -1063.94356, 3.65767573},
   {3.28253784, 1.48308754e-03, -7.57966669e-07, 2.09470555e-10, -2.16717794e-14, -1088.45772, 5.45323129}},
  {"N2", {0, 0, 0, 2, 0}, 0.028014, 1000,
   {3.298677, 1.4082404e-03, -3.963222e-06, 5.641515e-09, -2.444854e-12, -1020.8999, 3.950372},
   {2.92664, 1.4879768e-03, -5.68476e-07, 1.0097038e-10, -6.753351e-15, -922.7977, 5.980528}},
  {"CO2", {1, 0, 2, 0, 0}, 0.044009, 1000,
   {2.35677352, 8.98459677e-03, -7.12356269e-06, 2.45919022e-09, -1.43699548e-13, -4.83719697e+04, 9.90105222},
   {3.85746029, 4.41437026e-03, -2.21481404e-06, 5.23490188e-10, -4.72084164e-14, -4.8759166e+04, 2.27163806}},
  {"H2O", {0, 2, 1, 0, 0}, 0.018015, 1000,
   {4.19864056, -2.0364341e-03, 6.52040211e-06, -5.48797062e-09, 1.77197817e-12, -3.02937267e+04, -0.849032208},
   {3.03399249, 2.17691804e-03, -1.64072518e-07, -9.7041987e-11, 1.68200992e-14, -3.00042971e+04, 4.9667701}},
  {"CO", {1, 0, 1, 0, 0}, 0.028010, 1000,
   {3.57953347, -6.1035368e-04, 1.01681433e-06, 9.07005884e-10, -9.04424499e-13, -1.4344086e+04, 3.50840928},
   {2.71518561, 2.06252743e-03, -9.98825771e-07, 2.30053008e-10, -2.03647716e-14, -1.41518724e+04, 7.81868772}},
  {"H2", {0, 2, 0, 0, 0}, 0.002016, 1000,
   {2.34433112, 7.98052075e-03, -1.9478151e-05, 2.01572094e-08, -7.37611761e-12, -917.935173, 0.683010238},
   {3.3372792, -4.94024731e-05, 4.99456778e-07, -1.79566394e-10, 2.00255376e-14, -950.158922, -3.20502331}},
  {"OH", {0, 1, 1, 0, 0}, 0.017007, 1000,
   {3.99201543, -2.40131752e-03, 4.61793841e-06, -3.88113333e-09, 1.3641147e-12, 3615.08056, -0.103925458},
   {3.09288767, 5.48429716e-04, 1.26505228e-07, -8.79461556e-11, 1.17412376e-14, 3858.657, 4.4766961}},
  {"H", {0, 1, 0, 0, 0}, 0.001008, 1000,
   {2.5, 7.05332819e-13, -1.99591964e-15, 2.30081632e-18, -9.27732332e-22, 2.54736599e+04, -0.446682853},
   {2.50000001, -2.30842973e-11, 1.61561948e-14, -4.73515235e-18, 4.98197357e-22, 2.54736599e+04, -0.446682914}},
  {"O", {0, 0, 1, 0, 0}, 0.015999, 1000,
   {3.1682671, -3.27931884e-03, 6.64306396e-06, -6.12806624e-09, 2.11265971e-12, 2.91222592e+04, 2.05193346},
   {2.56942078, -8.59741137e-05, 4.19484589e-08, -1.00177799e-11, 1.22833691e-15, 2.92175791e+04, 4.78433864}},
  {"NO", {0, 0, 1, 1, 0}, 0.030006, 1000,
   {4.2184763, -4.638976e-03, 1.1041022e-05, -9.3361354e-09, 2.803577e-12, 9844.623, 2.2808464},
   {3.2606056, 1.1911043e-03, -4.2917048e-07, 6.9457669e-11, -4.0336099e-15, 9920.9746, 6.3693027}},
  {"N", {0, 0, 0, 1, 0}, 0.014007, 1000,
   {2.5, 0, 0, 0, 0, 5.6104637e+04, 4.1939087},
   {2.4159429, 1.7489065e-04, -1.1902369e-07, 3.0226245e-11, -2.0360982e-15, 5.6133773e+04, 4.6496096}},
  {"AR", {0, 0, 0, 0, 1}, 0.03995, 1000,
   {2.5, 0, 0, 0, 0, -745.375, 4.366}, {2.5, 0, 0, 0, 0, -745.375, 4.366}},
  {"HO2", {0, 1, 2, 0, 0}, 0.033006, 1000,
   {4.30179801, -4.74912051e-03, 2.11582891e-05, -2.42763894e-08, 9.29225124e-12, 294.80804, 3.71666245},
   {4.0172109, 2.23982013e-03, -6.3365815e-07, 1.1424637e-10, -1.07908535e-14, 111.856713, 3.78510215}},
  {"CH4", {1, 4, 0, 0, 0}, 0.016043, 1000,
   {5.14987613, -0.0136709788, 4.91800599e-05, -4.84743026e-08, 1.66693956e-11, -1.02466476e+04, -4.64130376},
   {0.074851495, 0.0133909467, -5.73285809e-06, 1.22292535e-09, -1.0181523e-13, -9468.34459, 18.437318}},
};

Nasa nasa(int k, double T) {
  const SpeciesData& d = kSpeciesData[k];
  const double* a = T < d.T_mid ? d.lo : d.hi;
  Nasa r;
  r.cp_R = a[0] + T * (a[1] + T * (a[2] + T * (a[3] + T * a[4])));
  r.h_RT = a[0] + T * (a[1] / 2 + T * (a[2] / 3 + T * (a[3] / 4 + T * a[4] / 5))) + a[5] / T;
  r.s_R = a[0] * std::log(T) + T * (a[1] + T * (a[2] / 2 + T * (a[3] / 3 + T * a[4] / 4))) + a[6];
  return r;
}
double mass_kg(const Moles& n) { double m = 0; for (int k = 0; k < kSpecies; k++) m += n[k] * kSpeciesData[k].W_kg_mol; return m; }
double total_mol(const Moles& n) { double m = 0; for (double v : n) m += v; return m; }
std::array<double, kElements> element_mol(const Moles& n) {
  std::array<double, kElements> b{};
  for (int k = 0; k < kSpecies; k++) for (int e = 0; e < kElements; e++) b[e] += n[k] * kSpeciesData[k].atoms[e];
  return b;
}
double enthalpy_J(const Moles& n, double T) { double h = 0; for (int k = 0; k < kSpecies; k++) if (n[k] != 0) h += n[k] * nasa(k, T).h_RT; return h * kR * T; }
double internal_energy_J(const Moles& n, double T) { return enthalpy_J(n, T) - total_mol(n) * kR * T; }
double cp_J_K(const Moles& n, double T) { double c = 0; for (int k = 0; k < kSpecies; k++) if (n[k] != 0) c += n[k] * nasa(k, T).cp_R; return c * kR; }
double entropy_J_K(const Moles& n, double T, double p) {
  const double nt = total_mol(n);
  double s = 0;
  for (int k = 0; k < kSpecies; k++) if (n[k] > 0) s += n[k] * (nasa(k, T).s_R - std::log(n[k] / nt * p / kAtm_Pa));
  return s * kR;
}

Moles fuel_air(double phi) {
  Moles n{};
  n[IC8H18] = phi / 12.5; n[O2] = 1; n[N2] = 3.76;
  const double m = mass_kg(n);
  for (double& v : n) v /= m;
  return n;
}

Moles equilibrium_TP(const Moles& in, double T, double p, unsigned frozen) {
  Moles n = in, g{};
  Moles active_in = in;
  double n_frozen = 0;
  for (int k = 0; k < kSpecies; k++) if (frozen >> k & 1) { n_frozen += in[k]; active_in[k] = 0; }
  const auto b = element_mol(active_in);
  double bsum = 0;
  for (double v : b) bsum += v;
  int el[kElements], ne = 0, sp[kSpecies], ns = 0;
  for (int e = 0; e < kElements; e++) if (b[e] > 1e-13 * bsum) el[ne++] = e;
  for (int k = 0; k < kSpecies; k++) {
    if (frozen >> k & 1) continue;
    bool ok = true;
    for (int e = 0; e < kElements; e++) if (kSpeciesData[k].atoms[e] && !(b[e] > 1e-13 * bsum)) ok = false;
    if (ok) sp[ns++] = k; else n[k] = 0;
  }
  // start from an even spread over the active species, which never fails for this small set
  double ln_n[kSpecies], nt = bsum / 3;
  for (int s = 0; s < ns; s++) {
    const int k = sp[s];
    ln_n[s] = std::log(nt / ns);
    const Nasa q = nasa(k, T);
    g[k] = q.h_RT - q.s_R + std::log(p / kAtm_Pa);
  }
  double ln_nt = std::log(nt);
  for (int it = 0; it < 400; it++) {
    double A[kElements + 1][kElements + 2] = {};
    double sum = 0, nj[kSpecies], mu[kSpecies];
    nt = std::exp(ln_nt);
    for (int s = 0; s < ns; s++) { nj[s] = std::exp(ln_n[s]); sum += nj[s]; }
    const double n_all = nt + n_frozen;
    for (int s = 0; s < ns; s++) mu[s] = g[sp[s]] + ln_n[s] - std::log(n_all);
    // d ln(n_all) = (nt / n_all) d ln(nt)
    const double w = nt / n_all;
    for (int s = 0; s < ns; s++) {
      const int* a = kSpeciesData[sp[s]].atoms;
      for (int i = 0; i < ne; i++) {
        const double c = a[el[i]] * nj[s];
        if (c == 0) continue;
        for (int j = 0; j < ne; j++) A[i][j] += c * a[el[j]];
        A[i][ne] += c * w; A[i][ne + 1] += c * (mu[s] - 1);
        A[ne][i] += c;
      }
      A[ne][ne + 1] += nj[s] * mu[s];
    }
    for (int i = 0; i < ne; i++) A[i][ne + 1] += b[el[i]];
    A[ne][ne] = sum * w - nt; A[ne][ne + 1] += nt - sum;
    const int m = ne + 1;
    for (int c = 0; c < m; c++) {  // Gaussian elimination with row pivoting
      int piv = c;
      for (int r = c + 1; r < m; r++) if (std::fabs(A[r][c]) > std::fabs(A[piv][c])) piv = r;
      if (std::fabs(A[piv][c]) < 1e-300) throw std::runtime_error("equilibrium: singular matrix");
      if (piv != c) for (int j = 0; j <= m; j++) std::swap(A[c][j], A[piv][j]);
      for (int r = 0; r < m; r++) if (r != c) { const double f = A[r][c] / A[c][c]; for (int j = c; j <= m; j++) A[r][j] -= f * A[c][j]; }
    }
    double x[kElements + 1];
    for (int i = 0; i < m; i++) x[i] = A[i][m] / A[i][i];
    const double dnt = x[ne];
    double d[kSpecies], big = 5 * std::fabs(dnt), lam2 = 1, worst = std::fabs(dnt);
    for (int s = 0; s < ns; s++) {
      d[s] = dnt * w - mu[s];
      for (int i = 0; i < ne; i++) d[s] += kSpeciesData[sp[s]].atoms[el[i]] * x[i];
      const double lx = ln_n[s] - ln_nt;
      if (lx > -18.420681) big = std::max(big, std::fabs(d[s]));
      else if (d[s] > 0) lam2 = std::min(lam2, std::fabs((-lx - 9.2103404) / (d[s] - dnt)));
      worst = std::max(worst, std::fabs(d[s]) * nj[s] / nt);
    }
    const double lam = std::min({1.0, 2 / std::max(big, 1e-30), lam2});
    for (int s = 0; s < ns; s++) ln_n[s] = std::max(ln_n[s] + lam * d[s], -700.0);
    ln_nt += lam * dnt;
    if (worst < 1e-14 && lam == 1) {
      for (int s = 0; s < ns; s++) n[sp[s]] = std::exp(ln_n[s]);
      return n;
    }
    if (it > 60 && worst < 1e-11 && lam == 1) {  // rounding floor
      for (int s = 0; s < ns; s++) n[sp[s]] = std::exp(ln_n[s]);
      return n;
    }
  }
  throw std::runtime_error("equilibrium did not converge");
}

namespace {
// Root of f, increasing in T, by a bracketed secant (Illinois).
template <class F> double solve_T(F f, double lo, double hi) {
  double fl = f(lo), fh = f(hi);
  if (fl > 0 || fh < 0) throw std::runtime_error("temperature out of range");
  double T = lo;
  for (int i = 0; i < 100 && hi - lo > 1e-9 * hi; i++) {
    T = (lo * fh - hi * fl) / (fh - fl);
    if (!(T > lo && T < hi)) T = 0.5 * (lo + hi);
    const double v = f(T);
    if (std::fabs(v) < 1e-7) break;
    if (v < 0) { lo = T; fl = v; fh *= 0.5; const double c = f(hi); if (fh < 0.01 * c) fh = c; }
    else { hi = T; fh = v; fl *= 0.5; }
  }
  return T;
}
}  // namespace

EqResult equilibrium_HP(const Moles& n, double T0, double p) {
  const double h0 = enthalpy_J(n, T0);
  EqResult r{0, p, {}};
  r.T_K = solve_T([&](double T) { r.n = equilibrium_TP(n, T, p); return enthalpy_J(r.n, T) - h0; }, 250, 4500);
  r.n = equilibrium_TP(n, r.T_K, p);
  return r;
}
EqResult equilibrium_UV(const Moles& n, double T0, double p0) {
  const double u0 = internal_energy_J(n, T0), V = total_mol(n) * kR * T0 / p0;
  EqResult r{0, p0, {}};
  double nt = total_mol(n);
  r.T_K = solve_T([&](double T) {
    for (int i = 0; i < 50; i++) {  // pressure follows the mole count
      r.p_Pa = nt * kR * T / V;
      r.n = equilibrium_TP(n, T, r.p_Pa);
      const double m = total_mol(r.n), e = std::fabs(m / nt - 1);
      nt = m;
      if (e < 1e-12) break;
    }
    return internal_energy_J(r.n, T) - u0;
  }, 250, 4500);
  return r;
}

TP isentropic_compression(const Moles& n, double T1, double p1, double ratio) {
  const double nt = total_mol(n), s1 = entropy_J_K(n, T1, p1);
  const double T = solve_T([&](double T2) { return entropy_J_K(n, T2, p1 * ratio * T2 / T1) - s1; }, std::min(T1, 150.0), 4500);
  (void)nt;
  return {T, p1 * ratio * T / T1};
}
}  // namespace rl
