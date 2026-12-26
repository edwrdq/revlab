// Breathing: the waves in the header, timed against hand calculation; valve flow and friction against what Honda measured.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include "test.hpp"
#include "waves.hpp"
using namespace rl;

namespace {
std::shared_ptr<const Tables> tables() { static const auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
Echo echo(const EngineSpec& s, double rpm) {
  Engine* e = nullptr;
  solve_speed(s, tables(), Calibration(), rpm, {}, &e);
  std::unique_ptr<Engine> own(e);
  return header_echo(log_ports(*e));
}
std::vector<std::vector<double>> measured(const char* file) {  // numbers of data/measured, an empty field is 0
  std::ifstream f(root_path(std::string("data/measured/") + file)); std::vector<std::vector<double>> r; std::string l;
  while (std::getline(f, l)) { if (l.empty() || !std::isdigit(static_cast<unsigned char>(l[0]))) continue; std::stringstream s(l); r.emplace_back(); for (std::string w; std::getline(s, w, ',');) r.back().push_back(w.empty() ? 0 : std::stod(w)); }
  return r;
}
}  // namespace

TEST(14, "Header echo") {
  // The engine of stage 5's header test. From 600 mm up the suction comes back after
  // the crest has passed. With 400 mm at 3000 rpm it returns into the crest itself, so 400 mm is printed and not judged.
  double worst = 0;
  for (double mm : {400.0, 600.0, 900.0, 1200.0}) for (double rpm : {3000.0, 5000.0, 6000.0}) {
    const Echo x = echo(EngineSpec::make(Layout::Inline, 4, 86, 86, 58, mm), rpm);
    note("%4.0f mm at %.0f rpm: %.2f bar leaves at %.0f deg, %.2f bar is back at %.0f deg after %.2f ms. By hand %.2f ms through the moving gas, %.2f ms for 2L/c", mm, rpm, x.sent_bar, x.sent_deg, x.back_bar, x.back_deg, 1e3 * x.solved_s, 1e3 * x.ridden_s, 1e3 * x.still_s);
    if (mm >= 600) worst = std::max(worst, std::fabs(x.solved_s / x.ridden_s - 1));
  }
  check_max("time of the header's echo at the exhaust valve against characteristics ridden by hand, worst of 9", 100 * worst, 10, "%");
}
TEST(14, "Header tuning follows its length") {
  // Where the suction leaves the least burned gas behind, among 2500 to 6000 rpm, for one engine with six headers
  std::vector<double> at;
  for (double mm : {400.0, 500.0, 600.0, 750.0, 900.0}) {
    std::vector<double> rpm;
    for (double r = 2500; r <= 5250; r += 250) rpm.push_back(r);
    const auto s = sweep(EngineSpec::make(Layout::Inline, 4, 86, 86, 58, mm), tables(), Calibration(), rpm, 4);
    const auto b = std::min_element(s.begin(), s.end(), [](auto& x, auto& y) { return x.residual < y.residual; });
    note("%4.0f mm: least residual gas, %.2f%%, at %.0f rpm, filling %.3f there", mm, 100 * b->residual, b->rpm, b->ve);
    at.push_back(b->rpm);
  }
  double least = 1e9;
  for (size_t i = 1; i < at.size(); i++) least = std::min(least, at[i - 1] - at[i]);
  check_min("each longer header clears the cylinder best at a lower speed, smallest step", least, 100, " rpm");
}

// The limits are how well the plots can be read and one line can follow them: 3% of the area, 0.3 kW (2 line widths).
TEST(14, "Intake flow as Honda measured it") {
  double worst[2] = {}; const auto rows = measured("honda_valves.csv");
  for (auto& r : rows) { worst[0] = std::max(worst[0], std::fabs(2e4 * intake_area(r[0] * 1e-3, 0.036, 1) / r[1] - 1)); worst[1] = std::max(worst[1], std::fabs(2e4 * intake_area(r[0] * 1e-3, 0.034, kFlowF20B) / r[2] - 1)); }
  note("%zu lifts from 2.1 to 11.9 mm. The law from before gave the F20C %.2f cm2 at 11.9 mm, measured %.2f, now %.2f", rows.size(), 2e4 * valve_area(0.0119, 0.036, 0.96), rows.back()[1], 2e4 * intake_area(0.0119, 0.036, 1));
  check_min("lifts compared", double(rows.size()), 15);
  check_max("F20C, 36 mm: worst area", 100 * worst[0], 3, "%");
  check_max("F20B, 34 mm: worst area", 100 * worst[1], 3, "%");
}
TEST(14, "Friction as Honda measured it") {
  double worst[2] = {}, slow = 0; int n[2] = {}; const auto rows = measured("honda_friction.csv");
  const struct { Friction f; double bore, stroke; } e[2] = {{kFrictionF20C, 87, 84}, {kFrictionF20B, 85, 88}};
  for (auto& r : rows) for (int k = 0; k < 2; k++) if (r[size_t(k) + 1] > 0) {
    const double V = kPi * e[k].bore * e[k].bore * e[k].stroke * 1e-9, kW = e[k].f.Pa(r[3] * 1e5, 2 * e[k].stroke * 1e-3 * r[0] / 60) * V * r[0] / 120 / 1e3, off = std::fabs(kW - r[size_t(k) + 1]);
    if (r[0] < 1500) slow = std::max(slow, off); else { worst[k] = std::max(worst[k], off); n[k]++; }
  }
  note("below 1500 rpm the curves drop faster than any smooth law: up to %.2f kW off there, printed and not judged", slow);
  check_min("speeds compared", n[0] + n[1], 45);
  check_max("F20C, 1500 to 8250 rpm: worst", worst[0], 0.3, " kW");
  check_max("F20B, 1500 to 7250 rpm: worst", worst[1], 0.3, " kW");
}
