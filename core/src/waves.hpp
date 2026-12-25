// What the pressure next to the valves does over one cycle, and when a wave sent down the header comes back.
#pragma once
#include <vector>
#include "engine.hpp"

namespace rl {
struct PortRow {  // one step; the gas in the last pipe cell before each valve
  double t = 0, deg = 0, p_cyl = 0, p_ex = 0, T_ex = 0, u_ex = 0, p_in = 0, T_in = 0, u_in = 0, lift_ex = 0, lift_in = 0;  // s, degrees, Pa, K, m/s; lifts 0 to 1. u_ex away from the valve, u_in towards it
  double out = 1, back = 1;  // pressure, over that outside, of the wave leaving the exhaust valve and of the one coming back
};
struct PortLog {
  std::vector<PortRow> row;                    // one cycle
  std::vector<std::vector<float>> c, u;        // speed of sound and of the gas in every header cell, for each row
  double header_m = 0, rpm = 0, fire_deg = 360, evo_deg = 0;
};
PortLog log_ports(Engine& e, int cyl = 0);     // runs the engine for one more cycle

// The blowdown pulse meets the wider collector and returns as suction. Its time of return, three ways.
struct Echo {
  double sent_deg = 0, back_deg = 0, sent_bar = 0, back_bar = 0;  // the crest leaving and the deepest suction returning, over 1 bar
  double solved_s = 0;     // between them, in the solved pressure at the valve
  double ridden_s = 0;     // by hand: down at u + c and back at c - u, step by step through the gas in the pipe
  double still_s = 0;      // by hand, 2 L / c with the gas at rest, as in tuning formulas
};
Echo header_echo(const PortLog& log);
}  // namespace rl
