#include "turbo.hpp"
#include <cmath>

namespace rl {
namespace {
constexpr double kPi_ = kPiPipe;
// z, psi / psi peak. From z = 0 on, read off the collapsed points.
constexpr double kX[] = {-1, -0.75, -0.5, -0.25, 0, 0.10, 0.20, 0.36, 0.51, 0.64, 0.82, 0.98};
constexpr double kH[] = {0.815, 0.845, 0.915, 0.975, 1.0, 0.999, 0.993, 0.965, 0.919, 0.860, 0.741, 0.535};
constexpr int kN = 12;
struct Slopes {  // monotone cubic (Fritsch and Carlson, SIAM J. Numer. Anal. 17, 1980)
  double d[kN];
  constexpr Slopes() : d() {
    double s[kN - 1] = {};
    for (int i = 0; i + 1 < kN; i++) s[i] = (kH[i + 1] - kH[i]) / (kX[i + 1] - kX[i]);
    d[0] = 0; d[kN - 1] = s[kN - 2];
    for (int i = 1; i + 1 < kN; i++) d[i] = s[i - 1] * s[i] <= 0 ? 0 : 2 * s[i - 1] * s[i] / (s[i - 1] + s[i]);
  }
};
constexpr Slopes kS;
constexpr double kBearing = 0.97;       // mechanical efficiency. Estimate; the paper above uses 0.99 for a larger machine
constexpr double kTurbineBest = 0.70;   // peak total to static efficiency of a small radial turbine. Estimate
constexpr double kBestSpeedRatio = 0.68;  // rim speed over the speed of a free expansion where that peak lies: near 1 / sqrt(2) for a radial inflow turbine
}  // namespace

double CompressorShape::head(double x) {
  if (x < -1) return kH[0] + 0.6 * (x + 1) * (x + 1);  // blown backwards it is a throttle that turns against the flow
  if (x >= kX[kN - 1]) return kH[kN - 1] + kS.d[kN - 1] * (x - kX[kN - 1]) * (1 + 2 * (x - kX[kN - 1]));  // choke: straight on, then steeper
  int i = 0;
  while (x > kX[i + 1]) i++;
  const double h = kX[i + 1] - kX[i], t = (x - kX[i]) / h, t2 = t * t, t3 = t2 * t;
  return (2 * t3 - 3 * t2 + 1) * kH[i] + (t3 - 2 * t2 + t) * h * kS.d[i] + (3 * t2 - 2 * t3) * kH[i + 1] + (t3 - t2) * h * kS.d[i + 1];
}
double CompressorShape::head_slope(double x) { const double d = 1e-4; return (head(x + d) - head(x - d)) / (2 * d); }

// Rules, all estimates. The first version had 72% in place of 90%, and 40% of the speed limit for the turbine was tried too. Both
// surged a 2 litre four between 3,000 and 5,000 rpm, but the solver's shaft was then stepped too roughly and helped it to surge.
// - Compressor: at 92% of the speed limit and full boost it works at 90% of the way from the peak of its map to choke.
// - Its map is 1.8 times as wide from the peak to choke as the VTR's, whose diffuser has 45 vanes. Car turbos have none.
// - Turbine: just large enough to make full boost at half the speed limit.
// - Shaft inertia 3e-5 kg m2 for a 60 mm wheel, with the fifth power of size.
TurboSize TurboSize::fit(const EngineSpec& s, int turbos) {
  TurboSize z;
  const double boost = std::max(s.boost_bar, 0.15), p1 = 97000, T1 = 298, R = 287, cp = 1005, rho = p1 / (R * T1);
  const double ratio = (99000 + 1e5 * boost + 3000) / p1, cooler = s.intercooler;
  const double head = cp * T1 * (std::pow(ratio, 0.2857) - 1);
  const double T2 = T1 * (1 + (std::pow(ratio, 0.2857) - 1) / 0.70), Tc = T2 - cooler * (T2 - T1), rho_c = (99000 + 1e5 * boost) / (R * Tc);
  const double per_s = s.swept_m3() / (s.cycle_deg() / 360) / 60;  // m3 per second per rpm
  const double full = 0.92 * s.limit_rpm * per_s * 0.95 * rho_c / turbos;
  const double psi = CompressorShape::kPsiPeak * CompressorShape::head(0.90), U = std::sqrt(head / psi);
  z.mach = U / std::sqrt(1.4 * R * T1);
  z.eye_m2 = full / (rho * U * z.phi_peak * (1 + 0.90 * z.width));
  z.wheel_m = std::sqrt(z.eye_m2 / 0.336);  // eye: 0.70 of the wheel outside, 0.25 inside
  // turbine
  const double early = 0.5 * s.limit_rpm * per_s * 0.95 * rho_c / turbos, mt = early * (1 + 1 / s.afr), T3 = 1050, cpe = 1200, Re = 288, p4 = 108000;
  const double need = early * head / 0.65 / kBearing / (0.60 * mt * cpe * T3);
  const double pr = std::pow(std::max(1 - need, 0.3), -1.333 / 0.333), p3 = p4 * pr;
  z.turbine_m2 = mt * std::sqrt(Re * T3) / (p3 * nozzle_psi(1 / pr, nozzle_gamma(1.333)));
  z.turbine_wheel_m = 0.92 * z.wheel_m;
  z.wastegate_m2 = 1.3 * z.turbine_m2;
  z.inertia_kg_m2 = 3e-5 * std::pow(z.wheel_m / 0.06, 5) * s.turbo_inertia;
  if (s.compressor_mm > 0) { z.wheel_m = s.compressor_mm * 1e-3; z.eye_m2 = 0.336 * z.wheel_m * z.wheel_m; }
  if (s.turbine_cm2 > 0) { z.turbine_m2 = s.turbine_cm2 * 1e-4; z.wastegate_m2 = 1.3 * z.turbine_m2; }
  return z;
}

double Turbo::place(double m, double T1, double rho1, double* slope) const {
  const double U = rim(), M = U / std::sqrt(1.4 * 287 * T1) / size.mach, k = 1 / (rho1 * size.eye_m2 * U * size.phi_peak * std::sqrt(M)), q = m * k - 1;
  const double w = q <= 0 ? 1 : std::pow(M, 1.4) / size.width;
  if (slope) *slope = k * w;
  return q * w;
}
double Turbo::flow_at(double z, double T1, double rho1) const {
  double k = 0; (void)place(0, T1, rho1, &k);  // left of the peak
  const double M = rim() / std::sqrt(1.4 * 287 * T1) / size.mach;
  return (1 + (z <= 0 ? z : z * size.width / std::pow(M, 1.4))) / k;
}
double Turbo::pressure_ratio(double m, double T1, double rho1, double gamma, double* slope) const {
  double dz = 0;
  const double z = place(m, T1, rho1, &dz), e = gamma / (gamma - 1), c = CompressorShape::kPsiPeak * rim() * rim() / (1005 * T1), b = std::max(1 + c * CompressorShape::head(z), 0.2);
  if (slope) *slope = e * std::pow(b, e - 1) * c * CompressorShape::head_slope(z) * dz;
  return std::pow(b, e);
}
void Turbo::compress(Reservoir& in, Reservoir& out, double cooler, double T_cool, double dt) {
  const double rho1 = in.p / (in.R * in.T), U = rim();
  double slope = 0;
  const double r = pressure_ratio(flow, in.T, rho1, in.gamma, &slope);
  // The intercooler and its pipes lose 5 kPa at the flow of the map's choke. Estimate.
  const double full = flow_at(1, in.T, rho1), K = 5000 / (full * full);
  const double push = r * in.p - out.p - K * flow * std::fabs(flow), AL = size.eye_m2 / (6 * size.wheel_m);  // passages six wheels long. Estimate
  const double stiff = std::max(0.0, -slope * in.p + 2 * K * std::fabs(flow));
  flow += dt * AL * push / (1 + dt * AL * stiff);
  flow = std::clamp(flow, -0.5 * full, 1.3 * full);
  const double dm = flow * dt;
  power_c = std::fabs(flow) * CompressorShape::kSlip * U * U;
  if (dm > 0) {
    const double h2 = in.h + CompressorShape::kSlip * U * U, T2 = in.T + CompressorShape::kSlip * U * U / 1005, h = h2 - cooler * 1005 * std::max(T2 - T_cool, 0.0);
    in.dm -= dm; in.dmf -= dm * in.yf; in.dmb -= dm * in.yb; in.dH -= dm * in.h; in.out += dm;
    out.dm += dm; out.dmf += dm * in.yf; out.dmb += dm * in.yb; out.dH += dm * h;
    sum.T_out += dm * T2;
  } else {
    const double b = -dm;
    out.dm -= b; out.dmf -= b * out.yf; out.dmb -= b * out.yb; out.dH -= b * out.h; out.out += b;
    in.dm += b; in.dmf += b * out.yf; in.dmb += b * out.yb; in.dH += b * (out.h + CompressorShape::kSlip * U * U);
    sum.back_s += dt;
  }
  const double z = place(flow, in.T, rho1);
  sum.m += dm; sum.ratio += out.p / in.p * dt; sum.z += z * dt; sum.z_min = std::min(sum.z_min, z); sum.z_max = std::max(sum.z_max, z);
  sum.t += dt; sum.gate += gate * dt; sum.omega += omega * dt;
}
void Turbo::expand(Reservoir& in, Reservoir& out, double dt) {
  power_t = 0;
  const double m = orifice(in, out, size.turbine_m2, dt);
  if (m > 0 && in.p > out.p) {
    const double cp = in.gamma * in.R / (in.gamma - 1), ideal = cp * in.T * (1 - std::exp((in.gamma - 1) / in.gamma * std::log(out.p / in.p)));
    // Efficiency against speed ratio is a parabola through zero, as in the usual engine models (N. Watson, M. S. Janota,
    // Turbocharging the Internal Combustion Engine, 1982).
    const double q = omega * 0.5 * size.turbine_wheel_m / std::sqrt(2 * std::max(ideal, 100.0)) / kBestSpeedRatio, eta = kTurbineBest * std::max(q * (2 - q), -0.5);
    power_t = m * ideal * eta;
    out.dH -= power_t * dt;
  }
  if (gate > 0) orifice(in, out, size.wastegate_m2 * gate, dt);
}
void Turbo::turn(double dt, double hurry) {
  const double got = kBearing * power_t;
  sum.shaft_in += got * dt; sum.shaft_out += power_c * dt;
  omega = std::max(omega + (got - power_c) / (size.inertia_kg_m2 * omega) * dt, 500.0);
  if (hurry > 0) {
    const double f = std::min(5 * hurry * dt, 1.0);  // over about a cycle
    mean_t += f * (got - mean_t); mean_c += f * (power_c - mean_c);
    if (mean_c > 1) omega *= 1 + hurry * dt * std::clamp((mean_t - mean_c) / mean_c, -0.4, 0.4);
  }
}
}  // namespace rl
