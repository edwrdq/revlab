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
std::string wear_note(const EngineSpec& s, const std::vector<double>& ring, const std::vector<double>& seal) {
  char b[200];
  size_t w = 0;
  if (s.rotary()) {
    for (size_t i = 0; i < seal.size(); i++) if (seal[i] > seal[w]) w = i;
    if (seal.empty() || seal[w] < 1.05) return "";
    snprintf(b, sizeof b, "Knock has cracked an apex seal of rotor %d: it leaks %.1f times as much. Compression and power are down.", int(w) / 3 + 1, seal[w]);
    return b;
  }
  for (size_t i = 0; i < ring.size(); i++) if (ring[i] > ring[w]) w = i;
  if (ring.empty() || ring[w] < 0.02) return "";
  snprintf(b, sizeof b, "Knock has broken ring lands, worst in cylinder %d: gas leaks past through %.2f mm\u00b2. Compression and power are down.", int(w) + 1, ring[w]);
  return b;
}
}  // namespace rl
