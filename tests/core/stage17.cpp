// Driving: the load on the shaft, and the line that says what costs power.
#include <algorithm>
#include <cmath>
#include <functional>
#include <thread>
#include "app.hpp"
#include "notes.hpp"
#include "test.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static const auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec engine(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
void run(Live& e, double seconds) { std::vector<float> b(480); for (int i = 0, n = int(seconds * 100); i < n; i++) e.generate(b.data(), 480); }
double mean_torque(Live& e, double seconds) { std::vector<float> b(480); double s = 0; const int n = int(seconds * 100); for (int i = 0; i < n; i++) { e.generate(b.data(), 480); s += e.torque_Nm; } return s / n; }
void together(const std::vector<std::function<void()>>& jobs) {
  std::atomic<size_t> next{0};
  auto work = [&] { for (size_t k; (k = next++) < jobs.size();) jobs[k](); };
  std::vector<std::thread> t; for (int i = 0; i < 3; i++) t.emplace_back(work);
  work(); for (auto& x : t) x.join();
}
}  // namespace

TEST(17, "Load on the shaft") {
  // The same throttle against more and more load, then the throttle a driver needs to hold one speed.
  double rpm[4], shaft[4], brake[4], pedal[3]; const double load[4] = {0.1, 0.25, 0.5, 1};
  std::vector<std::function<void()>> jobs;
  for (int k = 0; k < 4; k++) jobs.push_back([&, k] {
    Live e(engine("k20a2"), tables(), Live::Spark::Inline, 0, 1, 1); e.load = load[k]; e.throttle = 0.3; e.start_at(3000, 0.3); run(e, 8);
    double r = 0, b = 0, s = 0; for (int i = 0; i < 100; i++) { run(e, 0.02); r += e.rpm / 100; b += e.gauge.brake_Nm / 100; s += e.torque_Nm / 100; } rpm[k] = r; brake[k] = b; shaft[k] = s;
  });
  for (int k = 0; k < 3; k++) jobs.push_back([&, k] {
    Live e(engine("k20a2"), tables(), Live::Spark::Inline, 0, 1, 1); e.load = 0.5 * k; double foot = 0.1; e.start_at(4000, foot);
    double sum = 0; for (int i = 0; i < 1200; i++) { run(e, 0.01); foot = std::clamp(foot + (4000 - e.rpm) * 3e-6, 0.0, 1.0); e.throttle = std::clamp(foot + (4000 - e.rpm) * 3e-4, 0.0, 1.0); if (i >= 1000) sum += foot; }
    pedal[k] = 100 * sum / 200;
  });
  together(jobs);
  note("30%% throttle, load 10, 25, 50, 100%%: %.0f, %.0f, %.0f, %.0f rpm. Shaft %.0f, %.0f, %.0f, %.0f N m, load %.0f, %.0f, %.0f, %.0f", rpm[0], rpm[1], rpm[2], rpm[3], shaft[0], shaft[1], shaft[2], shaft[3], brake[0], brake[1], brake[2], brake[3]);
  note("throttle that holds 4000 rpm at 0, 50 and 100%% load: %.1f, %.1f, %.1f%%", pedal[0], pedal[1], pedal[2]);
  check_min("speed lost with each step of load, least", std::min(rpm[1] - rpm[2], rpm[2] - rpm[3]), 300, " rpm");
  check_max("settled: shaft torque against the load, worst of 3", 100 * std::max({std::fabs(shaft[1] / brake[1] - 1), std::fabs(shaft[2] / brake[2] - 1), std::fabs(shaft[3] / brake[3] - 1)}), 3, "%");
  check_min("throttle to hold 4000 rpm, more with each step of load, least", std::min(pedal[1] - pedal[0], pedal[2] - pedal[1]), 2, " points");
}
TEST(17, "The reason when power drops") {
  struct Case { const char* what; const char* id; const char* word; std::function<void(Live&)> set; double rpm = 5000; EngineSpec s = {}; std::string said = {}; double torque = 0; };
  std::vector<Case> cs = {
    {"cold oil", "k20a2", "Cold oil", [](Live& e) { e.ambient_K = 263; e.start_heat(true); }},
    {"hot air", "k20a2", "Hot air", [](Live& e) { e.ambient_K = 323; e.start_heat(false); }, 7500},
    {"worn rings", "k20a2", "Worn rings", [](Live& e) { e.set_wear({6, 6, 6, 6}, {1, 1, 1, 1}); }},
    {"worn seals", "renesis_hp", "Apex seals", [](Live& e) { e.set_wear(std::vector<double>(6, 0.0), std::vector<double>(6, 10.0)); }},
    {"80 octane at 14:1", "k20a2", "Knock", [](Live&) {}, 3000},
    {"no fuel", "k20a2", "fuel", [](Live& e) { e.fuel = false; }}};
  cs[4].s = engine("k20a2"); cs[4].s.octane = 80; cs[4].s.compression = 14;
  const size_t bad = cs.size();
  for (const char* id : {"k20a2", "renesis_hp", "v8", "v12", "single", "rotor2_peripheral"}) for (double at : {0.5, 0.98}) cs.push_back({"healthy", id, "", [](Live&) {}, at * engine(id).redline_rpm});
  std::vector<double> base(bad);
  std::vector<std::function<void()>> jobs;
  auto spec = [](const Case& c) { return c.s.cylinders && c.s.octane == 80 ? c.s : engine(c.id); };
  for (auto& c : cs) jobs.push_back([&, p = &c] { Live e(spec(*p), tables(), Live::Spark::Inline, 0, 1, 1); p->set(e); e.throttle = 1; e.hold_rpm = p->rpm; run(e, 2); p->torque = mean_torque(e, 0.5); p->said = power_note(spec(*p), e); });
  for (size_t k = 0; k < bad; k++) jobs.push_back([&, k] { EngineSpec s = engine(cs[k].id); if (k == 4) s.compression = 14; Live e(s, tables(), Live::Spark::Inline, 0, 1, 1); e.throttle = 1; e.hold_rpm = cs[k].rpm; run(e, 2); base[k] = mean_torque(e, 0.5); });
  together(jobs);
  int wrong = 0, noise = 0; double least = 1e9;
  for (size_t k = 0; k < cs.size(); k++) {
    const Case& c = cs[k];
    if (k < bad) { note("%s: %.0f instead of %.0f N m. \"%s\"", c.what, c.torque, base[k], c.said.c_str()); wrong += c.said.find(c.word) == std::string::npos; least = std::min(least, 100 * (1 - c.torque / base[k])); }
    else if (!c.said.empty()) { note("healthy %s at %.0f rpm: \"%s\"", c.id, c.rpm, c.said.c_str()); noise++; }
  }
  check_max("6 causes of lost power, not named", wrong, 0);
  check_min("torque each of them costs, least", least, 3, "%");
  check_max("12 healthy engines at full throttle that are given a reason", noise, 0);
}
TEST(17, "Commands of the test stand") {
  App a(root_path("data"));
  a.command("volume 0");
  auto say = [&](const std::string& l) { a.command("run " + l); };
  auto q = [&] { return a.state(); };
  int wrong = 0; auto want = [&](const char* what, bool ok) { if (!ok) { note("not done: %s", what); wrong++; } };
  auto num = [&](const char* k) { const Json s = q(); return s.find("session")->find(k)->num; };
  say("AIR,35"); want("AIR", num("air_C") == 35); say("AIR,99"); want("AIR clamps", num("air_C") == 50); say("AIR,25");
  say("RADIATOR,40"); want("RADIATOR", std::fabs(num("radiator") - 0.4) < 1e-12); say("THERMOSTAT,90"); want("THERMOSTAT", num("thermostat_C") == 90);
  say("WARMUP,20"); want("WARMUP", num("warmup") == 20); say("BRAKE,55"); want("BRAKE", std::fabs(num("brake") - 0.55) < 1e-12);
  for (const char* f : {"ON", "OFF", "AUTO"}) { say(std::string("FAN,") + f); want("FAN", q().find("session")->find("fan")->str == f); }
  const auto lines = [&] { return a.command("log").find("lines")->arr; };
  for (const char* bad : {"AIR", "AIR,x", "FAN,MAYBE", "START", "BRAKE,", "WARMUP,nan"}) { say(bad); want(bad, lines().back().find("bad")->b); }
  const std::string code = q().find("session")->find("code")->str;
  want("none of it in the share code", code.find("35") == std::string::npos && code == a.command("run RADIATOR,100").find("code")->str);
  check_max("commands that didn't do what they should", wrong, 0);
}
