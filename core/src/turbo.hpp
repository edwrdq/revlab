// A turbocharger: a radial compressor and turbine on one shaft, with a wastegate. Gas in SI units throughout.
#pragma once
#include "pipes.hpp"
#include "spec.hpp"

namespace rl {
// Shape of the compressor map, without dimensions. Head coefficient psi = isentropic enthalpy rise / U^2 against flow
// coefficient phi = m / (rho A U), U the speed of the wheel's rim and A the area of its eye.
// Measured on a BBC VTR 160 turbocharger at 18,000, 21,000 and 23,000 rpm: J. T. Gravdahl, F. Willems, B. de Jager,
// O. Egeland, "Modeling for surge control of centrifugal compressors: comparison with experiment", IEEE CDC 2000, fig. 4 and
// table 1. The 18 points read from the figure fall on one curve when three things are taken out: the peak of psi, which is the
// same at all speeds within 0.3%; the flow at the peak, phi ~ sqrt(Ma); and the width from there to choke, ~ Ma^-1.4, with Ma
// = U / a. The two powers are fitted to those points. Left of the peak no steady flow was measured; there it is the curve they
// calculated.
struct CompressorShape {
  static constexpr double kPsiPeak = 0.652;
  static constexpr double kSlip = 0.901;      // work put in / U^2: slip factor 1 - 0.63 pi / Z for Z = 20 blades (Stanitz)
  static constexpr double kChoke = 1.0;       // z where the measured lines end
  static double head(double z);               // psi / psi at the peak. z below 0: phi / phi at the peak - 1; above: the same over the width
  static double head_slope(double z);
};

struct TurboSize {
  // compressor: phi at the peak and the width from there to choke hold at rim Mach number `mach`
  double wheel_m = 0.06, eye_m2 = 0.0012, phi_peak = 0.18, width = 1.8, mach = 1.1;
  double turbine_m2 = 5e-4, turbine_wheel_m = 0.055, wastegate_m2 = 6e-4, inertia_kg_m2 = 3e-5;
  // Chooses both wheels for an engine: see DECISIONS.md.
  static TurboSize fit(const EngineSpec& s, int turbos);
};

class Turbo {
 public:
  explicit Turbo(const TurboSize& s) : size(s) {}
  TurboSize size;
  double omega = 3000;        // rad/s
  double flow = 0;            // kg/s through the compressor
  double gate = 0;            // wastegate, 0 shut to 1 open
  // One step of the compressor: from its inlet volume to the charge volume. The gas in its passages has inertia, so with too
  // little flow for its speed it surges by itself. cooler: share of the way back to T_cool that the intercooler takes the charge.
  void compress(Reservoir& in, Reservoir& out, double cooler, double T_cool, double dt);
  // One step of the turbine with its wastegate, from the collector to the pipe behind it. The mean over a pulse comes out right
  // because every step is taken by itself.
  void expand(Reservoir& in, Reservoir& out, double dt);
  // The shaft. hurry (1/s), for Solve: it also moves by that much of the relative difference of its mean powers. That only
  // shortens the way to the same steady state, where they are equal.
  void turn(double dt, double hurry = 0);
  // Where a flow lies on the map: -1 none, 0 the peak (surge begins to its left), 1 choke
  double place(double m, double T1, double rho1, double* slope = nullptr) const;
  double flow_at(double z, double T1, double rho1) const;  // the other way round
  double pressure_ratio(double m, double T1, double rho1, double gamma, double* slope = nullptr) const;
  double rim() const { return std::max(omega, 500.0) * 0.5 * size.wheel_m; }
  double rpm() const { return omega * 60 / (2 * kPiPipe); }

  // sums over an engine cycle
  struct Sum { double t = 0, shaft_in = 0, shaft_out = 0, m = 0, ratio = 0, z = 0, z_min = 1e9, z_max = -1e9, back_s = 0, T_out = 0, eta_c = 0, gate = 0, omega = 0; } sum, last;
  void end_cycle() { last = sum; sum = Sum(); }
  double power_t = 0, power_c = 0;  // W, this step
  double mean_t = 0, mean_c = 0;    // W, for hurry
};
}  // namespace rl
