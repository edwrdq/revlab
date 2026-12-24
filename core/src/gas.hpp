// The gas as the engine sees it: air, fuel vapour and burned gas, each with a smooth energy polynomial.
// Energies are absolute (they include formation), so burning needs no separate heat release.
#pragma once
#include <algorithm>
#include <cmath>
#include "thermo.hpp"

namespace rl {
enum Lump { kAir, kFuel, kBurned, kLumps };

struct GasModel {
  static constexpr int kDeg = 6;       // e(T) = sum e[i] (T/1000)^i, J/kg
  double e[kLumps][kDeg + 1] = {};
  double R[kLumps] = {};               // J/kg/K
  double phi = 1;                      // of the burned gas
  double Z_burned = 0;                 // fuel mass fraction the burned gas was made from
  double fit_error = 0;                // worst error of the fits, relative to the sensible energy above 0 K scale
  explicit GasModel(double phi);

  struct Mix {
    double c[kDeg + 1], R;
    double energy(double T) const { const double x = T * 1e-3; double s = c[kDeg]; for (int i = kDeg; i-- > 0;) s = s * x + c[i]; return s; }
    double cv(double T) const { const double x = T * 1e-3; double s = kDeg * c[kDeg]; for (int i = kDeg - 1; i > 0; i--) s = s * x + i * c[i]; return s * 1e-3; }
    double enthalpy(double T) const { return energy(T) + R * T; }
    double T_from_energy(double u, double T, double tol = 1e-7) const {
      for (int i = 0; i < 8; i++) { const double d = (u - energy(T)) / cv(T); T = std::clamp(T + d, 150.0, 4000.0); if (d < tol && d > -tol) break; }
      return T;
    }
    double T_from_enthalpy(double h, double T, double tol = 1e-7) const {
      for (int i = 0; i < 8; i++) { const double d = (h - enthalpy(T)) / (cv(T) + R); T = std::clamp(T + d, 150.0, 4000.0); if (d < tol && d > -tol) break; }
      return T;
    }
  };
  Mix mix(double y_fuel, double y_burned) const {
    Mix m;
    const double ya = 1 - y_fuel - y_burned;
    for (int i = 0; i <= kDeg; i++) m.c[i] = ya * e[kAir][i] + y_fuel * e[kFuel][i] + y_burned * e[kBurned][i];
    m.R = ya * R[kAir] + y_fuel * R[kFuel] + y_burned * R[kBurned];
    return m;
  }
};

// Dynamic viscosity of air, Sutherland's law (F. M. White, Viscous Fluid Flow). Burned gas is within 10%.
inline double viscosity_Pa_s(double T) { return 1.716e-5 * (T / 273.15) * std::sqrt(T / 273.15) * (273.15 + 110.4) / (T + 110.4); }

// Laminar flame speed of iso-octane in air, m/s, with a residual gas mass fraction f.
// Fit for 300 to 950 K and 1 to 120 bar: https://par.nsf.gov/servlets/purl/10398261, as given in BUILD_PROMPT.md.
// The residual factor 1 - 2.1 f is that of Metghalchi and Keck, Combust. Flame 48, 1982, applied to mass fraction.
double laminar_flame_speed(double phi, double T_u, double p_Pa, double f);
// The older fit, for comparison only
double metghalchi_keck(double phi, double T_u, double p_Pa);
}  // namespace rl
