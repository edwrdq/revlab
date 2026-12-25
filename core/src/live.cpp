#include "live.hpp"
#include "prompt.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace rl {
// The microphone is 1 m behind the left tailpipe. A second one is 1.2 m to the right of the first, and the intake mouth is
// 2.5 m away at the front. A pipe mouth is a simple source: it pushes the outside air by the volume Q that comes out, so
// p = rho_air dQ/dt / (4 pi r), later by r / 343 m/s (Morse and Ingard, Theoretical Acoustics, ch. 7). It is the density of
// the outside air that counts, not that of the gas: see docs/AUDIO.md. Delays count from the nearest source.
static constexpr double kTail_m = 1.0, kTailApart_m = 1.2, kIntake_m = 2.5, kSound_m_s = 343, kFullScale_Pa = 25.0, kAir_kg_m3 = 99000 / (287.05 * 298.15);
static constexpr int kAhead = 48;            // 1 ms look-ahead
static constexpr double kCeiling = 0.95;     // the limiter keeps the sound under this
static constexpr double kPlateTime_s = 0.03; // a quick stab at the pedal: shut to open. See DECISIONS.md

Grid Live::grid_for(int c) {
  // Cells long enough that nothing crosses one in a sound sample: 1300 m/s at 48 kHz is 27 mm. That is exhaust gas blown
  // back into a runner when the throttle shuts. A change of the number of steps per sample would be heard as a tick.
  static const double in[3] = {0.028, 0.036, 0.048}, ex[3] = {0.034, 0.048, 0.070};
  Grid g; g.intake_m = in[c]; g.exhaust_m = ex[c]; g.single = true;
  // The pipes the sound leaves from keep their cells on every grid, so a change of grid moves nothing at the mouth.
  g.duct_m = 1.5 * in[0]; g.tail_m = 1.5 * ex[0];
  return g;
}

// Shares of real time a grid may need when it is measured with nothing else going on. In the window the same engine
// needs up to 1.8 times as much, because the processor slows down between blocks and other programs share it.
// A second thread saves a small engine little and spends as much again on waiting, so it is only taken above 0.42.
static constexpr double kOneThread = 0.42, kTwoThreads = 0.60;

Live::Live(EngineSpec s, std::shared_ptr<const Tables> t, Spark mode, int level, int gas_threads, uint32_t seed) : spec_(std::move(s)), tab_(std::move(t)), spark_mode_(mode), seed_(seed) {
  // what such an engine makes at best: 95 N m a litre, a rotary 160 for the litres it is sold with, more with boost. Estimate
  brake_Nm_ = 2 * (spec_.rotary() ? 160 : 95) * spec_.displacement_m3() * 1e3 * (1 + spec_.boost_bar);
  if (gas_threads > 1) team_ = std::make_unique<Team>();
  if (level >= 0) build(std::min(level, 2));
  else {
    // One thread on the finest grid if that is quick enough, else two threads on the finest grid that is.
    build(0);
    if (team_ || time_grid() > kOneThread) {
      if (!team_) team_ = std::make_unique<Team>();
      for (int k = 0; k < 3; k++) { build(k); if (k == 2 || time_grid() < kTwoThreads) break; }
    }
    build(level_);
  }
  job_ = std::make_unique<Job>(Job{e_->cylinder(0), 0, 0, 0, 0, {}});
  if (spark_mode_ == Spark::Thread) worker_ = std::thread([this] { spark_loop(); });
}
double Live::time_grid() {
  e_->omega = spec_.limit_rpm * 2 * kPi / 60; e_->throttle = plate_ = 1; throttle = 1; hold_rpm = spec_.limit_rpm;
  const Spark keep = spark_mode_;
  spark_mode_ = Spark::Thread;  // no worker yet, so no searches
  float b[96];
  double best = 1e9;
  for (int r = 0; r < 4; r++) {
    const auto a = std::chrono::steady_clock::now();
    for (int i = 0; i < 12; i++) generate(b, 96);
    const double d = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count() / (12 * 96.0 / kRate);
    if (r) best = std::min(best, d);  // the first round warms the caches
  }
  spark_mode_ = keep;
  throttle = 0; hold_rpm = 0;
  return best;
}
Live::~Live() {
  if (worker_.joinable()) { job_state_ = kQuit; job_state_.notify_all(); worker_.join(); }
  delete next_.load(); delete spent_.load();
}

