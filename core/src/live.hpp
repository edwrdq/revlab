// The live engine: the same Engine as Solve on a coarser grid, stepped at the sound rate, with a turning crank, an idle
// controller, a rev limiter and the sound at the tailpipes and the intake mouth.
#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include "engine.hpp"
#include "team.hpp"

namespace rl {
struct LiveView {  // what the window draws; a copy, so nothing waits for the solver
  struct Cyl { float drop = 0, stroke = 1, p_bar = 0, T_K = 300, burned = 0, lift_in = 0, lift_ex = 0; int bank = 0; bool fire = false; };
  std::vector<Cyl> cyl;
  std::string name;
};

// One whole cycle of every chamber with the zones of the thermodynamic model: what a picture can show without a field solution.
struct ZoneCycle {
  static constexpr int kBins = 240;
  struct At { float p_bar = 1, T_u = 300, T_b = 300, burned = 0; };  // burned: share of the volume behind the flame
  std::vector<At> at;                          // kBins per chamber, by its own angle
  std::vector<Walls> wall;
  std::vector<double> ring_mm2, seal_wear;
  HeatModel heat;
  double rpm = 0;
  bool ready = false;                          // every chamber has been through a cycle
  const At& get(int chamber, double share) const { const int k = int(share * kBins); return at[size_t(chamber * kBins + (k < 0 ? 0 : k >= kBins ? kBins - 1 : k))]; }  // share of the cycle, 0 to 1
};

class Live {
 public:
  static constexpr int kRate = 48000;
  // where the spark search runs: beside the sound thread, in it (repeatable), or nowhere (only the map, for measurements)
  enum class Spark { Thread, Inline, Off };

  // coarseness 0, 1 or 2; -1 measures this computer and takes the finest that keeps up with room to spare. If one
  // thread is too slow it takes a second one for the gas, so with the spark search it never uses more than three.
  Live(EngineSpec spec, std::shared_ptr<const Tables> tables, Spark spark, int coarseness = -1, int gas_threads = 1, uint32_t seed = 1);
  // seed: which engine of the series this is and how its cycles fall, see Scatter; 0 makes all cylinders and cycles alike
  // and leaves out the noise of the jet, for measurements that say so.
  ~Live();
  Live(const Live&) = delete;
  Live& operator=(const Live&) = delete;

  void generate(float* out, int n);  // n samples of sound; the engine advances n / 48000 s

  // ---- controls, any thread ----
  std::atomic<double> throttle{0};     // 0 to 1
  std::atomic<double> hold_rpm{0};     // above 0: a dynamometer holds this speed
  bool hiss = true;  // the noise of the jet. Off only to look for faults it would cover
  std::atomic<double> pull_rpm_s{0};   // above 0: the dynamometer lets the speed rise at this rate, from hold_rpm
  std::atomic<bool> fuel{true};        // off: the injectors stay shut, whatever the speed

  std::atomic<double> load{0};         // 0 to 1 of a water brake on the shaft, see brake_torque
  // the cooling system and the air, see CoolingSetup
  std::atomic<double> ambient_K{298.15}, radiator{1}, thermostat_K{78 + kCelsius}, speedup{1};
  std::atomic<int> fan{2};
  // Before the first generate(): cold, warm, or with the temperatures another engine had.
  void start_heat(bool cold) { take_setup(); e_->set_ambient(ambient_K); e_->heat.start(cold); e_->walls_from_heat(); }
  void start_heat(const HeatModel& h) { e_->heat.take_state(h); take_setup(); e_->set_ambient(ambient_K); e_->walls_from_heat(); }
  // N m. A water brake holds back with the square of speed. At full load and redline it takes twice what such an engine can make,
  // so with the throttle open half load holds it at redline and full load at 0.7 of it.
  double brake_torque(double rpm) const { const double x = rpm / spec_.redline_rpm; return load.load(std::memory_order_relaxed) * brake_Nm_ * x * x; }

