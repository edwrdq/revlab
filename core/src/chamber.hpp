// The working chamber: what the gas in it needs to know about the metal around it. A piston in a cylinder is one kind, a
// flank of a rotor in its housing another. Everything else (gas, chemistry, flame speed, pipes, dyno, sound) is shared.
// Shaft angle of a chamber: 0 is the smallest volume between exhaust and intake, fire() the one where it burns, cycle()
// the angle after which it all repeats.
#pragma once
#include <cmath>
#include <memory>
#include <vector>

namespace rl {
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kDeg = kPi / 180;

class WorkingChamber {
 public:
  virtual ~WorkingChamber() = default;
  // ---- cycle ----
  virtual double cycle() const = 0;                 // rad
  virtual double fire() const = 0;                  // rad
  double turns() const { return cycle() / (2 * kPi); }
  // ---- volume ----
  virtual double displacement() const = 0;          // m3, largest less smallest volume
  virtual double crevice() const = 0;               // m3 of narrow gaps, part of the smallest volume
  virtual double chamber(double th) const = 0;      // m3, without the crevices
  virtual double torque(double p_gauge, double th, double omega) const = 0;  // N m on the shaft, from gas and moving parts
  // ---- walls: three of them, each with its own temperature ----
  // A position is what the wall and flame areas depend on. A piston's is its distance from the top.
  virtual double position(double th) const = 0;
  virtual double position(double V, double th) const = 0;  // the same where the chamber's volume is known
  // ---- flame ----
  // Where the flame is, for chambers in which its volume alone doesn't say. A piston's is a ball around one plug.
  struct Flame {
    double left[3] = {0, 0, 0};    // kg the flame has not reached: trailing side, between two flames, leading side
    double from[2] = {0, 0};       // kg taken in by the flame of the leading and of the trailing plug
    bool lit[2] = {false, false};
    double spark = 0;              // rad
    double front[4] = {0, 0, 0, 0};// m2 of each front, trailing to leading
  };
  virtual double next_spark(const Flame&) const { return 1e9; }  // rad, where a second plug fires
  virtual void ignite(Flame&, double th, double V, double v_u, double unburned_kg, double kernel_kg) const { (void)th; (void)V; (void)v_u; (void)unburned_kg; (void)kernel_kg; }
  // m2, for a flame that holds V_e and has grown by `grown` since f.front was worked out
  virtual double front(Flame& f, double V_e, double V, double pos, double v_u, double grown = 0) const = 0;
  virtual void advance(Flame& f, double gained_kg, double unreached_kg, double V, double th, double v_u) const { (void)f; (void)gained_kg; (void)unreached_kg; (void)V; (void)th; (void)v_u; }
  virtual void burned_walls(const Flame& f, double V_b, double V, double pos, double wall[3]) const = 0;  // m2 behind the flame
  virtual double wall(int k, double pos) const = 0;        // m2, all of it
  virtual int crevice_wall() const { return 2; }           // the wall along which the narrow gaps open: a piston's bore
  struct Cooling { double K, m2K_W, m2; };                 // coolant, resistance of the metal, mean area
  virtual Cooling cooling(int k) const = 0;
  virtual double travel(double th) const = 0;              // 0 smallest to 1 largest volume, for the picture
  // ---- scales ----
  virtual double speed(double rpm) const = 0;       // m/s: mean piston speed, or what does its work
  virtual double rubbing_speed(double rpm) const { return speed(rpm); }  // m/s, for friction
  virtual double heat_length_factor(double V) const = 0;  // (length in the heat transfer law)^-0.2
  virtual double eddy_length(double V) const = 0;   // m, largest eddies
  virtual double driven_flow(double th, double omega) const { (void)th; (void)omega; return 0; }  // J/kg of mean flow that the moving walls keep up by themselves
};

// When and how far the ports of a chamber are open. Areas are effective, in m2.
class Openings {
 public:
  virtual ~Openings() = default;
  virtual void set_speed(double rpm) = 0;           // cams, or port stages, that change with speed
  virtual double intake(double th) = 0;
  virtual double exhaust(double th) = 0;
  virtual double intake(int port, double th) { (void)port; return intake(th); }  // of one port, where each has its own runner
  virtual double intake_closes() const = 0;         // rad
  virtual double exhaust_opens() const = 0;         // rad
  virtual double intake_lift(double th) const = 0;  // 0 to about 1, for the picture
  virtual double exhaust_lift(double th) const = 0;
  virtual void take_state(const Openings& o) = 0;
};
}  // namespace rl
