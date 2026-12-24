// Every engine the app offers: it loads, solves, revs and sounds like no other one. That all of them render is in stage 12.
#include "test.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>
#include "live.hpp"
#include "presets.hpp"
#include "solve_job.hpp"
#include "sound_check.hpp"
using namespace rl;
namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
template <class F> void on_four(size_t n, F f) {
  std::atomic<size_t> next{0}; std::vector<std::thread> th;
  for (int k = 0; k < 4; k++) th.emplace_back([&] { for (size_t i; (i = next++) < n;) f(i); });
  for (auto& t : th) t.join();
}
// Solves as the button does. Returns what is wrong with the result, or nothing.
std::string solve(const std::string& id, bool fields) {
  SolveJob::Order o; o.spec = preset(id); o.code = id; o.tables = tables(); o.threads = 4; std::string bad;
  SolveJob job([](const std::string&, bool) {}); job.start(o); if (!fields) job.only_curve(); while (job.busy()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  const auto s = job.now(); if (job.failed() || !s || !s->complete || s->curve.empty()) return "no result: " + job.status();
  for (auto& e : s->curve) if (!(std::isfinite(e.power_W) && std::isfinite(e.torque_Nm) && e.torque_Nm > 0)) bad += " no torque at " + std::to_string(int(e.rpm));
  const auto &p = s->best_power(), &t = s->best_torque();
  note("%-18s %6.1f hp at %4.0f rpm, %6.1f lb-ft at %4.0f rpm, %zu speeds", id.c_str(), p.power_W / 745.69987, p.rpm, t.torque_Nm / 1.3558179, t.rpm, s->curve.size());
  if (p.rpm <= t.rpm) bad += " peak power is not above peak torque";
  if (fields) { const auto f = s->field.find(0); if (f == s->field.end() || !f->second) bad += " no fields"; else if (!(f->second->T_top > 1500 && f->second->T_top < 3500 && f->second->p_top > 1e6 && f->second->stress_top > 0)) bad += " fields out of any range"; }
  return bad;
}
}  // namespace

TEST(13, "Every preset solves") {
  int bad = 0, n = 0; for (auto& id : preset_ids()) { const std::string s = solve(id, false); n++; if (!s.empty()) { bad++; note("%s: %s", id.c_str(), s.c_str()); } }
  check_min("presets", n, 15); check_max("presets that don't solve", bad, 0);
}
TEST_LONG(13, "Every preset solves, with its fields") {
  int bad = 0; for (auto& id : preset_ids()) { const std::string s = solve(id, true); if (!s.empty()) { bad++; note("%s: %s", id.c_str(), s.c_str()); } }
  check_max("presets without fields", bad, 0);
}
TEST(13, "Every preset revs and comes back") {
  const auto ids = preset_ids(); std::vector<double> up(ids.size(), 99), top(ids.size()), low(ids.size()), home(ids.size(), 99), idle(ids.size());
  on_four(ids.size(), [&](size_t i) {
    const EngineSpec s = preset(ids[i]); Live e(s, tables(), Live::Spark::Inline, 0); std::vector<float> x(480); auto run = [&] { e.generate(x.data(), 480); }; for (int k = 0; k < 300; k++) run();
    idle[i] = s.idle_rpm; e.throttle = 1; for (int k = 0; k < 800; k++) { run(); top[i] = std::max(top[i], e.rpm.load()); if (e.rpm > 0.95 * s.redline_rpm) up[i] = std::min(up[i], 0.01 * k); }
    e.throttle = 0; low[i] = 1e9; for (int k = 0; k < 1500; k++) { run(); if (e.rpm < 2 * s.idle_rpm) home[i] = std::min(home[i], 0.01 * k); if (k > 1000) low[i] = std::min(low[i], e.rpm.load()); }
  });
  double slow = 0, late = 0, stall = 9; for (size_t i = 0; i < ids.size(); i++) { slow = std::max(slow, up[i]); late = std::max(late, home[i]); stall = std::min(stall, low[i] / idle[i]); note("%-18s to 95%% of the redline in %.2f s, back near idle in %.2f s, lowest after that %.0f of %.0f rpm", ids[i].c_str(), up[i], home[i], low[i], idle[i]); }
  check_max("slowest from idle to the redline, no load", slow, 5, " s"); check_max("slowest back to twice the idle speed", late, 10, " s"); check_min("lowest speed after that against the idle speed", stall, 0.4);
}
// Two engines sound alike if the same loudness sits in the same bands. Levels in third octaves from 50 Hz to 10 kHz at idle and
// at 4000 rpm, full throttle, each scaled to the same total; the difference is their root mean square. About 1 dB is
// the smallest change of a spectrum people hear (Green, Profile Analysis, 1988); the limit is twice that.
TEST(13, "Every preset sounds different") {
  const auto ids = preset_ids(); std::vector<std::vector<double>> level(ids.size());
  on_four(ids.size(), [&](size_t i) {
    for (int m = 0; m < 2; m++) {
      Live e(preset(ids[i]), tables(), Live::Spark::Inline, 0); if (m) { e.throttle = 1; e.hold_rpm = 4000; } std::vector<float> x(144000); e.generate(x.data(), 144000); x.resize(131072); e.generate(x.data(), 131072);
      const Spectrum q = spectrum(x.data(), x.size(), Live::kRate); double all = 0; std::vector<double> b;
      for (double f = 50; f < 10000; f *= std::cbrt(2.0)) { double s = 1e-30; for (size_t k = size_t(f / std::pow(2, 1 / 6.0) / q.df); k < size_t(f * std::pow(2, 1 / 6.0) / q.df); k++) s += q.power[k]; b.push_back(s); all += s; }
      for (double s : b) level[i].push_back(std::max(-60.0, 10 * std::log10(s / all)));
    }
  });
  std::vector<std::pair<double, std::string>> pair; for (size_t i = 0; i < ids.size(); i++) for (size_t j = i + 1; j < ids.size(); j++) { double s = 0; for (size_t k = 0; k < level[i].size(); k++) s += std::pow(level[i][k] - level[j][k], 2); s = std::sqrt(s / double(level[i].size())); pair.push_back({s, ids[i] + " and " + ids[j]}); }
  std::sort(pair.begin(), pair.end()); for (size_t i = 0; i < 4; i++) note("%5.2f dB  %s", pair[i].first, pair[i].second.c_str());
  check_min("difference between the two most alike of all presets", pair[0].first, 2, " dB");
}
