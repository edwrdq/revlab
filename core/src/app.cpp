#include "app.hpp"
#include <chrono>
#include <cmath>
#include <sstream>

namespace rl {
static double now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
double self_test_value(double x) {
  double s = 0;
  for (int k = 1; k <= 1000; k++) s += std::sin(k * x) / (k * std::sqrt(double(k)));
  return s;
}

App::App(std::string d) : data_dir_(std::move(d)) {}
App::~App() { audio_.stop(); }

Json App::command(const std::string& line) {
  std::istringstream in(line);
  std::string c;
  in >> c;
  Json r = Json::object();
  std::lock_guard<std::mutex> lock(mutex_);
  if (c == "calc") {
    double x = 0;
    if (!(in >> x)) return r.set("error", "calc needs a number");
    return r.set("value", self_test_value(x));
  }
  if (c == "volume") {
    double v = 0;
    if (!(in >> v)) return r.set("error", "volume needs a number from 0 to 1");
    audio_.volume = float(std::min(1.0, std::max(0.0, v)));
    return r.set("volume", double(audio_.volume.load()));
  }
  if (c == "sound") {  // sound sine|off [null]
    std::string what, dev;
    in >> what >> dev;
    if (what == "off") { audio_.stop(); return r.set("sound", "off"); }
    if (what != "sine") return r.set("error", "sound needs sine or off");
    phase_ = 0;
    const bool ok = audio_.start([this](float* o, int n) {
      for (int i = 0; i < n; i++) { o[i] = float(0.5 * std::sin(phase_)); phase_ += 2 * M_PI * 220 / AudioOut::kRate; }
      phase_ = std::fmod(phase_, 2 * M_PI);
    }, dev == "null");
    if (!ok) return r.set("error", "no sound device could be opened");
    return r.set("sound", what);
  }
  if (c == "view") { in >> view_; return r.set("view", view_); }
  return r.set("error", "unknown command: " + c);
}

Json App::state() {
  std::lock_guard<std::mutex> lock(mutex_);
  Json a = Json::object();
  a.set("running", audio_.running()).set("device", audio_.device_name).set("backend", audio_.backend_name)
   .set("null_device", audio_.is_null).set("underruns", double(audio_.underruns.load()))
   .set("callbacks", double(audio_.callbacks.load())).set("played_s", double(audio_.frames_played.load()) / AudioOut::kRate)
   .set("busy_s", audio_.generator_busy_s.load()).set("period_frames", audio_.device_period_frames)
   .set("buffer_frames", audio_.device_buffer_frames).set("volume", double(audio_.volume.load()));
  Json r = Json::object();
  r.set("audio", a).set("frames_drawn", double(frames_drawn_));
  return r;
}

// Throwaway content that costs about what a contour view will: 3,528 moving quads with edges.
void App::draw_test_mesh(double t) {
  static const uint32_t band[9] = {0x0018ff, 0x0090ff, 0x00e0ff, 0x00f0a0, 0x10e010, 0xa8f000, 0xffee00, 0xff9000, 0xff1000};
  for (int i = 0; i < 9; i++) frame_.color(i + 1, band[i]);
  frame_.color(0, 0x000000); frame_.color(10, 0x101418);
  frame_.clear(0);
  const int nx = 72, ny = 49;
  auto at = [&](int i, int j) {
    const double x = double(i) / nx, y = double(j) / ny;
    return P2{float((0.06 + 0.88 * x + 0.02 * std::sin(6 * y + 2 * t)) * frame_.w),
              float((0.08 + 0.84 * y * (0.75 + 0.25 * std::cos(1.3 * t)) + 0.02 * std::sin(9 * x + 3 * t)) * frame_.h)};
  };
  for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
    const double f = 0.5 + 0.5 * std::sin(0.13 * i + 0.17 * j + 4 * t) * std::cos(0.09 * i - 0.11 * j - 2 * t);
    frame_.quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), uint8_t(1 + std::min(8, int(f * 9))), 10);
  }
}

const Frame& App::frame(int w, int h) {
  frame_.resize(w, h);
  draw_test_mesh(now_s());
  frames_drawn_++;
  return frame_;
}
}  // namespace rl
