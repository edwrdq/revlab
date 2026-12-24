// Rotor geometry against revlab-rotary/reference and against itself.
#include <algorithm>
#include <cmath>
#include "rotor.hpp"
#include "test.hpp"
using namespace rl;

namespace {
double polygon_area(const std::vector<Point>& p) { double A = 0; for (size_t i = 0; i < p.size(); i++) { const Point &a = p[i], &b = p[(i + 1) % p.size()]; A += 0.5 * (a.x * b.y - b.x * a.y); } return std::fabs(A); }
// Chamber k (0 the one in question, 1 the one ahead, 2 the one behind) from the outlines as drawn, m3
constexpr int kFine = 1500;
double drawn_volume(const RotorGeometry& g, const std::vector<Point>& shape, double th, int k) {
  const int n = kFine;
  const auto rotor = g.place(shape, th);
  std::vector<Point> p;
  const double a0 = g.apex_housing_angle(th, k), a1 = a0 + 2 * kPi / 3;
  for (int i = 0; i <= n; i++) p.push_back(g.housing(a0 + (a1 - a0) * i / n));
  for (int i = n - 1; i > 0; i--) p.push_back(rotor[size_t(k * n + i)]);
  return polygon_area(p) * g.b_m + g.crevice();
}
std::vector<RotorGeometry> extremes() {
  std::vector<RotorGeometry> v;
  for (double e : {11.0, 14.0, 17.0}) for (double R : {85.0, 102.0, 120.0}) for (double b : {50.0, 90.0}) for (double cr : {7.5, 11.0}) {
    if (R < 6 * e) continue;
    RotorGeometry g; g.e_m = e * 1e-3; g.R_m = R * 1e-3; g.b_m = b * 1e-3; g.compression = std::min(cr, g.largest_compression());
    v.push_back(g);
  }
  return v;
}
}  // namespace

TEST(R(1), "Positions and volume") {
  const RotorGeometry g;
  const Csv t = read_csv("rotary_13b_geometry.csv");
  double centre = 0, apex = 0, volume = 0;
  for (size_t r = 0; r < t.rows.size(); r++) {
    const double th = t.num(r, "shaft_deg_after_tdc") * kDeg;
    const Point c = g.centre(th), a = g.apex(th, 1), b = g.apex(th, 0);
    centre = std::max(centre, std::hypot(c.x * 1e3 - t.num(r, "rotor_centre_x_mm"), c.y * 1e3 - t.num(r, "rotor_centre_y_mm")));
    apex = std::max({apex, std::hypot(a.x * 1e3 - t.num(r, "apex_lead_x_mm"), a.y * 1e3 - t.num(r, "apex_lead_y_mm")), std::hypot(b.x * 1e3 - t.num(r, "apex_trail_x_mm"), b.y * 1e3 - t.num(r, "apex_trail_y_mm"))});
    volume = std::max(volume, std::fabs(g.volume(th) * 1e6 / t.num(r, "chamber_volume_cc") - 1));
  }
  note("13B: %.1f cm3 a chamber, seals lean up to %.1f degrees", g.displacement() * 1e6, g.seal_lean() / kDeg);
  check_max("rotor centre, worst distance", centre, 0.01, " mm");
  check_max("apexes, worst distance", apex, 0.01, " mm");
  check_max("chamber volume, worst error", 100 * volume, 0.05, "%");
}

TEST(R(1), "Rotor flank") {
  const RotorGeometry g;
  const Csv t = read_csv("rotary_13b_flank.csv");
  double worst = 0;
  for (size_t r = 0; r < t.rows.size(); r++) worst = std::max(worst, std::fabs(g.flank_radius(t.num(r, "angle_from_apex_deg") * kDeg) * 1e3 - t.num(r, "flank_radius_mm")));
  check_max("against the reference, worst", worst, 0.05, " mm");
  // The inner envelope found by turning the rotor: the least room the housing leaves in each direction
  double off = 0;
  for (int i = 1; i < 60; i++) {
    const double psi = 2 * kPi / 3 * i / 60;
    double least = 1;
    for (int k = 0; k < 10800; k++) least = std::min(least, g.housing_radius(psi, k * 0.1 * kDeg));
    off = std::max(off, std::fabs(least - g.flank_radius(psi)));
  }
  check_max("closed form against the envelope found by turning", off * 1e3, 0.005, " mm");
}

TEST(R(1), "Volume of the drawn outlines") {
  const RotorGeometry g;
  const auto shape = g.rotor_shape(kFine);
  double worst = 0, sum = 0;
  const double total = g.volume(0) + g.volume(2 * kPi) + g.volume(-2 * kPi);
  for (int d = 0; d < 1080; d += 3) {
    const double th = d * kDeg;
    worst = std::max(worst, std::fabs(drawn_volume(g, shape, th, 0) / g.volume(th) - 1));
    sum = std::max(sum, std::fabs((g.volume(th) + g.volume(th + 2 * kPi) + g.volume(th - 2 * kPi)) / total - 1));
  }
  note("a perfect flank would give %.2f:1 with %.1f cm3 left; the recess is %.1f cm3", 1 + g.displacement() / (g.smallest() - g.recess_volume() - g.crevice()), 1e6 * (g.smallest() - g.recess_volume() - g.crevice()), 1e6 * g.recess_volume());
  check_max("drawn against the formula, worst angle", 100 * worst, 0.2, "%");
  check_max("the three volumes of a rotor, change of their sum over a turn", sum, 1e-12);
}

TEST(R(1), "Rotor inside its housing") {
  double off = 0, cut = 0, lean = 0, sum = 0, volume = 0; int n = 0;
  for (const RotorGeometry& g : extremes()) {
    n++;
    lean = std::max(lean, g.seal_lean() / kDeg);
    const auto shape = g.rotor_shape(kFine), coarse = g.rotor_shape(60);
    const double total = drawn_volume(g, shape, 0, 0) + drawn_volume(g, shape, 0, 1) + drawn_volume(g, shape, 0, 2);
    for (int d = 0; d < 1080; d += 6) {
      const double th = d * kDeg;
      const Point c = g.centre(th);
      for (int k = 0; k < 3; k++) { const Point a = g.apex(th, k), h = g.housing(g.apex_housing_angle(th, k)); off = std::max(off, std::hypot(a.x - h.x, a.y - h.y)); }
      const auto o = g.place(coarse, th);
      for (size_t i = 0; i < o.size(); i++) {
        double psi = std::atan2(o[i].y - c.y, o[i].x - c.x) - g.rotor_angle(th);
        cut = std::max(cut, std::hypot(o[i].x - c.x, o[i].y - c.y) - g.housing_radius(psi, th));
      }
      if (d % 60 == 0) { sum = std::max(sum, std::fabs((drawn_volume(g, shape, th, 0) + drawn_volume(g, shape, th, 1) + drawn_volume(g, shape, th, 2)) / total - 1)); volume = std::max(volume, std::fabs(drawn_volume(g, shape, th, 0) / g.volume(th) - 1)); }
    }
  }
  note("%d rotors: eccentricity 11 to 17, radius 85 to 120 and at least 6 e, width 50 to 90 mm, 7.5 to 11:1", n);
  check_max("apexes off the housing, worst", off * 1e3, 1e-6, " mm");
  check_max("rotor into the housing, deepest", cut * 1e3, 1e-3, " mm");
  check_max("seal lean", lean, 30 + 1e-9, " degrees");
  check_max("drawn volume against the formula", 100 * volume, 0.2, "%");
  check_max("drawn volumes, change of their sum", 100 * sum, 0.05, "%");
}
