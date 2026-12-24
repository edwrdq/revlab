#include "gas.hpp"
#include <vector>
#include "tables.hpp"

namespace rl {
GasModel::GasModel(double ph) : phi(ph) {
  Z_burned = ph * kStoichFuelAir / (1 + ph * kStoichFuelAir);
  Moles pure_fuel{};
  pure_fuel[IC8H18] = 1 / kSpeciesData[IC8H18].W_kg_mol;
  const Moles m[kLumps] = {fuel_air(0), pure_fuel, burned_frozen(ph)};
  const double T_top[kLumps] = {3000, 1600, 3000};
  for (int l = 0; l < kLumps; l++) {
    R[l] = total_mol(m[l]) * kR;
    // least squares on e(T) from 250 K up, on Legendre-like scaled powers solved in long double
    constexpr int n = kDeg + 1;
    long double A[n][n + 1] = {};
    const int N_pts = 400;
    for (int k = 0; k <= N_pts; k++) {
      const double T = 250 + (T_top[l] - 250) * k / N_pts, w = 1 / T;  // relative weighting
      const long double x = T * 1e-3L, y = internal_energy_J(m[l], T);
      long double b[n]; b[0] = w; for (int i = 1; i < n; i++) b[i] = b[i - 1] * x;
      for (int i = 0; i < n; i++) { for (int j = 0; j < n; j++) A[i][j] += b[i] * b[j]; A[i][n] += b[i] * y * w; }
    }
    for (int c = 0; c < n; c++) {
      int p = c;
      for (int r = c + 1; r < n; r++) if (std::fabs(A[r][c]) > std::fabs(A[p][c])) p = r;
      for (int j = 0; j <= n; j++) std::swap(A[c][j], A[p][j]);
      for (int r = 0; r < n; r++) if (r != c) { const long double f = A[r][c] / A[c][c]; for (int j = c; j <= n; j++) A[r][j] -= f * A[c][j]; }
    }
    for (int i = 0; i < n; i++) e[l][i] = double(A[i][n] / A[i][i]);
    const Mix q = mix(l == kFuel, l == kBurned);
    for (int k = 0; k <= 200; k++) {
      const double T = 260 + (T_top[l] - 260) * k / 200;
      fit_error = std::max(fit_error, std::fabs(q.energy(T) - internal_energy_J(m[l], T)) / (q.cv(T) * T));
    }
  }
}

double laminar_flame_speed(double phi, double T, double p, double f) {
  const double ph = std::clamp(phi, 0.5, 1.7);
  double a, b, g;
  if (ph <= 1.12) {
    a = (-0.4017 * ph + 0.8385) * ph - 0.6978;
    b = (-56127 * ph + 113882) * ph - 18604;
    g = (-7228 * ph + 14939) * ph - 3899;
  } else {
    a = ((-0.6462 * ph - 4.6965) * ph - 20.1954) / 100;
    b = (-49374 * ph + 98754) * ph - 10132;
    g = (-7259 * ph + 15007) * ph - 3938;
  }
  double s = 4100 * (T / 298.15) * std::exp(a * std::log(p / kAtm_Pa) - b / (T + g));
  // outside the range where a flame runs, fade to nothing
  if (phi < 0.5) s *= std::max(0.0, (phi - 0.35) / 0.15);
  if (phi > 1.7) s *= std::max(0.0, (2.2 - phi) / 0.5);
  return s * std::max(0.0, 1 - 2.1 * f);
}
double metghalchi_keck(double phi, double T, double p) {
  // iso-octane: S0 = 26.32 - 84.72 (phi - 1.13)^2 cm/s
  const double s0 = 0.2632 - 0.8472 * (phi - 1.13) * (phi - 1.13), a = 2.18 - 0.8 * (phi - 1), b = -0.16 + 0.22 * (phi - 1);
  return s0 * std::pow(T / 298, a) * std::pow(p / kAtm_Pa, b);
}
}  // namespace rl
