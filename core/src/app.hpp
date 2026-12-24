// The object behind the C interface: commands in, state and frames out.
#pragma once
#include <mutex>
#include <string>
#include "audio.hpp"
#include "json.hpp"
#include "live.hpp"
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
  void draw_engine();
  Json start_engine(const std::string& id, bool null_device, int coarseness);  // hold mutex_
  void watch_load();                                                           // hold mutex_
  std::string data_dir_;
  std::mutex mutex_;
  AudioOut audio_;
  Frame frame_;
  std::string view_ = "engine";
  double phase_ = 0;
  uint64_t frames_drawn_ = 0;
  std::shared_ptr<const Tables> tables_;
  std::shared_ptr<Live> live_;      // shared with the frame that is being drawn
  std::string engine_id_, note_;
  EngineSpec spec_;
  double load_ = 0, load_busy_ = 0, load_made_ = 0;  // share of real time the sound thread needs
  LiveView picture_;
};
}  // namespace rl