  // ---- readouts, any thread ----
  struct Gauges { std::atomic<double> coolant_K{298}, oil_K{298}, exhaust_K{298}, mover_K{298}, head_K{298}, liner_K{298}, valve_K{0}, header_K{298}, knock_margin{1}, afr{0}, brake_Nm{0}, coolant_level{1}, thermostat_open{0}, fan_air{0};
    std::atomic<double> friction_Nm{0}, thick_oil_Nm{0}, retard_share{0}, retard_deg{0}, leak_share{0}, headroom_K{100}, seal_wear{1}, ambient_K{298.15}; std::atomic<bool> melted{false}; } gauge;  // what power is lost to, for the window
  std::atomic<double> rpm{0}, torque_Nm{0}, plate{0}, manifold_Pa{0}, spark_deg{0}, seconds{0}, peak_out{0};
  std::atomic<bool> limiting{false};
  std::atomic<double> spark_busy_s{0};  // CPU time of the spark thread
  // Goes on with the next coarser grid, without a break in the sound: the new engine is built here, on the caller's
  // thread, and takes over the gas of the old one between two blocks. False if there is no coarser one.
  bool coarsen();
  int coarseness() const { return level_; }
  int threads() const { return 1 + (team_ != nullptr) + worker_.joinable(); }
  int cells() const { return e_->cells(); }
  void view(LiveView& v);
  bool cycle(ZoneCycle& c);                      // the newest, if every chamber has been through one
  void start_at(double rpm, double plate) { e_->omega = std::max(rpm, 0.5 * spec_.idle_rpm) * 2 * kPi / 60; plate_ = throttle = plate; }  // before the first generate(): takes over from another engine
  const Engine& engine() const { return *e_; }  // only while generate() isn't running
  void wear_seal(int chamber, double times) { e_->seal_wear[size_t(chamber)] = times; }  // rotary, trailing apex seal of a chamber; the same
  // What knock has done to it, kept when the engine is rebuilt after a change of its parts. Sizes that don't fit are left out.
  void set_wear(const std::vector<double>& ring_mm2, const std::vector<double>& seal) { if (ring_mm2.size() == e_->ring_mm2.size()) e_->ring_mm2 = ring_mm2; if (seal.size() == e_->seal_wear.size()) e_->seal_wear = seal; }
  double torque_mean() const { return torque_mean_; }  // N m over the last whole engine cycle

  static Grid grid_for(int coarseness);

 private:
  void build(int level);
  std::unique_ptr<Engine> make_engine(int level) const;
  double time_grid();  // share of real time needed at the speed limit
  void take_setup();
  void read_gauges();                            // once a cycle
  double brake_Nm_ = 0, leak_kg_ = 0, margin_ = 1;
  int due_ = 0;  // samples until control() runs again
  void step_sample(double flow_out[2], double& flow_in);
  void control(double dt);
  // m2 of bypass, the scale of the idle valve. A rotary fills its whole displacement every turn, a four-stroke half of it.
  double idle_unit() const { return 2e-5 * spec_.displacement_m3() * 1e3 * (spec_.rotary() ? 2 : 1); }
  void offer_spark(int cyl);
  void spark_loop();
  double spark_guess(double rpm, double p_Pa) const;
  struct Job { Cylinder c; double th0 = 0, evo = 0, rpm = 0, p = 0; Walls w; };
  void solve_spark(const Job& j);
  void draw();  // leaves a picture for view()

  EngineSpec spec_;
  std::shared_ptr<const Tables> tab_;
  std::unique_ptr<Team> team_;
  std::unique_ptr<Engine> e_;
  std::atomic<int> level_{0};
  std::atomic<Engine*> next_{nullptr}, spent_{nullptr};  // handed to and from the sound thread by coarsen()
  int next_level_ = 0;
  Spark spark_mode_;
  double plate_ = 0, idle_i_ = 0, cut_ = 0, hold_ = 0, rate_ = 0, last_rpm_ = 0, p_map_ = 0;
  bool joined_ = false;  // a coarser engine has just taken over
  double dq_out_[2] = {0, 0}, dq_in_ = 0;  // last changes of the flows below
  double q_out_[2] = {0, 0}, q_in_ = 0;    // last volume flows, m3/s
  static constexpr int kFar = 1024;         // samples of delay kept: 21 ms
  double far_[2][kFar] = {};                // second tailpipe and intake mouth, still on their way
  int far_i_ = 0;
  uint32_t seed_;
  uint64_t hiss_rng_ = 0;
  double hiss_lp_[2] = {0, 0}, hiss_hp_[2] = {0, 0};
  double jet_noise(int k, double flow_m3_s);  // Pa at 1 m
  double hp_x_ = 0, hp_y_ = 0, lp1_ = 0, lp2_ = 0;
  std::vector<float> ahead_;                // look-ahead of the limiter
  int ahead_i_ = 0;
  double limit_gain_ = 1, limit_goal_ = 1;
  double turned_ = 0, work_ = 0, torque_mean_ = 0;
  double since_spark_ = 0;
  std::atomic<double> spark_offset_{0};
  // The one job of the spark thread. The sound thread fills it when it is free, never waits and never allocates.
  enum { kFree, kFilled, kQuit };
  std::atomic<int> job_state_{kFree};
  std::unique_ptr<Job> job_;
  std::thread worker_;
  // Three pictures: one being written, one being read, one ready. Handing over is one exchange.
  static constexpr int kFresh = 4;
  std::vector<LiveView::Cyl> shot_[3];
  int shot_w_ = 0, shot_r_ = 1;
  std::atomic<int> shot_ready_{2};
  std::mutex reader_mutex_;  // between readers only
  // The same for whole cycles: the chambers are written down one after another, a cycle each.
  void write_down();
  ZoneCycle zone_[3];
  int zone_w_ = 0, zone_r_ = 1, rec_cyl_ = 0, rec_bin_ = -1;
  std::atomic<int> zone_ready_{2};
};
}  // namespace rl
