// Shape of a Wankel engine: housing, rotor flank with its recess, and the three chambers between them.
// Shaft angle th in radians: 0 is the top centre where the charge burns, of the chamber in question. The housing's long axis
// is x, the chamber burns on the +y side, and everything turns anticlockwise. Lead and trail follow the rotation.
#pragma once
#include <vector>
#include "chamber.hpp"

namespace rl {
struct Point { double x = 0, y = 0; };

struct RotorGeometry {
  double e_m = 0.015, R_m = 0.105, b_m = 0.080, compression = 10;  // eccentricity, generating radius, width
  // Gas in the gaps at the seals, part of the smallest volume: 0.57 cm3 per chamber of a 663 cm3 engine (NASA TM/CR of
  // 1992, NTRS 19920011408). Scaled with the swept volume.
  double crevice_share = 0.57 / 663;
  // Room between flank and housing at the waist when hot. Estimate.
  double clearance_m = 0.15e-3;

  double displacement() const { return 3 * std::sqrt(3.0) * e_m * R_m * b_m; }
  double smallest() const { return displacement() / (compression - 1); }
  double volume(double th) const { return smallest() + 0.5 * displacement() * (1 - std::cos(2 * th / 3)); }
  double volume_rate(double th) const { return displacement() / 3 * std::sin(2 * th / 3); }  // m3 per rad
  double crevice() const { return crevice_share * displacement(); }
  double seal_lean() const { return std::asin(3 * e_m / R_m); }     // rad, the most an apex seal leans
  double seal_speed(double rpm) const;                              // m/s, mean speed of an apex along the housing

  Point housing(double a) const { return {e_m * std::cos(3 * a) + R_m * std::cos(a), e_m * std::sin(3 * a) + R_m * std::sin(a)}; }
  Point centre(double th) const { const double a = kPi / 2 + th; return {e_m * std::cos(a), e_m * std::sin(a)}; }
  double rotor_angle(double th) const { return (kPi / 2 + th) / 3; }  // direction of the chamber's trailing apex
  Point apex(double th, int k) const;                               // 0 trailing, 1 leading, 2 the one opposite
  double apex_housing_angle(double th, int k) const { return rotor_angle(th) + k * 2 * kPi / 3; }  // `a` of housing() where it touches

  // Flank from one apex (u = 0) to the next (u = 120 degrees), rotor centre at the origin, first apex on +x. The inner
  // envelope of the housing: seen from the rotor, the housing passes the direction u on a circle of radius 2 e |sin 1.5u|
  // around the point R (cos u, sin u), and the envelope of circles is known in closed form.
  Point flank(double u) const;                                      // a perfect flank, touching
  double flank_radius(double psi) const;                            // the same against the angle at the rotor centre
  double housing_radius(double psi, double th) const;               // from the rotor centre to the housing, psi from the trailing apex
  double recess(double psi) const;                                  // m the real flank lies below the perfect one, clearance included
  double recess_volume() const;                                     // m3 the recess must have to reach the compression
  double largest_compression() const;                               // what the flank allows with the clearance alone
  std::vector<Point> housing_outline(int n) const;
  std::vector<Point> rotor_shape(int n_per_flank) const;            // its centre at the origin, first apex on +x
  std::vector<Point> place(const std::vector<Point>& shape, double th) const;  // where it is at this shaft angle
  std::vector<Point> rotor_outline(double th, int n_per_flank) const { return place(rotor_shape(n_per_flank), th); }
 private:
  double perfect_smallest() const;                                  // m3 left by a perfect flank at top centre
  double recess_depth() const;
};
}  // namespace rl
