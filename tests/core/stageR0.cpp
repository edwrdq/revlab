// The split between a working chamber and the rest must not change a piston engine. data/reference/piston_before.txt was
// written by the commit before the split. Data, valve flow and friction have changed since
// (docs/BREATHING_DATA.md); data/reference/engines has the files of then, which also ask for the laws of then.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include "engine.hpp"
#include "json.hpp"
#include "test.hpp"
using namespace rl;

TEST(R(0), "Piston engines unchanged") {
  const auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin")));
  std::istringstream in(read_file(root_path("data/reference/piston_before.txt")));
  std::string line;
  double worst = 0; int n = 0;
  while (std::getline(in, line)) {
    std::istringstream l(line);
    std::string id; double rpm; l >> id >> rpm;
    if (id.empty()) continue;
    const std::string then = root_path("data/reference/engines/" + id + ".json");
    const EngineReport r = solve_speed(EngineSpec::load(std::ifstream(then).good() ? then : root_path("data/engines/" + id + ".json")), t, Calibration(), rpm);
    const std::map<std::string, double> now = {{"torque", r.torque_Nm}, {"ve", r.ve}, {"pmax", r.p_max_Pa}, {"Texh", r.T_exhaust_K}, {"NO", r.NO_ppm}, {"spark", r.spark_deg}, {"residual", r.residual}};
    std::string k; double was, off = 0;
    while (l >> k >> was) { off = std::max(off, std::fabs(now.at(k) / was - 1)); if (k == "torque") note("%s %.0f rpm: %.12g N m before, %.12g after", id.c_str(), rpm, was, now.at(k)); n++; }
    worst = std::max(worst, off);
  }
  check_min("numbers compared", n, 100);
  check_max("largest relative change", worst, 1e-9);
}
