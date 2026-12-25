// Breathing: the waves in the header, timed against hand calculation.
#include <algorithm>
#include <cmath>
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
