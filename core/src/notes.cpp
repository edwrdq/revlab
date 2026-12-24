#include "notes.hpp"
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
