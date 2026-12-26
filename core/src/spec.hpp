// What an engine is made of. Files give what is known; the rest follows from bore, stroke and layout.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "json.hpp"

namespace rl {
enum class Layout { Inline, V, Flat, Rotary };

struct Lobe { double duration_deg = 240, lift_mm = 9, centre_deg = 110; };  // crank degrees from first to last movement; centre after (intake) or before (exhaust) top centre
struct CamSet { Lobe intake, exhaust; };

// A port of a rotary engine. Angles are those of the chamber: 0 top centre between exhaust and intake, 270 end of intake,
// 540 firing top centre, 810 end of expansion, 1080 the cycle.
struct RotorPort { double area_cm2 = 10, open_deg = 0, close_deg = 330, from_rpm = 0; bool peripheral = false;   // an opening beside a side port that starts earlier and feeds the same runner: a bridge port. 0: none
  double bridge_cm2 = 0, bridge_open_deg = 0, bridge_close_deg = 0;
};

// A tuning table over speed and load (manifold pressure in bar), straight lines between its points. Empty: no change anywhere.
struct TuneMap {
  std::vector<double> rpm, load, v;  // v: a row per load
  bool empty() const { return v.empty(); }
  double at(double rpm, double load_bar, double none) const;
};

// Whose measured intake flow and friction an engine is given (docs/BREATHING_DATA.md, F and G). None: the laws of before those
// measurements, with the calibrated constants. A rotary has its own laws and ignores this.
enum class Measured { None, F20B, F20C };

struct EngineSpec {
  std::string id, name;
  Layout layout = Layout::Inline;
  int cylinders = 4;
  double bore_mm = 86, stroke_mm = 86, rod_mm = 0, pin_offset_mm = 0, compression = 11, valve_angle_deg = 0;
  double bank_angle_deg = 0;
  // crank: one entry per cylinder. A cylinder is at top centre when its pin points along its bore.
  std::vector<int> bank;          // 0 or 1
  std::vector<double> pin_deg;    // pin angle on the crank
  std::vector<int> firing_order;  // cylinder numbers from 1
  std::vector<double> bank_deg;   // direction of each bank
  // valves
  int intake_valves = 2, exhaust_valves = 2;
  double intake_valve_mm = 0, exhaust_valve_mm = 0;
  Measured measured = Measured::F20B;  // file key "measured": "f20c", "f20b" or "none"
  CamSet low, high;
  double crossover_rpm = 0;       // 0: only the low set is used
  std::vector<std::pair<double, double>> phasing;  // rpm, intake cam advance in degrees
  double cam_percent = 58;
  // intake
  double runner_mm = 0, runner_d0_mm = 0, runner_d1_mm = 0, plenum_L = 0, throttle_mm = 0, duct_mm = 0, duct_d_mm = 0, duct_loss = 1.0;
  // exhaust
  double header_mm = 620, header_d0_mm = 0, header_d1_mm = 0, collector_L = 0;
  std::vector<std::vector<int>> header_pairs;  // 4-2-1: groups that join first, cylinder numbers from 1
  double secondary_mm = 0, secondary_d_mm = 0;
  double pipe_mm = 0, pipe_d_mm = 0, pipe_loss = 2.5;  // collector to muffler, catalyst included as loss
  double muffler_L = 0, muffler_pipe_mm = 0, muffler_pipe_d_mm = 0, tail_mm = 0, tail_d_mm = 0;  // muffler_pipe: all passages between its chambers as one
  int exhausts = 1;               // 2: each bank has its own system
  // running
  // rotary: `cylinders` counts working chambers, three to a rotor. bore, stroke, valves and cams mean nothing then
  int rotors = 0;
  double eccentricity_mm = 15, radius_mm = 105, width_mm = 80, split_deg = 10;
  bool leading_plug = true, trailing_plug = true;
  std::vector<RotorPort> intake_ports;  // one after another as speed rises
  RotorPort exhaust_port;
  double octane = 95, afr = 12.8, idle_rpm = 850, redline_rpm = 8000, limit_rpm = 8400;
  double inertia_kg_m2 = 0, recip_kg = 0;
  // tuning
  double ignition_deg = 0;        // more advance than the solver's own best, everywhere
  TuneMap ignition_map, fuel_map; // degrees more advance; air to fuel in place of afr
  // turbo, one for each exhaust collector. 0: none fitted
  double boost_bar = 0, turbo_inertia = 1, compressor_mm = 0, turbine_cm2 = 0, intercooler = 0.7;  // sizes 0: chosen to fit

  bool rotary() const { return rotors > 0; }
  double displacement_m3() const;       // as sold: a rotary counts one chamber per rotor
  double swept_m3() const;              // what all chambers sweep in one cycle
  double cycle_deg() const { return rotary() ? 1080 : 720; }  // the output shaft turns this far before everything repeats
  int pipes_in() const { return rotary() ? rotors : cylinders; }        // intake runners, and header pipes
  bool runner_throttles = false;  // a butterfly at the mouth of every runner instead of one before the plenum
  int ports_per_rotor() const { return rotary() ? int(intake_ports.size()) : 1; }  // each with a runner of its own
  double runner_share(int k) const { double all = 0; for (auto& p : intake_ports) all += p.area_cm2; return rotary() && all > 0 ? std::sqrt(intake_ports[size_t(k)].area_cm2 / all) : 1; }  // of the diameter one pipe for all would have
  int pipe_of(int i) const { return rotary() ? i / 3 : i; }             // that a cylinder or chamber breathes through
  double port_pitch_mm() const { return rotary() ? width_mm + 40 : 1.15 * bore_mm; }  // along the engine. Estimates; 40 mm of side plate
  std::vector<double> firing_angles_deg() const;  // crank angle at which each cylinder fires, cylinder 1 at 0. Throws if the crank can't do the order.
  std::vector<double> firing_intervals_deg() const;
  std::string title() const;
  double shortest_rod_mm() const;       // with which the pistons of two banks, or the opposite big end of a boxer, still pass each other

  // Everything from a handful of numbers.
  static EngineSpec make(Layout l, int cylinders, double bore_mm, double stroke_mm, double cam_percent, double header_mm);
  void size_rotary_pipes();             // from the port areas
  static EngineSpec make_rotary(int rotors, double eccentricity_mm, double radius_mm, double width_mm);
  static EngineSpec from_json(const Json& j);
  static EngineSpec load(const std::string& path);
};
CamSet blend_cam(double percent, double intake_valve_mm, double exhaust_valve_mm);
}  // namespace rl
