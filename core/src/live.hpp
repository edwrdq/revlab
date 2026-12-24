// The live engine: the same Engine as Solve on a coarser grid, stepped at the sound rate, with a turning crank, an idle
// controller, a rev limiter and the sound at the tailpipes and the intake mouth.
#pragma once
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

class Live {
 public:
  static constexpr int kRate = 48000;
  enum class Spark { Thread, Inline };  // where the spark search runs: beside the sound thread, or in it (repeatable)

  // coarseness 0, 1 or 2; -1 measures this computer and takes the finest, not finer than `from`, that keeps up. If one
  // thread is too slow it takes a second one for the gas, so with the spark search it never uses more than three.
  Live(EngineSpec spec, std::shared_ptr<const Tables> tables, Spark spark, int coarseness = -1, int from = 0);
  ~Live();
  Live(const Live&) = delete;
  Live& operator=(const Live&) = delete;

  void generate(float* out, int n);  // n samples of sound; the engine advances n / 48000 s

  // ---- controls, any thread ----
  std::atomic<double> throttle{0};     // 0 to 1
  std::atomic<double> hold_rpm{0};     // above 0: a dynamometer holds this speed
  std::atomic<double> pull_rpm_s{0};   // above 0: the dynamometer lets the speed rise at this rate, from hold_rpm

  // ---- readouts, any thread ----
  std::atomic<double> rpm{0}, torque_Nm{0}, plate{0}, manifold_Pa{0}, spark_deg{0}, seconds{0}, peak_out{0};
  std::atomic<bool> limiting{false};
  std::atomic<double> spark_busy_s{0};  // CPU time of the spark thread
  void set_speed(double rpm);       // before the first generate: go on from here instead of from idle
  int coarseness() const { return level_; }
  int threads() const { return 1 + (team_ != nullptr) + worker_.joinable(); }
  int cells() const { return e_->cells(); }
  void view(LiveView& v);
  const Engine& engine() const { return *e_; }  // only while generate() isn't running
  double torque_mean() const { return torque_mean_; }  // N m over the last whole engine cycle

  static Grid grid_for(int coarseness);

 private:
  void build(int level);
  double time_grid();  // share of real time one thread needs at the speed limit
  void step_sample(double flow_out[2], double& flow_in);
  void control(double dt);
  void offer_spark(int cyl);
  void spark_loop();
  double spark_guess(double rpm, double p_Pa) const;
  struct Job { std::unique_ptr<Cylinder> c; double th0, evo, rpm, p; Walls w; };
  void solve_spark(const Job& j);

  EngineSpec spec_;
  std::shared_ptr<const Tables> tab_;
  std::unique_ptr<Team> team_;
  std::unique_ptr<Engine> e_;
  int level_ = 0;
  Spark spark_mode_;
  double plate_ = 0, idle_i_ = 0, cut_ = 0, hold_ = 0, rate_ = 0, last_rpm_ = 0;
  double q_out_[2] = {0, 0}, q_in_ = 0;    // last mass flows, kg/s
  static constexpr int kFar = 1024;         // samples of delay kept: 21 ms
  double far_[2][kFar] = {};                // second tailpipe and intake mouth, still on their way
  int far_i_ = 0;
  double hp_x_ = 0, hp_y_ = 0, lp1_ = 0, lp2_ = 0;
  std::vector<float> ahead_;                // look-ahead of the limiter
  int ahead_i_ = 0;
  double limit_gain_ = 1, limit_goal_ = 1;
  double turned_ = 0, work_ = 0, torque_mean_ = 0;
  double since_spark_ = 0;
  std::atomic<double> spark_offset_{0};
  std::mutex job_mutex_, view_mutex_;
  std::condition_variable job_cv_;
  std::unique_ptr<Job> job_;
  bool quit_ = false;
  std::thread worker_;
  LiveView view_;
};
}  // namespace rl