std::unique_ptr<Engine> Live::make_engine(int level) const {
  Grid g = grid_for(level);
  g.scatter.seed = seed_;
  auto e = std::make_unique<Engine>(spec_, tab_, Calibration(), g);
  e->team = team_.get();
  e->omega = 1.3 * spec_.idle_rpm * 2 * kPi / 60;  // the starter has just let go
  e->spark_mode = Engine::SparkMode::Map;
  e->spark_deg = 15;
  e->wears = seed_ != 0;  // not in runs that only measure
  return e;
}
void Live::build(int level) {
  level_ = level;
  e_ = make_engine(level);
  plate_ = 0; cut_ = 0; hiss_rng_ = 0x9e3779b97f4a7c15u + seed_;
  std::fill(&far_[0][0], &far_[0][0] + 2 * kFar, 0.0); far_i_ = 0;
  q_out_[0] = q_out_[1] = q_in_ = hp_x_ = hp_y_ = lp1_ = lp2_ = 0; turned_ = work_ = 0;
  idle_i_ = 0.4 * idle_unit();  // m2, near what idling takes
  ahead_.assign(kAhead, 0.f); ahead_i_ = 0; limit_gain_ = 1;
  p_map_ = 0; hold_ = 0; rate_ = 0; last_rpm_ = 1.3 * spec_.idle_rpm;
  for (auto& v : shot_) v.assign(size_t(spec_.cylinders), {});
  for (auto& z : zone_) { z.at.assign(size_t(spec_.cylinders * ZoneCycle::kBins), {}); z.wall.assign(size_t(spec_.cylinders), {}); z.ring_mm2 = e_->ring_mm2; z.seal_wear = e_->seal_wear; z.heat = e_->heat; z.ready = false; }
  rec_cyl_ = 0; rec_bin_ = -1;
}
// One chamber at a time and once a sample, so it costs next to nothing.
void Live::write_down() {
  const Engine& e = *e_;
  const int bin = std::min(int(e.local_angle(rec_cyl_) / e.chamber().cycle() * ZoneCycle::kBins), ZoneCycle::kBins - 1);
  ZoneCycle& z = zone_[zone_w_];
  if (bin < rec_bin_) {  // past the end of its cycle: the next chamber, and after the last one hand over
    z.wall[size_t(rec_cyl_)] = e.walls(rec_cyl_); z.ring_mm2[size_t(rec_cyl_)] = e.ring_mm2[size_t(rec_cyl_)]; z.seal_wear[size_t(rec_cyl_)] = e.seal_wear[size_t(rec_cyl_)];
    rec_bin_ = -1;
    if (++rec_cyl_ == spec_.cylinders) { rec_cyl_ = 0; z.rpm = e.crank_rpm(); z.heat = e.heat; z.ready = true; zone_w_ = zone_ready_.exchange(zone_w_ | kFresh) & 3; }
    return;
  }
  if (rec_bin_ < 0 && bin > 2) return;           // wait for its cycle to begin
  const Cylinder& c = e.cylinder(rec_cyl_);
  const ZoneCycle::At a{float(c.p * 1e-5), float(c.two_zone ? c.T_u : c.T), float(c.two_zone ? c.T_b : c.T), float(c.two_zone ? c.V_b / c.V : 0)};
  for (int k = std::max(rec_bin_, 0); k <= bin; k++) z.at[size_t(rec_cyl_ * ZoneCycle::kBins + k)] = a;
  rec_bin_ = bin;
}
bool Live::cycle(ZoneCycle& c) {
  std::lock_guard<std::mutex> l(reader_mutex_);
  if (zone_ready_.load() & kFresh) zone_r_ = zone_ready_.exchange(zone_r_) & 3;
  if (!zone_[zone_r_].ready) return false;
  c = zone_[zone_r_];
  return true;
}
bool Live::coarsen() {
  delete spent_.exchange(nullptr);
  if (level_ >= 2 || next_.load()) return false;
  next_level_ = level_ + 1;
  next_.store(make_engine(next_level_).release());
  return true;
}

