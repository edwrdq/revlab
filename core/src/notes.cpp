#include "notes.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rl {
namespace {
// "from 3700 rpm" or "from 3700 to 5000 rpm"
template <class F> std::string where(const std::vector<EngineReport>& r, F bad) {
  double lo = 0, hi = 0;
  for (auto& e : r) if (bad(e)) { if (lo == 0) lo = e.rpm; hi = e.rpm; }
  if (lo == 0) return "";
  char b[60];
  if (hi >= r.back().rpm) snprintf(b, sizeof b, "from %.0f rpm", lo); else if (lo == hi) snprintf(b, sizeof b, "at %.0f rpm", lo); else snprintf(b, sizeof b, "from %.0f to %.0f rpm", lo, hi);
  return b;
}
// m/s2 the springs must give at the top of the lift to keep the valves on the cams, over what they can. The lift curve of
// engine.hpp bends most there: 10/3 of the lift over the square of half its duration. Springs hold about 6500 m/s2 with a
// 35 mm valve, less with bigger ones, whose mass grows faster than the room for a spring. Estimate, set so that high
// revving engines as sold stay below it: the F20C comes to 94% at its limiter.
double spring_need(const EngineSpec& s, double rpm) {
  if (s.rotary()) return 0;
  const CamSet& c = s.crossover_rpm > 0 && rpm < s.crossover_rpm ? s.low : s.high;
  auto one = [&](const Lobe& l, double valve_mm) { const double half = 0.5 * l.duration_deg * kDeg, w = rpm / 60 * 2 * kPi; return 10.0 / 3 * l.lift_mm * 1e-3 / (half * half) * w * w * valve_mm / 35 / 6500; };
  return std::max(one(c.intake, s.intake_valve_mm), one(c.exhaust, s.exhaust_valve_mm));
}
}  // namespace

std::vector<std::string> warnings(const EngineSpec& s, const std::vector<EngineReport>& r) {
  std::vector<std::string> out;
  if (r.empty()) return out;
  // The solver's own timing stops at trace knock, so more than that comes from the timing asked for.
  const std::string k = where(r, [](const EngineReport& e) { return e.knock > 1.6 * kTraceKnock; });
  if (!k.empty()) out.push_back("Warning: knock " + k + ". " + (s.boost_bar > 0 ? "Pull timing or drop boost." : "Pull timing or drop compression."));
  if (s.boost_bar > 0) {
    const std::string a = where(r, [](const EngineReport& e) { return e.surge > 0.01; }), b = where(r, [](const EngineReport& e) { return e.z > 1; });
    if (!a.empty()) out.push_back("Warning: compressor surge " + a + ". Drop boost or fit a smaller compressor.");
    if (!b.empty()) out.push_back("Warning: compressor choked " + b + ". Drop boost or fit a larger compressor.");
  }
  const std::string v = where(r, [&](const EngineReport& e) { return spring_need(s, e.rpm) > 1; });
  if (!v.empty()) out.push_back("Warning: valve float " + v + ". Lower the rev limit or fit a milder cam. Solve reckons without it.");
  return out;
}
std::string wear_note(const EngineSpec& s, const std::vector<double>& ring, const std::vector<double>& seal, bool overheated) {
  char b[200];
  size_t w = 0;
  if (s.rotary()) {
    for (size_t i = 0; i < seal.size(); i++) if (seal[i] > seal[w]) w = i;
    if (seal.empty() || seal[w] < 1.05) return "";
    snprintf(b, sizeof b, overheated ? "Overheating has warped the housing at rotor %d: its seals leak %.1f times as much. Compression and power are down." : "Knock has cracked an apex seal of rotor %d: it leaks %.1f times as much. Compression and power are down.", int(w) / 3 + 1, seal[w]);
    return b;
  }
  for (size_t i = 0; i < ring.size(); i++) if (ring[i] > ring[w]) w = i;
  if (ring.empty() || ring[w] < 0.02) return "";
  snprintf(b, sizeof b, overheated ? "Overheating has scuffed pistons and rings, worst in cylinder %d: gas leaks past through %.2f mm\u00b2. Compression and power are down." : "Knock has broken ring lands, worst in cylinder %d: gas leaks past through %.2f mm\u00b2. Compression and power are down.", int(w) + 1, ring[w]);
  return b;
}
std::string power_note(const EngineSpec& s, const Live& e) {
  const auto& g = e.gauge; char b[200] = "";
  if (g.melted.load()) return s.rotary() ? "The housing has melted through. REPAIR fits new parts." : "The head or a piston has melted through. REPAIR fits new parts.";
  if (!e.fuel.load()) return "The fuel is cut.";
  if (e.limiting.load()) return "The rev limiter cuts the fuel.";
  double worst = 0.03;
  auto blame = [&](double share, const char* f, auto... v) { if (share > worst) { worst = share; snprintf(b, sizeof b, f, v...); } };
  const double made = std::max(e.torque_Nm.load(), 0.0) + g.friction_Nm.load(), oil = g.thick_oil_Nm.load(), air = g.ambient_K.load(), thin = 1 - std::sqrt(298.15 / air);
  if (made > 0) blame(oil / made, "Cold oil, %.0f \u00b0C: %.0f lb-ft go into extra friction.", g.oil_K.load() - 273.15, oil / 1.3558179);
  if (e.plate.load() > 0.2) {
    blame(g.retard_share.load(), "Knock: the spark is held back %.0f\u00b0, which costs %.0f%%.", g.retard_deg.load(), 100 * g.retard_share.load());
    blame(thin, "Hot air, %.0f \u00b0C, is thinner: about %.0f%% less.", air - 273.15, 100 * thin);  // with the root of temperature, as SAE J1349 corrects for it
    if (!s.rotary()) blame(g.leak_share.load(), "Worn rings let %.0f%% of the charge past. REPAIR mends them.", 100 * g.leak_share.load());
    // about 4% for each time over, from the 2 rotor engine at 9000 rpm: 16% at 5 times, 42% at 12. Only ranks the causes
    else blame(0.04 * (g.seal_wear.load() - 1), "Apex seals leak %.1f times as much as new ones. REPAIR mends them.", g.seal_wear.load());
  }
  if (g.headroom_K.load() < 0) return "Overheating damages the engine. Ease off, or fit a bigger radiator.";
  return b;
}
}  // namespace rl
