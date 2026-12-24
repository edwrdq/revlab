#include "rotor.hpp"
#include <algorithm>
#include <cmath>

namespace rl {
Point RotorGeometry::apex(double th, int k) const {
  const Point c = centre(th);
  const double a = apex_housing_angle(th, k);
  return {c.x + R_m * std::cos(a), c.y + R_m * std::sin(a)};
}
double RotorGeometry::seal_speed(double rpm) const {
  // length of the housing, which an apex travels in three turns of the shaft
  const int n = 720;
  double L = 0;
  for (int i = 0; i < n; i++) { const double a = 2 * kPi * (i + 0.5) / n; L += std::sqrt(9 * e_m * e_m + R_m * R_m + 6 * e_m * R_m * std::cos(2 * a)) * 2 * kPi / n; }
  return L * rpm / 60 / 3;
}
Point RotorGeometry::flank(double u) const {
  const double r = 2 * e_m * std::sin(1.5 * u), s = 3 * e_m * std::cos(1.5 * u) / R_m;
  const double radial = R_m - r * std::sqrt(1 - s * s), across = -r * s;
  return {radial * std::cos(u) - across * std::sin(u), radial * std::sin(u) + across * std::cos(u)};
}
double RotorGeometry::flank_radius(double psi) const {
  psi = std::clamp(psi, 0.0, 2 * kPi / 3);
  // the angle of a flank point differs from u by little and grows with it: bisect
  double lo = 0, hi = 2 * kPi / 3;
  for (int i = 0; i < 48; i++) { const double u = 0.5 * (lo + hi); const Point p = flank(u); if (std::atan2(p.y, p.x) < psi) lo = u; else hi = u; }
  const Point p = flank(0.5 * (lo + hi));
  return std::hypot(p.x, p.y);
}
double RotorGeometry::housing_radius(double psi, double th) const {
  const Point c = centre(th);
  const double dir = rotor_angle(th) + psi, dx = std::cos(dir), dy = std::sin(dir);
  // the housing point in this direction from the rotor centre: its own angle is within asin(4e/R) of it
  double lo = dir - 0.9, hi = dir + 0.9;
  for (int i = 0; i < 48; i++) { const double a = 0.5 * (lo + hi); const Point h = housing(a); if (dx * (h.y - c.y) - dy * (h.x - c.x) < 0) lo = a; else hi = a; }
  const Point h = housing(0.5 * (lo + hi));
  return std::hypot(h.x - c.x, h.y - c.y);
}
static double area_between(const RotorGeometry& g, double th, double extra) {  // m2, housing to perfect flank, less a layer
  const int n = 480;
  double A = 0;
  for (int i = 0; i < n; i++) { const double psi = 2 * kPi / 3 * (i + 0.5) / n, h = g.housing_radius(psi, th), f = g.flank_radius(psi) - extra; A += 0.5 * (h * h - f * f) * (2 * kPi / 3 / n); }
  return A;
}
double RotorGeometry::perfect_smallest() const { return area_between(*this, 0, 0) * b_m; }
double RotorGeometry::largest_compression() const { return 1 + displacement() / (area_between(*this, 0, clearance_m) * b_m + crevice()); }
double RotorGeometry::recess_volume() const { return smallest() - crevice() - perfect_smallest(); }

// The recess is a trough in the middle of the flank, from 20 to 100 degrees after the trailing apex, with smooth ends:
// depth goes with sin^2. Its depth is what gives the compression. Real ones are narrower than the rotor and deeper. Estimate.
static constexpr double kFrom = 20 * kDeg, kTo = 100 * kDeg;
static double trough(double psi) { if (psi <= kFrom || psi >= kTo) return 0; const double s = std::sin(kPi * (psi - kFrom) / (kTo - kFrom)); return s * s; }
double RotorGeometry::recess_depth() const {
  // area taken from the rotor: integral of f d - d^2 / 2, with d = clearance + depth * trough
  const int n = 480;
  const double want = recess_volume() / b_m;
  auto area = [&](double depth) { double A = 0; for (int i = 0; i < n; i++) { const double psi = 2 * kPi / 3 * (i + 0.5) / n, d = clearance_m + depth * trough(psi); A += (flank_radius(psi) * d - 0.5 * d * d) * (2 * kPi / 3 / n); } return A; };
  if (area(0) >= want) return 0;
  double lo = 0, hi = 0.5 * (R_m - 2 * e_m);
  for (int i = 0; i < 48; i++) { const double d = 0.5 * (lo + hi); if (area(d) < want) lo = d; else hi = d; }
  return 0.5 * (lo + hi);
}
double RotorGeometry::recess(double psi) const { return clearance_m + recess_depth() * trough(psi); }

std::vector<Point> RotorGeometry::housing_outline(int n) const {
  std::vector<Point> o;
  for (int i = 0; i < n; i++) o.push_back(housing(2 * kPi * i / n));
  return o;
}
std::vector<Point> RotorGeometry::rotor_shape(int n) const {
  std::vector<Point> o;
  const double depth = recess_depth();
  for (int k = 0; k < 3; k++) for (int i = 0; i < n; i++) {
    const double psi = 2 * kPi / 3 * i / n, r = flank_radius(psi) - (i ? clearance_m + depth * trough(psi) : 0), a = k * 2 * kPi / 3 + psi;
    o.push_back({r * std::cos(a), r * std::sin(a)});
  }
  return o;
}
std::vector<Point> RotorGeometry::place(const std::vector<Point>& shape, double th) const {
  const Point c = centre(th);
  const double a = rotor_angle(th), cs = std::cos(a), sn = std::sin(a);
  std::vector<Point> o;
  o.reserve(shape.size());
  for (const Point& p : shape) o.push_back({c.x + p.x * cs - p.y * sn, c.y + p.x * sn + p.y * cs});
  return o;
}
}  // namespace rl
