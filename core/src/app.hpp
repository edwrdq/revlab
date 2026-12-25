// The object behind the C interface: commands in, state and frames out. It holds the model being edited, the session log,
// the live engine and Solve. The page shows what it finds here and knows no engineering.
#pragma once
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include "audio.hpp"
#include "json.hpp"
#include "live.hpp"
#include "model.hpp"
#include "section.hpp"
#include "trace.hpp"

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
  struct Line { std::string text; bool bad = false; std::string key; };
  // ---- session: what the user types, or does with the mouse. Hold mutex_ ----
  void run(const std::string& line, bool typed);
  void say(const std::string& text, bool bad = false, const std::string& key = "");
  void changed();                                // the model may have
  void load(Model m);
  Json form(), results(), pressure();
  void solve();
  bool current() const;                          // the solution belongs to the model as it is
  std::string status() const;
  std::shared_ptr<const Tables> tables();
  Model::Loader loader() const;
  void fresh_parts();
  void set_up(Live& e) const;                    // its cooling and load
  Json gauges() const;

  // ---- live engine. Hold mutex_ ----
  bool start_sound(bool null_device);            // the device and its threads, with whatever live_ is
  void adopt(std::shared_ptr<Live> next);
  void want_build(double wait_s);
  void builder();
  void watch();                                  // load of the sound thread, and whether anybody needs the engine still
  void need() { needed_at_ = now(); }
  static double now();

  std::string data_dir_;
  std::mutex mutex_;
  std::shared_ptr<const Tables> tables_;
  // session
  Model model_;
  std::string saved_, path_;                     // as last written to a file, and which
  std::vector<Line> log_;
  std::mutex log_mutex_;                         // Solve writes to it too
  int log_rev_ = 0, form_rev_ = 1, result_rev_ = 0, build_no_ = 0;
  const Solution* seen_ = nullptr;
  bool dirty_ = false; int dirty_rev_ = 0;       // unsaved changes, looked up once per form_rev_
  std::string code_;                             // of the model as it is
  std::shared_ptr<const Solution> before_;       // the complete solution before the one Solve holds
  std::vector<double> ring_, seal_, solved_ring_, solved_seal_;  // what knock has done; and had when Solve last ran
  bool wear_said_ = false, cooked_ = false;      // cooked: heat did it, not knock
  // the cooling and the load on the shaft: of the test stand, not of the engine, so not in the share code
  CoolingSetup cooling_; double brake_ = 0;
  int start_ = 1;                                // how the next live engine begins: 0 cold, 1 warm, 2 with the temperatures of the last
  HeatModel heat_;                               // of the live engine, as last seen
  // picture
  Frame frame_;
  bool test_view_ = false;
  Plot plot_ = Plot::Temperature;
  bool mesh_ = true, still_ = false;
  int show_ = 0;
  double deg_ = 0, drawn_at_ = 0, turning_ = 0;  // degrees, and degrees per second of the picture
  std::shared_ptr<const SectionShape> shape_;
  std::string shape_code_;
  SolidScene solid_;                             // the rendered view; its block belongs to block_code_
  std::string block_code_;
  SolidView solid_view_;                         // hold frame_mutex
  Tracer tracer_;                                // hold mutex_
  bool render_ = false;                          // asked for, and starts with the next picture
  void solid_changed() { tracer_.cancel(); render_ = false; }
  void reset_view() { solid_.yaw = model_.spec().rotary() ? -32 : 32; solid_.pitch = 22; solid_.zoom = 1; }
  Json solid(const std::string& line);           // what the mouse does in the rendered view
  std::shared_ptr<const ZoneCycle> zones_;       // of the live engine, for the model as it is
  std::string zones_code_;
  SectionNotes notes_;
  int frame_w_ = 0, frame_h_ = 0;
  uint64_t frames_drawn_ = 0;
  // live
  AudioOut audio_;
  double phase_ = 0;                             // of the test tone
  bool sine_ = false, sound_on_ = false, quit_ = false, want_build_ = false, building_ = false;
  double volume_ = 0.4, build_at_ = 0, needed_at_ = 0, throttle_ = 0, limit_rpm_ = 8400;
  std::shared_ptr<Live> live_;
  std::vector<std::shared_ptr<Live>> spent_;     // still being faded out by the sound thread
  std::atomic<Live*> coming_{nullptr}, playing_{nullptr};
  std::string live_code_, note_, live_name_;
  double load_ = 0, load_busy_ = 0, load_made_ = 0;  // share of real time the sound thread needs
  std::thread builder_;
  std::condition_variable wake_;
  SolveJob job_;                                 // last, so it ends first
  void draw_test_mesh(double t);
};
}  // namespace rl
