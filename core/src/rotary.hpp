// One flank of a rotor as a working chamber, and the ports it runs over. Chamber angle a: 0 is the top centre between
// exhaust and intake, 540 degrees the one where it burns, 1080 the cycle. The brief's angle is a - 540.
#pragma once
#include <vector>
#include "engine.hpp"
#include "rotor.hpp"

namespace rl {
// Walls: 0 the hot half of the housing and side plates (spark plugs to exhaust), 1 the rotor, 2 their cool half.
class RotorChamber final : public WorkingChamber {
 public:
  RotorChamber(const RotorGeometry& g, double split_rad, double slot_turbulence, bool leading_plug = true, bool trailing_plug = true);
  double cycle() const override { return 6 * kPi; }
  double fire() const override { return 3 * kPi; }
  double displacement() const override { return g_.displacement(); }
  double crevice() const override { return g_.crevice(); }
  double chamber(double a) const override { return g_.volume(a - 3 * kPi) - g_.crevice(); }
  double torque(double p_gauge, double a, double) const override { return p_gauge * g_.volume_rate(a - 3 * kPi); }  // the rotor's centre moves evenly on a circle: no inertia torque
  double position(double a) const override { return a; }
  double position(double, double a) const override { return a; }
  double wall(int k, double a) const override;
  int crevice_wall() const override { return 1; }  // the seals' gaps follow the flank; the cool half of the housing is not always there
  Cooling cooling(int k) const override;
  static double plug_angle(int k);                                         // rad along the housing: 0 the leading plug, 1 the trailing one
  static bool hot_half(const Point& p);                                    // of the housing
  double travel(double a) const override { return 0.5 * (1 - std::cos(2 * a / 3)); }
  double speed(double rpm) const override { return g_.R_m * rpm / 60 * 2 * kPi / 3; }  // m/s, tip of the rotor about its own centre
  double rubbing_speed(double rpm) const override { return seal_m_ * rpm / 60; }
  double heat_length_factor(double V) const override { return std::pow(depth(V), -0.2); }
  double eddy_length(double V) const override { return std::min(depth(V), 0.5 * g_.b_m); }
  double driven_flow(double a, double omega) const override;
  double next_spark(const Flame& f) const override { return plug_[0] && plug_[1] && !f.lit[1] ? f.spark + split_ : 1e9; }
  void ignite(Flame& f, double a, double V, double v_u, double unburned_kg, double kernel_kg) const override;
  double front(Flame& f, double V_e, double V, double a, double v_u, double grown = 0) const override;
  void advance(Flame& f, double gained_kg, double unreached_kg, double V, double a, double v_u) const override;
  void burned_walls(const Flame& f, double V_b, double V, double a, double wall[3]) const override;

  static constexpr int kSlices = 40;
  double depth(double V) const { return V / (g_.b_m * chord_); }           // m, mean height of the slot
  double plug_slice(int plug, double a) const;                             // where a plug is: 0 trailing apex, kSlices leading. Outside: past an apex
  double height(double s, double a) const;                                 // m
  double share(double s, double a) const;                                  // of the volume on the trailing side of s
  double gas_speed(double s, double a, double omega) const;                // m/s against the rotor, positive to the leading side
  const RotorGeometry& geometry() const { return g_; }
  double front_place(const Flame& f, int k, double V, double a, double v_u) const;  // slice of front k
 private:
  struct Row { float share[kSlices + 1], height[kSlices], wall[3][kSlices + 1], flow; };
  struct At { const Row *a, *b; double w; };
  At at(double a) const;
  double find(const At& r, double share) const;
  static double area_of(const At& r, double s, double b_m);
  static double second(const Flame& f) { const double held = f.from[0] + f.from[1]; return held > 0 ? f.from[1] / held : 0; }  // share of the trailing plug's flame
  void places(const Flame& f, const At& r, double V, double V_e, double second, double s[4]) const;
  RotorGeometry g_;
  double split_, slot_, chord_, seal_m_;
  bool plug_[2];
  std::vector<Row> rows_;  // every 2 degrees of the cycle
};

// Areas of ports against chamber angle. A side port is a hole in the side plate: the points that this chamber uncovers only
// between the stated angles. A peripheral port is a round hole in the housing that the apex seals sweep over. Both are scaled
// to the stated area.
class RotorPorts final : public Openings {
 public:
  RotorPorts(const RotorGeometry& g, const EngineSpec& s);
  void set_speed(double rpm) override;
  double intake(double a) override { return read(in_, a); }
  double exhaust(double a) override { return read(ex_, a); }
  double intake(int port, double a) override { return rpm_ >= from_rpm_[size_t(port)] ? read(stage_[size_t(port)], a) : 0; }
  double intake_closes() const override { return closes_; }
  double exhaust_opens() const override { return opens_; }
  double intake_lift(double a) const override { return read(in_, a) / full_in_; }
  double exhaust_lift(double a) const override { return read(ex_, a) / full_ex_; }
  void take_state(const Openings& o) override { *this = static_cast<const RotorPorts&>(o); }
  static std::vector<double> side(const RotorGeometry& g, double open_deg, double close_deg, std::vector<Point>* where = nullptr);        // share of full area, every degree of the cycle
  static std::vector<double> peripheral(double open_deg, double close_deg);
 private:
  static double read(const std::vector<double>& t, double a);
  std::vector<std::vector<double>> stage_;  // effective m2
  std::vector<double> from_rpm_, close_deg_;
  std::vector<double> in_, ex_;
  double rpm_ = 0, closes_ = 0, opens_ = 0, full_in_ = 1, full_ex_ = 1;
};
}  // namespace rl
