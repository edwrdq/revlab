// Where the heat of the live engine goes. A few heat masses, fed by the heat the gas solver finds crossing the walls and by
// friction, joined by the metal, the coolant and the oil, and cooled by radiator, oil cooler and air.
// Solve doesn't use this: it is a warm engine whose cooling always copes.
#pragma once
#include <string>
#include <vector>
#include "spec.hpp"

namespace rl {
inline constexpr double kCelsius = 273.15;

// What the user sets
struct CoolingSetup {
  double ambient_K = 298.15;
  double radiator = 1;           // times the size fitted to this engine
  int fan = 2;                   // 0 off, 1 on, 2 by itself above 95 C
  double thermostat_K = 78 + kCelsius;  // starts to open. Fully open 12 K later
  double speedup = 1;            // heat runs this many times faster than the engine. Only the heat
};

// Kinematic viscosity of SAE 10W-30, by Vogel's law. The constants are an estimate: they give 9.9 mm2/s at 100 C, where SAE J300
// asks for 9.3 to 12.5, and 58 at 40 C, where such oils have about 60 to 70.
double oil_viscosity_mm2_s(double T_K);
// Friction of the parts that swim in oil, over that of the engine with oil at 100 C, where the friction constants were set:
// a power of the viscosity, as in the work of P. J. Shayler and others. The power is an estimate from the published 0.3 to 0.7:
// 0.3 makes a 20 C engine 2.3 times as stiff, and measured cold engines have about twice the friction of warm ones. Oil hotter
// than 100 C saves nothing more: its film gets so thin that the parts begin to touch (the low point of Stribeck's curve).
double oil_drag(double T_K);

struct HeatFlows {               // of one engine cycle, J unless noted
  double seconds = 0;
  double wall[3] = {0, 0, 0};    // gas to the three walls of all cylinders: head, piston, liner, or hot housing, rotor, cool housing
  double friction = 0;
  double intake = 0;             // from the runners' walls to the gas
  const std::vector<double>* pipe = nullptr;  // gas to each exhaust pipe
  double rpm = 0;
};

class HeatModel {
 public:
  enum Node { Hot, Mover, Cool, Valve, Coolant, Oil, kNodes };  // Hot: head, or housing at the burn; Mover: piston or rotor; Cool: liner, or the housing's other half
  HeatModel() = default;
  // m2 and m2K_W: area of one cylinder's walls and resistance of the metal behind them, as Solve has them. pipes: wall area of each exhaust pipe, m2
  void size(const EngineSpec& s, const double m2[3], const double m2K_W[3], std::vector<double> pipe_m2, const std::vector<char>& header);
  void start(bool cold);         // cold: everything as warm as the air. Else as after a drive
  void advance(const HeatFlows& f);

  double T[kNodes] = {};         // K
  std::vector<double> pipe_K;
  double level = 1;              // share of the coolant still there
  double open = 0, air_m_s = 0;  // thermostat 0 to 1; air through the radiator
  double scuff_mm2 = 0;          // opening that overheating has worn past the rings of each cylinder since last asked, mm2; or for a rotary the wear of each seal
  double worn_mm2 = 0;           // all of that since the parts were new
  bool boiling = false;
  bool melted = false;           // the crown or the head has reached 577 C, where cast aluminium starts to melt, and a hole ends it
  CoolingSetup set;

  double headroom_K() const;     // from the hottest part, against its own limit, to where damage begins
  double header_K() const;       // mean over the headers
  double runner_K() const;       // wall of the intake runners: warmed by the head, 330 K at 25 C outside and coolant at 92 C
  double stored_J() const;       // in all masses, over 0 K
  struct Books { double in = 0, cylinders = 0, friction = 0, pipes = 0, intake = 0, out = 0, radiator = 0, cooler = 0, outside = 0, steam = 0; };  // J since the start. in = cylinders + friction + pipes - intake, out = the rest
  const Books& books() const { return books_; }
  bool rotary() const { return rotary_; }
  double fitted() const { return size_; }  // of the cooling system: 1 for a 2 litre four at 7900 rpm
  void take_state(const HeatModel& o);     // the temperatures of the engine before a change of parts

 private:
  void part(double dt, const HeatFlows& f);
  bool rotary_ = false;
  double C_[kNodes] = {}, G_[3] = {};  // J/K and W/K
  std::vector<double> pipe_m2_; std::vector<char> header_; double header_m2_ = 0;
  double size_ = 1, redline_ = 8000, G_valve_ = 0, valve_share_ = 0, valve_back_ = 0, water_kg_ = 0;
  Books books_;
};
}  // namespace rl