// ---- spark ----
// A map by speed and manifold pressure, corrected all the time by the same search Solve uses: now and then a cylinder that
// has just closed its valves is copied and its best spark is found. The map only carries the answer between searches.
double Live::spark_guess(double rpm, double p) const {
  const double load = std::clamp(p / 1e5, 0.2, 2.5);
  return 12 + 12 * std::min(rpm / 6000, 1.3) + 18 * (1 - load);
}
void Live::solve_spark(const Job& j) {
  const auto a = std::chrono::steady_clock::now();
  const SparkResult r = best_spark(j.c, j.th0, j.evo, j.rpm, Calibration(), j.w, 1.5 * kDeg);
  const double best = (j.c.chamber().fire() - r.best) / kDeg, off = std::clamp(best - spark_guess(j.rpm, j.p), -25.0, 25.0), was = spark_offset_.load();
  spark_offset_.store(was + 0.5 * (off - was));
  const double lost = r.knock_limited && r.mbt_work_J > 0 ? std::clamp(1 - r.work_J / r.mbt_work_J, 0.0, 1.0) : 0, late = r.knock_limited ? (r.best - r.mbt) / kDeg : 0;
  gauge.retard_share.store(gauge.retard_share.load() + 0.3 * (lost - gauge.retard_share.load())); gauge.retard_deg.store(gauge.retard_deg.load() + 0.3 * (late - gauge.retard_deg.load()));
  spark_busy_s.store(spark_busy_s.load() + std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
}
void Live::spark_loop() {
  for (;;) {
    job_state_.wait(kFree);
    if (job_state_ == kQuit) return;
    solve_spark(*job_);
    int filled = kFilled;
    job_state_.compare_exchange_strong(filled, kFree);
  }
}
void Live::offer_spark(int cyl) {
  since_spark_ = 0;
  if (spark_mode_ == Spark::Off || job_state_.load() != kFree || (spark_mode_ == Spark::Thread && !worker_.joinable())) return;
  Job& j = *job_;
  j.c = e_->cylinder(cyl);
  j.c.burn_factor = 1;  // the spark is set for the mean cycle: nobody knows the next one
  j.th0 = e_->local_angle(cyl); j.evo = e_->evo_angle(); j.rpm = e_->crank_rpm(); j.p = p_map_; j.w = e_->walls(cyl);
  if (spark_mode_ == Spark::Inline) { solve_spark(j); return; }
  job_state_ = kFilled;
  job_state_.notify_one();
}

// Noise of the jet behind the tailpipe: P = K rho U^8 D^2 / c^5 with K = 3e-5 (M. J. Lighthill, 1952; the constant as used
// in NASA jet noise work), spread over a broad hump around f = 0.2 U / D that rises and falls with the square of the
// frequency. U is what the solver finds at that moment. The hump's place and shape are estimates.
double Live::jet_noise(int k, double Q) {
  const double D = 1e-3 * spec_.tail_d_mm, U = std::clamp(Q / e_->outlet_area(k), 0.0, 500.0);
  hiss_rng_ ^= hiss_rng_ << 13; hiss_rng_ ^= hiss_rng_ >> 7; hiss_rng_ ^= hiss_rng_ << 17;
  const double white = (double(hiss_rng_ >> 11) * 0x1p-53 - 0.5) * 3.4641;  // variance 1
  const double w = 2 * kPi * 0.2 * std::max(U, 5.0) / D, a = 1 - std::exp(-w / kRate);
  hiss_lp_[k] += a * (white - hiss_lp_[k]);            // low pass, then what a second one leaves over
  hiss_hp_[k] += a * (hiss_lp_[k] - hiss_hp_[k]);
  if (U < 5) return 0;
  const double U2 = U * U, U4 = U2 * U2, P = 3e-5 * e_->outlet_density(k) * U4 * U4 * D * D / std::pow(kSound_m_s, 5);
  const double rms_Pa = std::sqrt(P * kAir_kg_m3 * kSound_m_s / (4 * kPi));
  return (hiss_lp_[k] - hiss_hp_[k]) * rms_Pa / std::sqrt(w / (4 * kRate));
}

void Live::take_setup() {
  CoolingSetup& c = e_->heat.set;
  c.radiator = radiator.load(std::memory_order_relaxed); c.thermostat_K = thermostat_K.load(std::memory_order_relaxed); c.speedup = speedup.load(std::memory_order_relaxed); c.fan = fan.load(std::memory_order_relaxed);
}
// ---- driver, idle and limiter ----
void Live::control(double dt) {
  Engine& e = *e_;
  const double r = e.crank_rpm(), want = std::clamp(throttle.load(std::memory_order_relaxed), 0.0, 1.0), hold = hold_rpm.load(std::memory_order_relaxed);
  plate_ += std::clamp(want - plate_, -dt / kPlateTime_s, dt / kPlateTime_s);
  e.throttle = plate_;
  // Idle: a controller on an air bypass, as an idle valve does it, and on the spark, which answers at once. It looks ahead
  // by a quarter of a second along the present fall or rise of speed, because the manifold takes about that long to fill.
  rate_ += dt / 0.06 * ((r - last_rpm_) / dt - rate_); last_rpm_ = r;
  double spark_trim = 0;
  if (hold <= 0 && plate_ < 0.02) {
    const double idle = spec_.idle_rpm, err = (idle - r) / idle, soon = (idle - (r + 0.25 * rate_)) / idle, unit = idle_unit();
    const bool near = r < 1.3 * idle || (std::fabs(rate_) < 0.6 * idle && r < 4 * idle);  // settled, or hanging too high
    if (near) idle_i_ = std::clamp(idle_i_ + unit * 0.35 * std::clamp(err, -0.6, 0.3) * dt, 0.1 * unit, 4 * unit);
    e.idle_air = std::clamp(idle_i_ + unit * 0.8 * std::clamp(soon, -0.4, 1.5), 0.0, 6 * unit);
    spark_trim = -8 + 25 * std::clamp(err, -0.3, 0.4);  // idle runs a little late, to have some spark in hand
  } else e.idle_air = idle_i_;
  // limiter: fuel off above the limit, back on 2% below
  if (hold <= 0) { if (r > spec_.limit_rpm) cut_ = 1; else if (r < 0.98 * spec_.limit_rpm) cut_ = 0; } else cut_ = 0;
  e.fuel_on = cut_ == 0 && !e.heat.melted && fuel.load(std::memory_order_relaxed);
  limiting.store(cut_ != 0, std::memory_order_relaxed);
  // The air outside changes by 20 K a second: a step would be a kink in the sound.
  take_setup();
  const double to = ambient_K.load(std::memory_order_relaxed), is = e.heat.set.ambient_K;
  if (to != is) e.set_ambient(is + std::clamp(to - is, -20 * dt, 20 * dt));
  // the map reads the manifold pressure as an engine computer does, averaged over 50 ms. Its ripple, read at whatever
  // moment this runs, would shake the spark at frequencies that have nothing to do with the engine.
  p_map_ += (p_map_ <= 0 ? 1.0 : dt / 0.05) * (e.manifold_pressure() - p_map_);
  const double g = std::clamp(spark_guess(r, p_map_) + spark_offset_.load(std::memory_order_relaxed) + spark_trim, -10.0, 55.0);
  e.spark_deg = g;
  spark_deg.store(g + e.extra_spark_deg(), std::memory_order_relaxed);
}

void Live::step_sample(double flow_out[2], double& flow_in) {
  Engine& e = *e_;
  const double dt = 1.0 / kRate;
  const int sub = std::clamp(int(std::ceil(dt / e.max_dt())), 1, 6);
  const double h = dt / sub;
  flow_out[0] = flow_out[1] = flow_in = 0;
  const double hold = hold_rpm.load(std::memory_order_relaxed);
  for (int k = 0; k < sub; k++) {
    e.step(h);
    const double net = e.gas_torque() - e.friction_torque();  // what the shaft gives
    work_ += net * e.omega * h; turned_ += e.omega * h;
    // each reading belongs to the middle of its step, so their mean belongs to the middle of the sample for any number of steps
    for (int j = 0; j < std::min(e.outlets(), 2); j++) flow_out[j] += e.outlet_volume_flow(j) / sub;
    flow_in += e.inlet_volume_flow() / sub;
    if (hold > 0) {
      const double pull = pull_rpm_s.load(std::memory_order_relaxed);
      if (hold_ <= 0 || pull <= 0) hold_ = hold;
      hold_ = std::min(hold_ + pull * h, spec_.limit_rpm);
      e.omega = hold_ * 2 * kPi / 60;
    } else {
      hold_ = 0;
      // the starter turns a stalled engine at 250 rpm
      e.omega = std::max(e.omega + (net - brake_torque(e.crank_rpm())) / spec_.inertia_kg_m2 * h, 250 * 2 * kPi / 60);
    }
  }
  if (turned_ >= e_->chamber().cycle()) { torque_mean_ = work_ / turned_; torque_Nm.store(torque_mean_, std::memory_order_relaxed); turned_ = work_ = 0; read_gauges(); }
}

void Live::read_gauges() {
  const Engine& e = *e_; const HeatModel& h = e.heat;
  auto put = [](std::atomic<double>& a, double v) { a.store(v, std::memory_order_relaxed); };
  put(gauge.coolant_K, h.T[HeatModel::Coolant]); put(gauge.oil_K, h.T[HeatModel::Oil]); put(gauge.mover_K, h.T[HeatModel::Mover]); put(gauge.head_K, h.T[HeatModel::Hot]); put(gauge.liner_K, h.T[HeatModel::Cool]);
  put(gauge.valve_K, h.rotary() ? 0 : h.T[HeatModel::Valve]); put(gauge.header_K, h.header_K()); put(gauge.exhaust_K, e.exhaust_K());
  put(gauge.coolant_level, h.level); put(gauge.thermostat_open, h.open); put(gauge.fan_air, h.air_m_s); put(gauge.afr, e.afr());
  put(gauge.brake_Nm, hold_ > 0 ? torque_mean_ : brake_torque(e.crank_rpm()));
  put(gauge.headroom_K, h.headroom_K()); put(gauge.ambient_K, h.set.ambient_K); gauge.melted.store(h.melted, std::memory_order_relaxed);
  double sealed = 1; for (double w : e.seal_wear) sealed = std::max(sealed, w); put(gauge.seal_wear, sealed);
  double near = 1, air = 0;
  for (int i = 0; i < e.cylinders(); i++) { near = std::min(near, knock_margin(e.last(i).knock_integral, e.last(i).knock)); air += e.last(i).air_kg; }
  margin_ += 0.2 * (near - margin_); put(gauge.knock_margin, margin_);
  put(gauge.friction_Nm, e.friction_torque()); put(gauge.thick_oil_Nm, e.thick_oil_torque());
  const double leaked = e.leaked_kg(); if (air > 0) put(gauge.leak_share, std::clamp((leaked - leak_kg_) / air, 0.0, 1.0)); leak_kg_ = leaked;
}

void Live::generate(float* out, int n) {
  flush_tiny_numbers();
  if (Engine* n2 = next_.exchange(nullptr)) {  // a coarser grid has been prepared: carry on with it
    n2->take_state(*e_);
    spent_.store(e_.release());  // freed by whoever asks next, not here
    e_.reset(n2); level_ = next_level_; joined_ = true;
  }
  const double dt = 1.0 / kRate;
  // high pass at 20 Hz: a loudspeaker can't make less, and the mean flow must not move it. Low pass at 9 kHz, two poles:
  // the grid carries little above that.
  const double hp = std::exp(-2 * kPi * 20 * dt), lp = 1 - std::exp(-2 * kPi * 9000 * dt);
  const double to_Pa = kAir_kg_m3 * kRate / (4 * kPi), scale = to_Pa / kFullScale_Pa, r2 = std::hypot(kTail_m, kTailApart_m);
  static const int late2 = int((r2 - kTail_m) / kSound_m_s * kRate), late_in = int((kIntake_m - kTail_m) / kSound_m_s * kRate);
  double peak = 0;
  for (int i = 0; i < n; i++) {
    if (due_-- == 0) { control(24 * dt); due_ = 23; }  // every 24 samples, however the caller cuts its blocks
    const int closed_before = e_->closings();
    double qo[2], qi;
    step_sample(qo, qi);
    write_down();
    since_spark_ += dt;
    // The sound is the change of the flow. The same gas laid out in longer cells flows a little differently at the mouth;
    // that step is not a change in time.
    if (joined_) { for (int j = 0; j < 2; j++) q_out_[j] = qo[j] - dq_out_[j]; q_in_ = qi - dq_in_; joined_ = false; }
    for (int j = 0; j < 2; j++) dq_out_[j] = qo[j] - q_out_[j];
    dq_in_ = qi - q_in_;
    if (e_->closings() != closed_before && since_spark_ > 0.05) offer_spark(e_->last_closed());
    const int now = far_i_, mask = kFar - 1;
    far_i_ = (far_i_ + 1) & mask;
    double jet[2] = {0, 0};
    if (seed_ && hiss) for (int j = 0; j < std::min(e_->outlets(), 2); j++) jet[j] = jet_noise(j, qo[j]) / to_Pa;
    far_[0][now] = (qo[1] - q_out_[1] + jet[1]) / r2; far_[1][now] = (q_in_ - qi) / kIntake_m;
    const double src = ((qo[0] - q_out_[0] + jet[0]) / kTail_m + far_[0][(now - late2) & mask] + far_[1][(now - late_in) & mask]) * scale;
    q_out_[0] = qo[0]; q_out_[1] = qo[1]; q_in_ = qi;
    hp_y_ = hp * (hp_y_ + src - hp_x_); hp_x_ = src;
    lp1_ += lp * (hp_y_ - lp1_); lp2_ += lp * (lp1_ - lp2_);
    // Limiter: the gain falls ahead of a peak over 1 ms and comes back over 0.1 s, so the wave shape stays whole.
    const float x = float(lp2_), late = ahead_[size_t(ahead_i_)];
    ahead_[size_t(ahead_i_)] = x; ahead_i_ = (ahead_i_ + 1) % kAhead;
    const double need = std::fabs(x) * limit_gain_ > 0.9 * kCeiling ? 0.9 * kCeiling / std::fabs(x) : 1.0;
    limit_goal_ = std::min(need, limit_goal_ + dt / 0.1 * (1 - limit_goal_));
    limit_gain_ += (limit_goal_ - limit_gain_) * (limit_goal_ < limit_gain_ ? 1.0 / 12 : 1.0 / 480);
    const double y = std::clamp(late * limit_gain_, -kCeiling, kCeiling);
    out[i] = float(y);
    peak = std::max(peak, std::fabs(y));
  }
  rpm.store(e_->crank_rpm(), std::memory_order_relaxed);
  plate.store(plate_, std::memory_order_relaxed);
  manifold_Pa.store(e_->manifold_pressure(), std::memory_order_relaxed);
  seconds.store(seconds.load(std::memory_order_relaxed) + n * dt, std::memory_order_relaxed);
  peak_out.store(std::max(peak, 0.995 * peak_out.load(std::memory_order_relaxed)), std::memory_order_relaxed);
  draw();
}
void Live::draw() {
  for (int i = 0; i < spec_.cylinders; i++) {
    const Cylinder& c = e_->cylinder(i);
    auto& v = shot_[shot_w_][size_t(i)];
    v.drop = float(c.chamber().travel(e_->local_angle(i))); v.p_bar = float(c.p / 1e5); v.T_K = float(c.two_zone ? c.T_b : c.T);
    v.burned = float(c.burned_fraction()); v.lift_in = float(e_->intake_lift(i)); v.lift_ex = float(e_->exhaust_lift(i)); v.bank = spec_.bank[size_t(i)]; v.fire = c.two_zone;
  }
  shot_w_ = shot_ready_.exchange(shot_w_ | kFresh) & 3;
}
void Live::view(LiveView& v) {
  std::lock_guard<std::mutex> l(reader_mutex_);
  if (shot_ready_.load() & kFresh) shot_r_ = shot_ready_.exchange(shot_r_) & 3;
  v.cyl = shot_[shot_r_]; v.name = spec_.name;
}
}  // namespace rl
