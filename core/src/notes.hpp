// What a Solve has to say in words: warnings for the session log, and why a worn engine is down on power.
#pragma once
#include "live.hpp"
#include <string>
#include <vector>
#include "engine.hpp"

namespace rl {
// Knock, surge and choke of the compressor, valve float. Each says from which speed and what to do.
std::vector<std::string> warnings(const EngineSpec& s, const std::vector<EngineReport>& r);
// Opening past the rings (pistons, mm2 each cylinder) or past each apex seal (rotary, times that of a sound one). Empty if sound.
std::string wear_note(const EngineSpec& s, const std::vector<double>& ring_mm2, const std::vector<double>& seal_wear, bool overheated = false);
// One line on what costs the live engine the most power, empty while that is less than 3%. Also says when parts are about to suffer.
std::string power_note(const EngineSpec& s, const Live& e);
}  // namespace rl
