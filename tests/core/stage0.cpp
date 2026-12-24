#include <cmath>
#include <cstring>
#include "app.hpp"
#include "json.hpp"
#include "revlab.h"
#include "test.hpp"

TEST(0, "C interface") {
  rl_engine* e = rl_create(root_path("data").c_str());
  char b[4096];
  double worst = 0;
  for (double x : {0.3, 0.7, 1.9, 2.8}) {
    char cmd[64];
    snprintf(cmd, sizeof cmd, "calc %.17g", x);
    rl_command(e, cmd, b, sizeof b);
    const double v = rl::Json::parse(b).at("value").num, w = rl::self_test_value(x);
    worst = std::max(worst, std::fabs(v / w - 1));
  }
  check_max("number through the C interface, relative error", worst, 1e-12);
  const size_t full = rl_command(e, "no such command", b, 8);
  check_true("a reply that doesn't fit is cut and terminated", full > 8 && strlen(b) == 7);
  rl_command(e, "view test", b, sizeof b);  // the moving mesh of stage 0; the window opens with the engine since stage 11
  std::vector<uint8_t> px(768 + 720 * 540);
  check_true("frame size", rl_frame(e, 720, 540, px.data(), px.size()) == px.size());
  int used = 0; bool seen[256] = {};
  for (size_t i = 768; i < px.size(); i++) if (!seen[px[i]]) { seen[px[i]] = true; used++; }
  check_min("colours used in the frame", used, 6);
  check_true("a short frame buffer is refused", rl_frame(e, 720, 540, px.data(), 100) == 0);
  rl_destroy(e);
}
TEST(0, "JSON") {
  const char* s = R"({"a":[1,2.5,-3e-3],"b":{"c":"x\"\n\u00e9"},"d":true,"e":null})";
  const rl::Json j = rl::Json::parse(s);
  check_true("round trip", rl::Json::parse(j.dump()).dump() == j.dump() && j.at("a").arr.size() == 3 && j.at("a").arr[2].num == -3e-3);
  bool threw = false;
  try { rl::Json::parse("{\"a\":1,}"); } catch (const std::exception&) { threw = true; }
  check_true("bad input is refused", threw);
}
