// The object behind the C interface: commands in, state and frames out.
#pragma once
#include <mutex>
#include <string>
#include "audio.hpp"
#include "json.hpp"
#include "raster.hpp"

namespace rl {
double self_test_value(double x);  // the number that must survive C++, C, Rust and the page unchanged

class App {
 public:
  explicit App(std::string data_dir);
  ~App();
  Json command(const std::string& line);
  Json state();
  const Frame& frame(int w, int h);  // valid until the next call; hold frame_mutex while using it
  std::mutex frame_mutex;

 private:
  void draw_test_mesh(double t);
  std::string data_dir_;
  std::mutex mutex_;
  AudioOut audio_;
  Frame frame_;
  std::string view_ = "test";
  double phase_ = 0;
  uint64_t frames_drawn_ = 0;
};
}  // namespace rl
