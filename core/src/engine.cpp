#include "engine.hpp"
#include "rotary.hpp"
#include "team.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <list>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace rl {
double intake_area(double L, double D, double level) {
  // The two limits of valve_area, met more softly and with both numbers from the measured curve: 0.705 of the curtain and 1.13 of the
  // same throat. Above 1 because the real seat is wider than 0.87 of the head. Within 0.4% rms of the F20C from 2 to 12 mm.
  const double curtain = 0.705 * kPi * D * L, Dt = 0.87 * D, stem = 0.16 * D, throat = 1.13 * kPi / 4 * (Dt * Dt - stem * stem);
  return level * curtain * std::pow(1 + std::pow(curtain / throat, 2.6), -1 / 2.6);
}
Friction friction_law(const EngineSpec& s, const Calibration& cal) {
  if (s.rotary() || s.measured == Measured::None || cal.measured_friction <= 0) return {cal.friction_A_Pa / 1e5, cal.friction_C_Pa_s_m / 1e5, Calibration::friction_D_Pa_s2_m2 / 1e5, 0};
  Friction f = s.measured == Measured::F20C ? kFrictionF20C : kFrictionF20B;
  f.A *= cal.measured_friction; f.C *= cal.measured_friction; f.E *= cal.measured_friction;
  return f;
}
double valve_area(double L, double D, double cd) {
  // Two limits in series: the curtain under the head at small lift, with a discharge coefficient of 0.68, and the
  // throat (0.87 of the head diameter, less the stem) at large lift, with 0.85. Heywood ch. 6.3 gives curtain
  // coefficients of 0.6 to 0.7 falling with lift/diameter; the blend below follows that fall.
  const double curtain = 0.68 * kPi * D * L, Dt = 0.87 * D, stem = 0.16 * D, throat = 0.85 * kPi / 4 * (Dt * Dt - stem * stem);
  const double r = curtain / throat, r2 = r * r;
  return cd * curtain / std::sqrt(std::sqrt(1 + r2 * r2));
}

// Header pipes meet the axis of a collector at 15 to 20 degrees. Estimate, the same for every engine.
static constexpr double kMergeCos = 0.95;

static double table(const std::vector<std::pair<double, double>>& t, double x) {
  if (x <= t.front().first) return t.front().second;
  for (size_t i = 1; i < t.size(); i++) if (x <= t[i].first) return t[i - 1].second + (x - t[i - 1].first) / (t[i].first - t[i - 1].first) * (t[i].second - t[i - 1].second);
  return t.back().second;
}

// Normal deviates from a small generator (splitmix64, public domain, S. Vigna) by the sum of twelve uniform numbers, which
// also ends the tails at six deviations.
static double normal(uint64_t& s) {
  double t = -6;
  for (int i = 0; i < 12; i++) { uint64_t z = (s += 0x9e3779b97f4a7c15u); z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u; z = (z ^ (z >> 27)) * 0x94d049bb133111ebu; t += double((z ^ (z >> 31)) >> 11) * 0x1p-53; }
  return t;
}

static RotorGeometry rotor_geometry(const EngineSpec& s) {
  RotorGeometry g;
  g.e_m = s.eccentricity_mm * 1e-3; g.R_m = s.radius_mm * 1e-3; g.b_m = s.width_mm * 1e-3; g.compression = s.compression;
  return g;
}
// The tables of a rotary's chamber and ports take half a second to work out, and Solve and the live engine want the same
// ones many times over. The last few are kept.
template <class T, class Make> static std::shared_ptr<const T> remembered(const std::vector<double>& key, Make make) {
  static std::mutex m;
  static std::list<std::pair<std::vector<double>, std::shared_ptr<const T>>> kept;
  std::lock_guard<std::mutex> l(m);
  for (auto i = kept.begin(); i != kept.end(); ++i) if (i->first == key) { kept.splice(kept.begin(), kept, i); return kept.front().second; }
  kept.emplace_front(key, make());
  if (kept.size() > 4) kept.pop_back();
  return kept.front().second;
}
std::shared_ptr<const WorkingChamber> make_chamber(const EngineSpec& s, const Calibration& cal) {
  if (s.rotary()) return remembered<RotorChamber>({s.eccentricity_mm, s.radius_mm, s.width_mm, s.compression, s.split_deg, cal.rotary.slot_turbulence, double(s.leading_plug), double(s.trailing_plug)},
    [&] { return std::make_shared<const RotorChamber>(rotor_geometry(s), s.split_deg * rl::kDeg, cal.rotary.slot_turbulence, s.leading_plug, s.trailing_plug); });
  CrankGeometry geo;
  geo.bore_m = s.bore_mm * 1e-3; geo.stroke_m = s.stroke_mm * 1e-3; geo.rod_m = s.rod_mm * 1e-3; geo.pin_offset_m = s.pin_offset_mm * 1e-3;
  geo.compression = s.compression; geo.valve_angle_rad = s.valve_angle_deg * rl::kDeg;
  return std::make_shared<PistonChamber>(geo, std::make_shared<Chamber>(geo), s.recip_kg);
}
std::unique_ptr<Openings> make_openings(const EngineSpec& s, const Calibration& cal) {
  if (s.rotary()) {
    std::vector<double> key{s.eccentricity_mm, s.radius_mm, s.width_mm, s.compression};
    auto add = [&](const RotorPort& p) { for (double v : {p.area_cm2, p.open_deg, p.close_deg, p.from_rpm, double(p.peripheral), p.bridge_cm2, p.bridge_open_deg, p.bridge_close_deg}) key.push_back(v); };
    for (auto& p : s.intake_ports) add(p);
    add(s.exhaust_port);
    return std::make_unique<RotorPorts>(*remembered<RotorPorts>(key, [&] { return std::make_shared<const RotorPorts>(rotor_geometry(s), s); }));
  }
  return std::make_unique<PistonValves>(s, cal.valve_discharge, cal.measured_flow);
}

Engine::Engine(EngineSpec spec, std::shared_ptr<const Tables> tables, const Calibration& cal, const Grid& grid, const Ambient& amb)
    : s_(std::move(spec)), tab_(std::move(tables)), cal_(cal), amb_(amb), gas_(std::make_shared<GasModel>(14.7 / s_.afr)), net_(*gas_, grid.single) {
  afr_ = s_.afr;
  if (s_.rotary()) { const RotaryCalibration& q = cal_.rotary; cal_.wall_heat = q.wall_heat; cal_.friction_A_Pa = q.friction_A_Pa; cal_.friction_C_Pa_s_m = q.friction_C_Pa_s_m; }
  rub_ = friction_law(s_, cal_);
  chamber_ = make_chamber(s_, cal_); ports_ = make_openings(s_, cal_);
  for (double a : s_.firing_angles_deg()) fire_.push_back(a * rl::kDeg);
  const size_t n = size_t(s_.cylinders);
  now_.resize(n); last_.resize(n); walls_.resize(n); cres_.resize(n); spark_.assign(n, NAN); spark_follow_.assign(n, 0); ivc_.assign(n, 0); open_in_.assign(n, 0); open_ex_.assign(n, 0); p_exh_work_.assign(n, 0);
  live_ = grid.single; scatter_ = grid.scatter;
  own_.resize(n); seal_wear.assign(n, 1.0); ring_mm2.assign(n, 0.0); p_plen_ = amb_.p_Pa;
  if (scatter_.seed) for (size_t i = 0; i < n; i++) {
    Own& o = own_[i];
    o.rng = uint64_t(scatter_.seed) << 32 | i;
    o.burn = std::exp(scatter_.cylinder_burn * normal(o.rng)); o.valve = 1 + scatter_.cylinder_valve * normal(o.rng); o.fuel = 1 + scatter_.cylinder_fuel * normal(o.rng);
    if (s_.rotary()) o.seal = std::exp(scatter_.cylinder_seal * normal(o.rng));
  }
  if (!s_.fuel_map.empty()) {
    const auto [lo, hi] = std::minmax_element(s_.fuel_map.v.begin(), s_.fuel_map.v.end());
    for (double a = std::max(*lo, 8.0); a < std::min(*hi, 25.0) + 0.05; a += 0.05) mixtures_.push_back({a, std::make_shared<GasModel>(14.7 / a)});
  }
  if (s_.boost_bar > 0) {
    const int k = int(s_.bank_deg.size());
    const TurboSize z = TurboSize::fit(s_, k);
    for (int i = 0; i < k; i++) { turbo_.emplace_back(z); turbo_.back().omega = grid.single ? 2500 : 1.2 * z.mach * 346 / z.wheel_m; }
  }
  build(grid);
  for (size_t i = 0; i < n; i++) {
    cyl_.emplace_back(chamber_, tab_);
    cyl_[i].set_gas(gas_);
    cyl_[i].octane = s_.octane; cyl_[i].live = grid.single; cyl_[i].knock_heats = true;
    const double th = local_angle(int(i));
    cyl_[i].fill(th, 400, amb_.p_Pa, 14.7 / afr_, 0.3, 0, 0);
    cyl_[i].begin_cycle();
  }
  set_ports();
  if (live_) {
    std::vector<double> area; std::vector<char> is_header;
    auto add = [&](const std::vector<int>& v, bool header) { for (int k : v) { const PipeSpec& q = net_.pipes[size_t(k)].spec; hot_pipes_.push_back(k); area.push_back(kPi * 0.5 * (q.d0_m + q.d1_m) * q.length_m); is_header.push_back(header); } };
    add(header_, true); add(secondary_, false); add(down_, false); add(mid_, false); add(tail_, false);
    hot_J_.assign(hot_pipes_.size(), 0);
    double m2[3], R[3];
    for (int k = 0; k < 3; k++) { const auto q = chamber_->cooling(k); m2[k] = q.m2; R[k] = q.m2K_W; }
    heat.set.ambient_K = amb_.T_K;
    heat.size(s_, m2, R, std::move(area), is_header);
    heat.start(false); walls_from_heat();
  }
}

void Engine::build(const Grid& g) {
  const auto air = gas_->mix(0, 0), burned = gas_->mix(0, 1);
  air_in_.set(amb_.p_Pa, amb_.T_K, air, 0, 0);
  air_out_.set(amb_.p_Pa, amb_.T_K, air, 0, 0);
  (void)burned;
  mouth_.assign(size_t(s_.exhausts), air_out_);
  const int n = s_.pipes_in(), per = s_.rotary() ? 3 : 1, banks = int(s_.bank_deg.size());
  // Volumes are numbered first: pipes keep pointers to them, so the vector must not grow afterwards.
  const int groups = int(s_.header_pairs.size());
  const bool blown = !turbo_.empty();
  vol_.resize(size_t(2 + groups + banks + 2 * s_.exhausts + (blown ? 1 + banks : 0)));
  int v = 0;
  auto volume = [&](double litres, double T, double yb, double wall_K) {
    Volume& q = vol_[size_t(v)];
    q.V = litres * 1e-3; q.fill(*gas_, amb_.p_Pa, T, 0, yb);
    q.wall_area = 6 * std::pow(q.V, 2.0 / 3); q.wall_K = wall_K; q.h_W_m2K = 0;
    return v++;
  };
  // the space in front of the plate; with a turbo the intercooler and its pipes. Estimates
  throttle_vol_ = volume(blown ? 2 + s_.displacement_m3() * 1e3 : 0.15 + 0.05 * s_.displacement_m3() * 1e3, amb_.T_K, 0, amb_.T_K);
  plenum_ = volume(s_.plenum_L, amb_.T_K, 0, 320);
  auto pipe = [&](double L, double d0, double d1, double dx, double T, double yb, double wall, double fr, double K, double heat) {
    PipeSpec p; p.length_m = L * 1e-3; p.d0_m = d0 * 1e-3; p.d1_m = d1 * 1e-3; p.wall_K = wall; p.friction = fr; p.loss_K = K; p.heat = heat;
    const int id = net_.add(p, dx);
    net_.fill(id, amb_.p_Pa, T, 0, yb);
    return id;
  };
  auto join = [&](int p, int end, Reservoir* r, double cd_in = 1) { net_.pipes[size_t(p)].end[end] = {r, 1.0, 0, 0, cd_in}; };  // 1 m2: wider than any pipe, so the full end is open
  // Entry losses, in velocity heads: 0.5 for a pipe cut square in a box, 0.04 for a well rounded mouth (I. E. Idelchik,
  // Handbook of Hydraulic Resistance, ch. 3), about 0.15 for the cone of a collector.
  const double square = entry_cd(0.5), cone = entry_cd(0.15), rounded = entry_cd(0.04);
  // Flanged or not, a pipe mouth behaves as if it were longer by about 0.6 radii (Levine and Schwinger, Phys. Rev. 73, 1948)
  // This holds for every end that opens into the air, the plenum or a muffler chamber. Collectors have none: there the
  // gas goes on into a pipe of similar width.
  const double mouth = 0.6 * 0.5;
  // Pipes are numbered in two groups, each with half of the cylinders (a bank of a V or flat engine) and what belongs to
  // them, so that two threads can take one each. The numbering doesn't change the result.
  std::vector<int> goes_to(size_t(n), -1), pair_vol;
  for (int k = 0; k < groups; k++) { pair_vol.push_back(volume(0.4 * s_.collector_L, 850, 1, 750)); for (int c : s_.header_pairs[size_t(k)]) goes_to[size_t(c - 1)] = pair_vol.back(); }
  for (int b = 0; b < banks; b++) collector_.push_back(volume(s_.collector_L, 850, 1, 750));
  std::vector<int> m1, m2;
  for (int e = 0; e < s_.exhausts; e++) { m1.push_back(volume(s_.muffler_L * 0.45, 700, 1, 600)); m2.push_back(volume(s_.muffler_L * 0.55, 700, 1, 600)); }
  if (blown) { comp_in_ = volume(1.0, amb_.T_K, 0, amb_.T_K); for (int b = 0; b < banks; b++) turbine_out_.push_back(volume(0.5 * s_.collector_L + 0.2, 800, 1, 700)); }
  // when two banks share one exhaust each brings its own pipe, sized for its share
  const double share = banks > s_.exhausts ? 1 / std::sqrt(2.0) : 1;
  const int G = n > 1 ? 2 : 1, half = n - n / 2;
  const int ports = s_.ports_per_rotor();
  runner_.resize(size_t(n * ports)); header_.resize(size_t(n)); secondary_.resize(size_t(groups)); down_.resize(size_t(banks)); mid_.resize(size_t(s_.exhausts)); tail_.resize(size_t(s_.exhausts));
  // Ports sit a cylinder pitch apart (1.15 bores, estimate) and the collector is at the rear end of the bank. Bends make up
  // most of the difference in distance, not all of it.
  auto reach = [&](int i) {
    if (!scatter_.seed) return 0.0;
    int before = 0, in_bank = 0;
    for (int j = 0; j < n; j++) if (s_.bank[size_t(j)] == s_.bank[size_t(i)]) { in_bank++; before += j < i; }
    return scatter_.header_reach * s_.port_pitch_mm() * (0.5 * (in_bank - 1) - before);
  };
  if (s_.rotary()) { pin_.resize(size_t(n * ports)); pex_.resize(size_t(n)); port_open_.assign(size_t(3 * n * ports), 0); }
  std::vector<size_t> cuts;
  for (int k = 0; k < G; k++) {
    Group q; const int p0 = k ? half : 0, p1 = k || G == 1 ? n : half; q.first = p0 * per; q.last = p1 * per; q.pipe0 = net_.pipes.size();
    group_.push_back(q);
    if (k) { cuts.push_back(net_.pipes.size()); net_.part(); }
    for (int i = p0 * ports; i < p1 * ports; i++) {
      const double d0 = s_.runner_d0_mm * s_.runner_share(i % ports), d1 = s_.runner_d1_mm * s_.runner_share(i % ports);
      const int r = runner_[size_t(i)] = pipe(s_.runner_mm + mouth * d0, d0, d1, g.intake_m, 310, 0, 330 + (1 - (330 - 298.15) / (365 - 298.15)) * (amb_.T_K - 298.15), 1.3, 0.1, 1.3);
      join(r, 0, &vol_[size_t(plenum_)].res, rounded);
      net_.pipes[size_t(r)].end[1] = {s_.rotary() ? &pin_[size_t(i)].gas : &cres_[size_t(i)], 0, 0, 0, 1};
      net_.pipes[size_t(r)].end[1].own = true;
    }
    for (int i = p0; i < p1; i++) {
      const int h = header_[size_t(i)] = pipe(s_.header_mm + reach(i), s_.header_d0_mm, s_.header_d1_mm, g.exhaust_m, 900, 1, 750, 1.4, 0.3, 1.4);
      net_.pipes[size_t(h)].end[0] = {s_.rotary() ? &pex_[size_t(i)].gas : &cres_[size_t(i)], 0, 0, 0, 1};
      net_.pipes[size_t(h)].end[0].own = true;
      join(h, 1, &vol_[size_t(goes_to[size_t(i)] >= 0 ? goes_to[size_t(i)] : collector_[size_t(s_.bank[size_t(i)])])].res, cone);
    }
    for (int j = 0; j < groups; j++) if (j * G / groups == k) {
      const int p = secondary_[size_t(j)] = pipe(s_.secondary_mm, s_.secondary_d_mm, s_.secondary_d_mm, g.exhaust_m, 850, 1, 750, 1.3, 0.2, 1.2);
      join(p, 0, &vol_[size_t(pair_vol[size_t(j)])].res, cone);
      merges_.push_back({pair_vol[size_t(j)], p});
      join(p, 1, &vol_[size_t(collector_[size_t(s_.bank[size_t(s_.header_pairs[size_t(j)][0] - 1)])])].res, cone);
    }
    for (int b = 0; b < banks; b++) if (b * G / banks == k) {
      const int p = down_[size_t(b)] = pipe(s_.pipe_mm * (scatter_.seed && b ? 1 + scatter_.bank_pipe : 1) + mouth * s_.pipe_d_mm * share, s_.pipe_d_mm * share, s_.pipe_d_mm * share, g.exhaust_m * 1.5, 800, 1, 650, 1.3, s_.pipe_loss, 1.0);
      join(p, 0, &vol_[size_t(blown ? turbine_out_[size_t(b)] : collector_[size_t(b)])].res, cone);
      if (!blown) merges_.push_back({collector_[size_t(b)], p});
      join(p, 1, &vol_[size_t(m1[size_t(std::min(b, s_.exhausts - 1))])].res, square);
    }
    if (k == G - 1) {
      duct_ = pipe(s_.duct_mm + (live_ ? 0 : mouth) * s_.duct_d_mm, s_.duct_d_mm, s_.duct_d_mm, g.duct_m > 0 ? g.duct_m : g.intake_m * 1.5, amb_.T_K, 0, amb_.T_K, 1.2, s_.duct_loss, 0);
      join(duct_, 0, &air_in_, rounded); join(duct_, 1, &vol_[size_t(blown ? comp_in_ : throttle_vol_)].res, cone);
    }
    for (int e = 0; e < s_.exhausts; e++) if (e * G / s_.exhausts == k) {
      const int m = mid_[size_t(e)] = pipe(s_.muffler_pipe_mm + 2 * mouth * s_.muffler_pipe_d_mm, s_.muffler_pipe_d_mm, s_.muffler_pipe_d_mm, g.exhaust_m * 1.5, 700, 1, 600, 1.3, 0.3, 1);
      join(m, 0, &vol_[size_t(m1[size_t(e)])].res, square); join(m, 1, &vol_[size_t(m2[size_t(e)])].res, square);
      const int t = tail_[size_t(e)] = pipe(s_.tail_mm + (live_ ? 1 : 2) * mouth * s_.tail_d_mm, s_.tail_d_mm, s_.tail_d_mm, g.tail_m > 0 ? g.tail_m : g.exhaust_m * 1.5, 700, 1, 550, 1.2, 0.2, 1);
      join(t, 0, &vol_[size_t(m2[size_t(e)])].res, square); join(t, 1, live_ ? &mouth_[size_t(e)] : &air_out_, square);
    }
  }
  for (size_t k = 0; k < group_.size(); k++) group_[k].pipe1 = k + 1 < group_.size() ? group_[k + 1].pipe0 : net_.pipes.size();
  // A junction that only one group's pipes reach is that group's work too.
  is_collector_.assign(vol_.size(), 0);
  for (int c : collector_) is_collector_[size_t(c)] = 1;
  std::vector<int> user(vol_.size(), -1);
  user[size_t(throttle_vol_)] = user[size_t(plenum_)] = -2;
  for (size_t k = 0; k < group_.size(); k++) for (size_t i = group_[k].pipe0; i < group_[k].pipe1; i++) for (auto& e : net_.pipes[i].end) for (size_t j = 0; j < vol_.size(); j++)
    if (e.res == &vol_[j].res) user[j] = user[j] == -1 || user[j] == int(k) ? int(k) : -2;
  if (blown) { user[size_t(comp_in_)] = -2; for (int b = 0; b < banks; b++) user[size_t(collector_[size_t(b)])] = user[size_t(turbine_out_[size_t(b)])] = -2; }  // both sides of a turbo are stepped together
  for (size_t j = 0; j < vol_.size(); j++) (user[j] >= 0 ? group_[size_t(user[j])].vols : shared_vols_).push_back(int(j));
  for (auto& p : net_.pipes) for (auto& e : p.end) for (size_t j = 0; j < vol_.size(); j++) if (e.res == &vol_[j].res && user[j] >= 0) e.own = true;
  const auto all = merges_;
  merges_.clear();
  for (const Merge& m : all) { const int u = user[size_t(m.vol)]; (u >= 0 && size_t(m.pipe) >= group_[size_t(u)].pipe0 && size_t(m.pipe) < group_[size_t(u)].pipe1 ? group_[size_t(u)].merges : merges_).push_back(m); }
  // The live engine's mouths feel the air they set in motion, so their extra length is not part of the pipe.
  if (live_) { net_.pipes[size_t(duct_)].end[0].mouth_m = 0.5e-3 * s_.duct_d_mm; for (int t : tail_) net_.pipes[size_t(t)].end[1].mouth_m = 0.5e-3 * s_.tail_d_mm; }
  net_.finish(cuts);
  task_.resize(size_t(s_.cylinders));
  pipe_heat_.assign(net_.pipes.size(), 0); pipe_Tg_.assign(net_.pipes.size(), 0);
  glide_goal_.assign(net_.pipes.size(), 0); glide_rate_.assign(net_.pipes.size(), 0);
}

double Engine::local_angle(int i) const {
  double a = theta_ - fire_[size_t(i)];
  if (a < 0) a += chamber_->cycle();
  return a;
}

PistonValves::PistonValves(const EngineSpec& s, double discharge, double measured_flow) : s_(s), discharge_(discharge), level_(s.measured == Measured::None ? 0 : measured_flow * (s.measured == Measured::F20C ? 1 : kFlowF20B)) {}
void PistonValves::set_speed(double rpm) {
  const bool hi = s_.crossover_rpm > 0 ? rpm >= s_.crossover_rpm : true;
  const CamSet& c = hi ? s_.high : s_.low;
  const double adv = table(s_.phasing, rpm), d = rl::kDeg;
  in_ = {(c.intake.centre_deg - adv) * d, c.intake.duration_deg / 2 * d, c.intake.lift_mm * 1e-3};
  ex_ = {(720 - c.exhaust.centre_deg) * d, c.exhaust.duration_deg / 2 * d, c.exhaust.lift_mm * 1e-3};
}
double PistonValves::intake(double th) { const double L = in_.at(th); return L > 0 ? s_.intake_valves * (level_ > 0 ? intake_area(L, s_.intake_valve_mm * 1e-3, level_) : valve_area(L, s_.intake_valve_mm * 1e-3, discharge_)) : 0; }
double PistonValves::exhaust(double th) { const double L = ex_.at(th); return L > 0 ? s_.exhaust_valves * valve_area(L, s_.exhaust_valve_mm * 1e-3, discharge_) : 0; }

void Engine::set_ports() {
  cam_rpm_ = crank_rpm();
  ports_->set_speed(cam_rpm_);
  evo_ = ports_->exhaust_opens();
}

// Knock breaks ring lands, or splits apex seals. How fast is an estimate: the opening past them grows by 0.02 mm2 a cycle when
// all of the charge goes off at once, less in proportion, and not at all up to 10%, twice trace knock.
double knock_wear_mm2(double knock) { return 0.02 * std::max(knock - 2 * kTraceKnock, 0.0); }

void Engine::set_afr(double afr) {
  if (std::fabs(afr - afr_) < 0.05) return;
  afr_ = afr;
  std::shared_ptr<const GasModel> g;
  if (!mixtures_.empty()) { size_t b = 0; for (size_t i = 1; i < mixtures_.size(); i++) if (std::fabs(mixtures_[i].first - afr) < std::fabs(mixtures_[b].first - afr)) b = i; afr_ = mixtures_[b].first; g = mixtures_[b].second; }
  gas_ = g ? g : std::make_shared<GasModel>(14.7 / afr);
  net_.set_gas(*gas_);
  for (auto& c : cyl_) c.set_gas(gas_);
}

double Engine::friction_torque() const { return fmep_ * s_.swept_m3() / chamber_->cycle(); }
double Engine::inlet_flow() const { return -net_.pipes[size_t(duct_)].end[0].mdot; }
double Engine::outlet_flow(int k) const { return net_.pipes[size_t(tail_[size_t(k)])].end[1].mdot; }
double Engine::outlet_velocity(int k) const { const int p = tail_[size_t(k)]; return net_.velocity(p, net_.pipes[size_t(p)].n - 1); }
double Engine::outlet_density(int k) const { const int p = tail_[size_t(k)]; return net_.density(p, net_.pipes[size_t(p)].n - 1); }
double Engine::inlet_velocity() const { return net_.velocity(duct_, 0); }
double Engine::inlet_volume_flow() const { return -net_.pipes[size_t(duct_)].end[0].vdot; }
double Engine::outlet_volume_flow(int k) const { return net_.pipes[size_t(tail_[size_t(k)])].end[1].vdot; }
void Engine::take_state(const Engine& o) {
  omega = o.omega; throttle = o.throttle; idle_air = o.idle_air; fuel_on = o.fuel_on; spark_on = o.spark_on; spark_mode = o.spark_mode; spark_deg = o.spark_deg; spark_offset_deg = o.spark_offset_deg;
  net_.take_state(o.net_); mouth_ = o.mouth_; glide_goal_ = o.glide_goal_; glide_rate_ = o.glide_rate_;
  for (size_t i = 0; i < vol_.size(); i++) vol_[i] = o.vol_[i];
  for (size_t i = 0; i < cyl_.size(); i++) { cyl_[i] = o.cyl_[i]; own_[i] = o.own_[i]; seal_wear[i] = o.seal_wear[i]; cres_[i] = o.cres_[i]; walls_[i] = o.walls_[i]; now_[i] = o.now_[i]; last_[i] = o.last_[i]; ivc_[i] = o.ivc_[i]; spark_[i] = o.spark_[i]; spark_follow_[i] = o.spark_follow_[i]; open_in_[i] = o.open_in_[i]; open_ex_[i] = o.open_ex_[i]; p_exh_work_[i] = o.p_exh_work_[i]; }
  turbo_ = o.turbo_; boost_err_ = o.boost_err_; wears = o.wears; ring_mm2 = o.ring_mm2; amb_ = o.amb_; air_in_ = o.air_in_; air_out_ = o.air_out_; heat = o.heat; friction_J_ = o.friction_J_; for (int k = 0; k < 3; k++) heat_sum_[k] = o.heat_sum_[k]; afr_ = o.afr_; gas_ = o.gas_;
  ports_->take_state(*o.ports_); evo_ = o.evo_; cam_rpm_ = o.cam_rpm_; theta_ = o.theta_; torque_ = o.torque_; T_exh_ = o.T_exh_; p_plen_ = o.p_plen_; p_col_ = o.p_col_; knock_level_ = o.knock_level_; fmep_ = o.fmep_;
}
double Engine::total_mass() const {
  double m = net_.mass();
  for (auto& v : vol_) m += v.mass();
  for (auto& c : cyl_) m += c.mass();
  return m + leaked_kg();
}

// Everything that belongs to some of the cylinders only: valves, fuel, pipes, and the gas in the cylinders.
void Engine::step_group(int g, double dt) {
  Group& q = group_[size_t(g)];
  const double dth = omega * dt, rpm = crank_rpm(), cycle = chamber_->cycle(), fire = chamber_->fire();
  const int ports = s_.ports_per_rotor();
  // ---- valves at mid step ----
  for (size_t i = size_t(q.first); i < size_t(q.last); i++) {
    double a = local_angle(int(i)) + 0.5 * dth;
    if (a >= cycle) a -= cycle;
    open_in_[i] = ports_->intake(a) * own_[i].valve; open_ex_[i] = ports_->exhaust(a) * own_[i].valve;
    if (s_.rotary()) for (int k = 0; k < ports; k++) port_open_[i * size_t(ports) + size_t(k)] = ports_->intake(k, a) * own_[i].valve;
    if (!s_.rotary()) { net_.pipes[size_t(runner_[i])].end[1].area_eff = open_in_[i]; net_.pipes[size_t(header_[i])].end[0].area_eff = open_ex_[i]; }
    Cylinder& c = cyl_[i];
    if (open_in_[i] > 0 || open_ex_[i] > 0) {
      if (c.two_zone) {  // the exhaust valve is opening on the last of the burn: join the zones first
        const Inflow none;
        c.step(local_angle(int(i)), local_angle(int(i)), 0, false, none, NAN, cal_, walls_[i], rpm);
      }
      const double M = c.chamber_mass();
      cres_[i].set(c.p, c.T, c.fresh_mix(), c.m[kFuel] / M, c.m[kBurned] / M);
    }
  }
  if (s_.rotary()) for (int r = q.first / 3; r < q.last / 3; r++) open_rotor_ports(r, dt);
  // ---- fuel: the injector keeps the air next to the intake valve at the set mixture ----
  if (fuel_on) for (size_t i = size_t(q.first); i < size_t(q.last); i++) {
    const double far = own_[i].fuel / afr_;
    if (open_in_[i] <= 0) continue;
    for (int port = 0; port < ports; port++) {
    if (s_.rotary() && port_open_[i * size_t(ports) + size_t(port)] <= 0) continue;
    const int p = runner_[size_t(s_.pipe_of(int(i)) * ports + port)], nc = net_.pipes[size_t(p)].n;
    for (int k = std::max(0, nc - 3); k < nc; k++) {
      const double V = net_.area(p, k + 0.5) * net_.pipes[size_t(p)].dx, rho = net_.density(p, k), yf = net_.y_fuel(p, k), yb = net_.y_burned(p, k);
      const double air = rho * V * (1 - yf - yb), need = air * far - rho * V * yf;
      if (need > 1e-3 * air * far) {
        // Liquid iso-octane at 298 K holds 308 kJ/kg less than its vapour (NIST WebBook, 35.1 kJ/mol). Half of that
        // heat is taken from the port wall and the back of the valve, half from the air. Estimate.
        net_.inject(p, k, need, need * (gas_->mix(1, 0).enthalpy(298.15) - 0.5 * 308e3));
      }
    }
    }
  }
  // ---- gas ----
  net_.step_share(g, dt);
  if (s_.rotary()) for (size_t i = size_t(q.first); i < size_t(q.last); i++) task_[i].in = Inflow();
  if (s_.rotary()) for (int r = q.first / 3; r < q.last / 3; r++) { for (int k = 0; k < ports; k++) hand_out(pin_[size_t(r * ports + k)], k, dt); hand_out(pex_[size_t(r)], -1, dt); leak_seals(r, dt); }
  if (!s_.rotary()) for (int i = q.first; i < q.last; i++) if (ring_mm2[size_t(i)] > 0) leak_rings(i, dt);
  // ---- cylinders ----
  for (size_t i = size_t(q.first); i < size_t(q.last); i++) {
    Cylinder& c = cyl_[i];
    Task& t = task_[i];
    const double a0 = local_angle(int(i)), a1 = a0 + dth;
    t.closed = open_in_[i] <= 0 && open_ex_[i] <= 0; t.shut = false;
    Inflow& in = t.in;
    if (!s_.rotary()) in = Inflow();
    if (!t.closed && s_.rotary()) { spark_[i] = NAN; ivc_[i] = -1; }
    else if (!t.closed) {
      Reservoir& r = cres_[i];
      in.m[kAir] = r.dm - r.dmf - r.dmb; in.m[kFuel] = r.dmf; in.m[kBurned] = r.dmb; in.H = r.dH; in.jet_J = r.jet; in.m_out = r.out;
      now_[i].air_kg += net_.pipes[size_t(runner_[i])].end[1].mdot * dt;  // all gas for now; the fuel part comes off in the report
      spark_[i] = NAN; ivc_[i] = -1;
      r.clear();
    } else if (ivc_[i] < 0 && a0 > 0.25 * cycle && a0 < fire) {  // the valves have just shut: choose the spark
      ivc_[i] = a0; t.shut = true;
      CylinderReport& w = now_[i];
      w.p_ivc = c.p; w.T_ivc = c.T;
      const double Sp = std::max(chamber_->speed(rpm), 0.1);
      w.K_speed = std::sqrt(2 * c.K / c.chamber_mass()) / Sp; w.u_ivc = c.u_prime() / Sp;
      if (scatter_.seed) c.burn_factor = own_[i].burn * std::exp(scatter_.cycle_burn * normal(own_[i].rng));
      if (spark_on && c.fuel_burnable()) {
        double at;
        if (spark_mode == SparkMode::Optimise) {
          const SparkResult b = best_spark(c, a0, evo_, rpm, cal_, walls_[i]);
          // the search is good to about half a degree; following it slowly keeps that from shaking the cycle
          double& f = spark_follow_[i];
          f = f == 0 ? b.best : f + 0.35 * (b.best - f);
          if (b.knock_limited) f = std::max(f, b.best);  // never earlier than the limit: half a degree can take knock from 5 to 16%
          at = f; w.mbt_deg = (fire - b.mbt) / rl::kDeg; w.knock_limited = b.knock_limited;
        } else at = fire - spark_deg * rl::kDeg;
        at -= extra_spark_deg() * rl::kDeg;
        spark_[i] = std::max(at, a1);
        w.spark_deg = (fire - spark_[i]) / rl::kDeg;
      }
    }
    t.a0 = a0; t.was = c.two_zone; t.knock = c.cyc.knock; t.work = c.cyc.work_J; t.heat = c.cyc.heat_J;
    // fixed steps: the wall heat changes its law where a valve opens or shuts, not at the nearest step
    if (live_) in.open = 1 - std::max(0.0, std::min(a1, evo_) - std::max(a0, ports_->intake_closes())) / dth;
    c.step(a0, a1, dt, t.closed, in, spark_[i], cal_, walls_[i], rpm);
  }
  // ---- what only this group touches ----
  q.torque = q.exh_H = q.exh_m = q.col_sum = 0;
  for (size_t i = size_t(q.first); i < size_t(q.last); i++) {
    q.torque += chamber_->torque(cyl_[i].p - 1e5, task_[i].a0 + 0.5 * dth, omega);
  }
  step_junctions(q.vols, q.merges, q, dt);
  for (size_t p = q.pipe0; p < q.pipe1; p++) { pipe_heat_[p] += net_.pipes[p].heat_W * dt; pipe_Tg_[p] += net_.temperature(int(p), net_.pipes[p].n / 2) * dt; }
}

// ---- rotary ----
// Chamber k of a rotor burns k turns after the first, so the chamber ahead of it is k - 1: its trailing apex is this one's
// leading apex.
void Engine::open_rotor_ports(int rotor, double dt) {
  const int ports = s_.ports_per_rotor();
  auto view = [&](PortView& v, int port, double& area) {
    double sum = 0; int n = 0;
    v.who[0] = v.who[1] = -1;
    for (int i = 3 * rotor; i < 3 * rotor + 3; i++) if (port_area(i, port) > 0 && n < 2) { v.who[n++] = i; sum += port_area(i, port); }
    area = sum;
    if (!n) return;
    double p = 0, T = 0, yf = 0, yb = 0;
    for (int k = 0; k < n; k++) {
      const Cylinder& c = cyl_[size_t(v.who[k])];
      const double w = v.share[k] = port_area(v.who[k], port) / sum, M = c.chamber_mass();
      p += w * c.p; T += w * c.T; yf += w * c.m[kFuel] / M; yb += w * c.m[kBurned] / M;
    }
    v.gas.set(p, T, gas_->mix(yf, yb), yf, yb);
  };
  for (int i = 3 * rotor; i < 3 * rotor + 3; i++) if ((open_in_[size_t(i)] > 0 || open_ex_[size_t(i)] > 0) && cyl_[size_t(i)].two_zone) { const Inflow none; const double a = local_angle(i); cyl_[size_t(i)].step(a, a, 0, false, none, NAN, cal_, walls_[size_t(i)], crank_rpm()); }
  for (int k = 0; k < ports; k++) view(pin_[size_t(rotor * ports + k)], k, net_.pipes[size_t(runner_[size_t(rotor * ports + k)])].end[1].area_eff);
  view(pex_[size_t(rotor)], -1, net_.pipes[size_t(header_[size_t(rotor)])].end[0].area_eff);
  (void)dt;
}
void Engine::hand_out(PortView& v, int port, double dt) {
  Reservoir& r = v.gas;
  auto add = [&](int i, const Reservoir& q, double w) {
    Inflow& in = task_[size_t(i)].in;
    in.m[kAir] += w * (q.dm - q.dmf - q.dmb); in.m[kFuel] += w * q.dmf; in.m[kBurned] += w * q.dmb; in.H += w * q.dH; in.jet_J += w * q.jet; in.m_out += w * q.out;
    if (port >= 0) now_[size_t(i)].air_kg += w * q.dm;
  };
  for (int k = 0; k < 2; k++) if (v.who[k] >= 0) add(v.who[k], r, v.share[k]);
  r.clear();
  if (v.who[1] < 0) return;
  // As a seal crosses the port, gas passes from one chamber to the next through both parts of the opening in turn.
  Reservoir side[2];
  double A[2];
  for (int k = 0; k < 2; k++) { const Cylinder& c = cyl_[size_t(v.who[k])]; const double M = c.chamber_mass(); side[k].set(c.p, c.T, c.fresh_mix(), c.m[kFuel] / M, c.m[kBurned] / M); A[k] = port_area(v.who[k], port); }
  orifice(side[0], side[1], A[0] * A[1] / std::hypot(A[0], A[1]), dt);
  for (int k = 0; k < 2; k++) add(v.who[k], side[k], 1);
}
// Past rings that knock has worn, to the case. The gas next to them is the last to burn.
void Engine::leak_rings(int i, double dt) {
  Cylinder& a = cyl_[size_t(i)];
  if (a.p <= amb_.p_Pa) return;
  Group& q = group_[size_t(i >= group_[0].last)];
  const auto c = a.corner(a.burned_fraction() > 0.85 ? 0 : -1);
  const double dm = std::min(0.02 * a.chamber_mass(), ring_mm2[size_t(i)] * 1e-6 * a.p / std::sqrt(c.R * c.T) * nozzle_psi(amb_.p_Pa / a.p, nozzle_gamma(c.gamma)) * dt);
  a.take(dm, c, dm * c.h); q.leak += dm; q.leak_H += dm * c.h;
}
void Engine::leak_seals(int rotor, double dt) {
  const double area = cal_.rotary.leak_mm2 * 1e-6;
  Group& q = group_[size_t(rotor * 3 >= group_[0].last)];
  auto flow = [&](double p, const Cylinder::Corner& c, double p_low, double A, double M) { return std::min(0.02 * M, A * p / std::sqrt(c.R * c.T) * nozzle_psi(p_low / p, nozzle_gamma(c.gamma)) * dt); };
  for (int k = 0; k < 3; k++) {
    const int i = 3 * rotor + k, ahead = 3 * rotor + (k + 2) % 3;
    Cylinder &a = cyl_[size_t(i)], &b = cyl_[size_t(ahead)];
    const bool on = a.p >= b.p;
    Cylinder &hi = on ? a : b, &lo = on ? b : a;
    const auto c = hi.corner(on ? 1 : 0);
    // the apex between them is the trailing one of the chamber ahead
    const double dm = flow(hi.p, c, lo.p, area * own_[size_t(ahead)].seal * seal_wear[size_t(ahead)], hi.chamber_mass());
    double in[kLumps]; for (int l = 0; l < kLumps; l++) in[l] = dm * c.m[l];
    hi.take(dm, c, dm * c.h); lo.give(in, dm * c.h);
  }
  // Side and corner seals, to the case at outside pressure. 0.3 of an apex seal per chamber: an estimate. The case holds
  // gas of this engine's own mixture.
  for (int k = 0; k < 3; k++) {
    Cylinder& a = cyl_[size_t(3 * rotor + k)];
    const double A = 0.3 * area;
    if (a.p >= amb_.p_Pa) { const auto c = a.corner(0); const double dm = flow(a.p, c, amb_.p_Pa, A, a.chamber_mass()); a.take(dm, c, dm * c.h); q.leak += dm; q.leak_H += dm * c.h; }
    else {
      const double Z = 1 / (1 + afr_), yf = Z, T = 360; const auto x = gas_->mix(yf, 0);
      Cylinder::Corner c{}; c.T = T; c.R = x.R; c.gamma = 1 + x.R / x.cv(T); c.m[kFuel] = yf; c.m[kAir] = 1 - yf; c.h = x.enthalpy(T);
      const double dm = flow(amb_.p_Pa, c, a.p, A, a.chamber_mass());
      double in[kLumps]; for (int l = 0; l < kLumps; l++) in[l] = dm * c.m[l];
      a.give(in, dm * c.h); q.leak -= dm; q.leak_H -= dm * c.h;
    }
  }
}

void Engine::step_junctions(const std::vector<int>& vols, const std::vector<Merge>& merges, Group& sum, double dt) {
  for (int k : vols) {
    Volume& v = vol_[size_t(k)];
    if (is_collector_[size_t(k)]) {  // exhaust temperature as a gauge would average it: enthalpy flow over mass flow where the headers end
      sum.exh_H += v.T * v.res.out; sum.exh_m += v.res.out; sum.col_sum += v.p * dt / double(collector_.size());
    }
    v.update(*gas_, dt);
  }
  for (const Merge& m : merges) { auto& end = net_.pipes[size_t(m.pipe)].end[0]; end.ram = collector_ram(vol_[size_t(m.vol)], net_.area(m.pipe, 0), end.thrust, kMergeCos); }
}

// A tailpipe that breathes in first gets back what it has just breathed out. Half a ball of gas, one pipe radius wide, sits
// in front of the mouth and is replaced by what passes through it. Without it the gas at the mouth turns three times as
// dense from one step to the next each time the flow turns round, and the sound gets a kink. The size is an estimate.
void Engine::stir_mouth(Reservoir& r, double radius_m) {
  const double V = 2 * kPi / 3 * radius_m * radius_m * radius_m, M = r.p * V / (r.R * r.T);
  double h = r.h, yf = r.yf, yb = r.yb;
  if (r.dm > 0) { const double w = 1 - std::exp(-r.dm / M); h += w * (r.dH / r.dm - h); yf += w * (r.dmf / r.dm - yf); yb += w * (r.dmb / r.dm - yb); }
  if (r.out > 0) { const double w = 1 - std::exp(-r.out / M); h += w * (air_out_.h - h); yf -= w * yf; yb -= w * yb; }
  const auto m = gas_->mix(yf, yb);
  r.set(amb_.p_Pa, m.T_from_enthalpy(h, r.T), m, yf, yb);
  r.clear();
}

// Butterfly plate: open area grows as 1 - cos(angle), 3 to 88 degrees
double Engine::plate_share() const {
  const double ang = (3 + 85 * std::clamp(throttle, 0.0, 1.0)) * rl::kDeg, ref = std::cos(3 * rl::kDeg);
  return std::clamp(1 - std::cos(ang) / ref + 0.0002, 0.0, 1.0);
}
void Engine::step_turbos(double dt) {
  Volume &in = vol_[size_t(comp_in_)], &out = vol_[size_t(throttle_vol_)], &pl = vol_[size_t(plenum_)];
  for (size_t k = 0; k < turbo_.size(); k++) {
    Turbo& t = turbo_[k];
    t.expand(vol_[size_t(collector_[k])].res, vol_[size_t(turbine_out_[k])].res, dt);
    t.compress(in.res, out.res, s_.intercooler, amb_.T_K, dt);
    t.turn(dt, live_ ? 0 : 0.2 * crank_rpm() * 6 / s_.cycle_deg());
  }
  // Blow-off valve: its diaphragm feels the pressure across the throttle, so it opens when the throttle shuts and lets the
  // charge back to the compressor's inlet. 4 cm2 per turbo; starts at 0.4 bar and is wide open at 0.6. Estimate.
  const double open = std::clamp((out.p - pl.p - 4e4) / 2e4, 0.0, 1.0);
  if (open > 0 && out.p > in.p) orifice(out.res, in.res, 4e-4 * double(turbo_.size()) * open, dt);
}
void Engine::end_turbo_cycle() {
  // The wastegate holds the mean charge pressure.
  double p = 0; const double n = double(turbo_.size());
  for (auto& t : turbo_) { p += t.sum.ratio / std::max(t.sum.t, 1e-9) / n; }
  const double err = p * vol_[size_t(comp_in_)].p * 1e-5 - (amb_.p_Pa * 1e-5 + s_.boost_bar);
  for (auto& t : turbo_) {
    t.gate = std::clamp(t.gate + (live_ ? 3 * t_cycle_ : 0.15) * err + 0.5 * (err - boost_err_), 0.0, 1.0);
    t.end_cycle();
  }
  boost_err_ = err;
}
void Engine::step(double dt) {
  const double dth = omega * dt, rpm = crank_rpm(), cycle = chamber_->cycle();
  if (std::fabs(rpm - cam_rpm_) > 20) set_ports();
  if (s_.runner_throttles) for (int r : runner_) {
    PipeNet::Pipe& q = net_.pipes[size_t(r)];
    q.end[0].area_eff = 0.88 * net_.area(r, 0) * plate_share() + idle_air / double(runner_.size());
  }
  auto part = [&](int g) { step_group(g, dt); };
  if (team && group_.size() > 1) team->run(part); else for (int g = 0; g < int(group_.size()); g++) part(g);
  // ---- what the groups share ----
  net_.gather();
  Volume& tv = vol_[size_t(throttle_vol_)];
  Volume& pl = vol_[size_t(plenum_)];
  const double At = kPi / 4 * s_.throttle_mm * s_.throttle_mm * 1e-6;
  const double plate = s_.runner_throttles ? 0.88 * At : 0.88 * At * plate_share() + idle_air;
  if (!live_) orifice(tv.res, pl.res, plate, dt, tv.head);  // the duct runs straight into the throttle body
  else {
    // Flow follows the square root of the pressure difference, which is infinitely steep at zero: with the plate wide open
    // a fixed step carries too much over and the next one back, for ever. So the difference is taken at the end of the
    // step: what it would be after this step's pipe flows, less what the plate flow m takes away, m^2 = C^2 (d - k m).
    auto rise = [](const Volume& v) { return (v.res.gamma - 1) * v.res.dH / v.V; };
    const double pa = tv.p + rise(tv), pb = pl.p + rise(pl), fwd = pa + tv.head - pb;
    const bool out = fwd > 0;
    const double d = std::fabs(fwd);  // to flow back, gas must first stop the stream that comes through the duct
    if (d > 0) {
      const Volume& up = out ? tv : pl;
      const double k = up.res.gamma * up.res.R * up.T * (1 / tv.V + 1 / pl.V), C2 = plate * plate * dt * dt * 2 * up.p / (up.res.R * up.T);
      const double m = 0.5 * (std::sqrt(C2 * k * C2 * k + 4 * C2 * d) - C2 * k), left = std::max(d - k * m, 0.0);
      const double ta = tv.res.p, tb = pl.res.p;
      if (out) { tv.res.p = pa; pl.res.p = pa + tv.head - left; } else { pl.res.p = pb; tv.res.p = pb - left; }
      orifice(tv.res, pl.res, plate, dt, out ? tv.head : 0);
      tv.res.p = ta; pl.res.p = tb;
    }
  }
  if (!turbo_.empty()) step_turbos(dt);
  Group rest;
  step_junctions(shared_vols_, merges_, rest, dt);
  if (live_) for (size_t e = 0; e < mouth_.size(); e++) stir_mouth(mouth_[e], 0.5e-3 * s_.tail_d_mm);
  plen_sum_ += pl.p * dt; t_cycle_ += dt;
  torque_ = 0;
  for (Group& q : group_) { torque_ += q.torque; exh_H_ += q.exh_H; exh_m_ += q.exh_m; col_sum_ += q.col_sum; leaked_ += q.leak; leaked_H_ += q.leak_H; q.leak = q.leak_H = 0; }
  exh_H_ += rest.exh_H; exh_m_ += rest.exh_m; col_sum_ += rest.col_sum;
  for (size_t i = 0; i < cyl_.size(); i++) {
    Cylinder& c = cyl_[i];
    const double a0 = task_[i].a0, a1 = a0 + dth, k0 = task_[i].knock, w0 = task_[i].work;
    ledger_.work_J += c.cyc.work_J - w0; ledger_.heat_J += c.cyc.heat_J - task_[i].heat; ledger_.port_J += task_[i].in.H;
    if (task_[i].shut) { closings_++; last_closed_ = int(i); }
    if (!task_[i].was && c.two_zone) firings_++;
    if (k0 < 0 && c.cyc.knock >= 0) knock_level_ = std::max(knock_level_, c.cyc.knock);
    if (a0 < 0.25 * cycle || a0 >= 0.75 * cycle) p_exh_work_[i] += c.cyc.work_J - w0;  // intake and exhaust strokes
    if (c.two_zone && c.T_b > 1500) now_[i].NO_ppm = 1e6 * c.nNO / (c.p * c.V / (kR * c.T));
    if (a1 >= cycle) end_of_cycle(int(i));
  }
  if (live_) { glide_pipe(dt); friction_J_ += friction_torque() * dth; }
  theta_ += dth;
  if (theta_ >= cycle) {
    theta_ -= cycle;
    if (exh_m_ > 0) T_exh_ = exh_H_ / exh_m_;
    if (t_cycle_ > 0) { p_plen_ = plen_sum_ / t_cycle_; p_col_ = col_sum_ / t_cycle_; if (live_) heat_cycle(); else warm_pipes(); }
    if (!turbo_.empty()) end_turbo_cycle();
    if (!s_.fuel_map.empty()) set_afr(s_.fuel_map.at(crank_rpm(), p_plen_ * 1e-5, afr_));
    exh_H_ = exh_m_ = plen_sum_ = col_sum_ = t_cycle_ = 0;
  }
}

Engine::Trace::Row Engine::Trace::at(double d) const {
  d = std::fmod(d, cycle_deg); if (d < 0) d += cycle_deg;
  const double q = d / kStep; const size_t i = std::min(size_t(q), row.size() - 2); const double w = q - double(i);
  const Row &a = row[i], &b = row[i + 1];
  auto mix = [&](double x, double y) { return x + w * (y - x); };
  auto port = [&](const Port& x, const Port& y) { return Port{mix(x.area, y.area), mix(x.p0, y.p0), mix(x.T0, y.T0), mix(x.yb, y.yb), mix(x.p, y.p)}; };
  Row r;
  r.p = mix(a.p, b.p); r.T = mix(a.T, b.T); r.T_u = mix(a.T_u, b.T_u); r.T_b = mix(a.T_b, b.T_b); r.burned = mix(a.burned, b.burned); r.m = mix(a.m, b.m); r.m_all = mix(a.m_all, b.m_all);
  r.flame_m_s = mix(a.flame_m_s, b.flame_m_s); r.u_prime = mix(a.u_prime, b.u_prime); r.eddy_m = mix(a.eddy_m, b.eddy_m); r.h = mix(a.h, b.h);
  for (size_t k = 0; k < a.in.size(); k++) r.in.push_back(port(a.in[k], b.in[k]));
  r.ex = port(a.ex, b.ex); r.flame = w < 0.5 ? a.flame : b.flame; r.v_u = w < 0.5 ? a.v_u : b.v_u;
  return r;
}
Engine::Trace Engine::trace(int i) {
  Trace t;
  const double cycle = chamber_->cycle(); const int ports = s_.ports_per_rotor();
  t.rpm = crank_rpm(); t.cycle_deg = cycle / rl::kDeg; t.fire_deg = chamber_->fire() / rl::kDeg; t.evo_deg = evo_ / rl::kDeg; t.wall = walls_[size_t(i)];
  t.row.resize(size_t(t.cycle_deg / Trace::kStep + 1.5));
  const int in0 = runner_[size_t(s_.pipe_of(i) * ports)], hd = header_[size_t(s_.pipe_of(i))];
  auto still = [&](int p, int cell, double area) {
    const double T = net_.temperature(p, cell), v = net_.velocity(p, cell), yf = net_.y_fuel(p, cell), yb = net_.y_burned(p, cell), P = net_.pressure(p, cell);
    const auto x = gas_->mix(yf, yb); const double g = 1 + x.R / x.cv(T), M2 = v * v / (g * x.R * T), s = 1 + 0.5 * (g - 1) * M2;
    return Trace::Port{area, P * std::pow(s, g / (g - 1)), T * s, yb, P};
  };
  auto now = [&] {
    const Cylinder& c = cyl_[size_t(i)];
    Trace::Row r;
    r.p = c.p; r.T = c.two_zone ? (c.T_u * (c.chamber_mass() - c.m_b) + c.T_b * c.m_b) / c.chamber_mass() : c.T; r.T_u = c.two_zone ? c.T_u : c.T; r.T_b = c.two_zone ? c.T_b : c.T; r.burned = c.burned_fraction(); r.m = c.chamber_mass(); r.m_all = c.mass();
    r.u_prime = c.u_prime(); r.eddy_m = chamber_->eddy_length(c.V); r.h = c.wall_h;
    for (int k = 0; k < ports; k++) r.in.push_back(still(in0 + k, net_.pipes[size_t(in0 + k)].n - 1, s_.rotary() ? port_open_[size_t(i * ports + k)] : open_in_[size_t(i)]));
    r.ex = still(hd, 0, open_ex_[size_t(i)]); r.flame = c.flame; r.v_u = c.m_b > 0 ? (c.V - c.V_b) / std::max(c.chamber_mass() - c.m_b, 1e-9) : c.V / std::max(c.chamber_mass(), 1e-9);
    return r;
  };
  Trace::Row a = now();
  double at = local_angle(i) / rl::kDeg, turned = 0, held = 0, mb = cyl_[size_t(i)].two_zone ? cyl_[size_t(i)].m_b : 0;
  while (turned < cycle * (1 + 1e-9) + rl::kDeg) {
    const double dt = std::min(net_.max_dt(0.85), 0.5 * rl::kDeg / omega);
    const bool open = open_in_[size_t(i)] > 0;
    step(dt); turned += dt * omega;
    const Cylinder& c = cyl_[size_t(i)];
    Trace::Row b = now();
    if (open && open_in_[size_t(i)] <= 0) { t.ivc_deg = at; const double M = c.m[0] + c.m[1] + c.m[2]; t.yb_fresh = c.m[kBurned] / M; t.phi = c.m[kFuel] / std::max(c.m[kAir], 1e-12) / kStoichFuelAir; }
    if (!std::isnan(spark_[size_t(i)])) t.spark_deg = spark_[size_t(i)] / rl::kDeg;
    if (c.burning() && c.m_b > 0) {
      auto f = c.flame;
      const double pos = chamber_->position(c.V, local_angle(i)), v_u = (c.V - c.V_b) / std::max(c.chamber_mass() - c.m_b, 1e-9), A = chamber_->front(f, c.V_b, c.V, pos, v_u);
      if (A > 1e-6 && b.burned < 0.93) held = std::max(c.m_b - mb, 0.0) / dt * v_u / A;
      mb = c.m_b;
    } else mb = 0;
    b.flame_m_s = b.burned > 0 ? held : 0;  // past the last 7% its last speed holds
    double end = at + dt * omega / rl::kDeg;
    for (double q = std::ceil(at / Trace::kStep - 1e-9) * Trace::kStep; q <= end + 1e-9; q += Trace::kStep) {
      const double w = std::clamp((q - at) / (end - at), 0.0, 1.0);
      Trace two; two.cycle_deg = 2 * Trace::kStep; two.row = {a, b};
      size_t k = size_t(std::lround(std::fmod(q, t.cycle_deg) / Trace::kStep));
      t.row[k] = two.at(w * Trace::kStep);
    }
    a = b; at = std::fmod(end, t.cycle_deg);
  }
  t.row.back() = t.row.front();
  return t;
}
void Engine::end_of_cycle(int i) {
  Cylinder& c = cyl_[size_t(i)];
  CylinderReport& q = now_[size_t(i)];
  const double Vd = chamber_->displacement(), rpm = crank_rpm(), tc = 60 * chamber_->turns() / std::max(rpm, 50.0), top = std::round(chamber_->fire() / rl::kDeg);
  q.imep_Pa = c.cyc.work_J / Vd; q.pmep_Pa = -p_exh_work_[size_t(i)] / Vd; q.p_max_Pa = c.cyc.p_max; q.heat_J = c.cyc.heat_J; q.fuel_kg = c.cyc.fuel_kg;
  q.knock = c.cyc.knock; q.residual = c.residual; q.u_prime = c.cyc.u_prime_spark; q.unburned = c.cyc.unburned;
  q.th_pmax_deg = c.cyc.th_pmax / rl::kDeg - top; q.th_50_deg = c.cyc.th_50 / rl::kDeg - top; q.burn_deg = (c.cyc.th_90 - c.cyc.th_10) / rl::kDeg;
  // Metal temperatures follow the heat of the last cycle through the resistance of the metal and its cooling side.
  Walls& w = walls_[size_t(i)];
  auto relax = [&](double& T, double cool, double Q, double A, double Rth) { T += 0.3 * (std::clamp(cool + Q / tc / A * Rth, 300.0, 700.0) - T); };
  if (live_) for (int k = 0; k < 3; k++) heat_sum_[k] += c.cyc.heat[k];  // to the heat masses, see heat_cycle
  else for (int k = 0; k < 3; k++) { const auto m = chamber_->cooling(k); relax(w.K[k], m.K, c.cyc.heat[k], m.m2, m.m2K_W); }
  const double Sp = chamber_->rubbing_speed(rpm);
  double fmep = rub_.Pa(c.cyc.p_max, Sp);
  if (live_) fmep += (oil_drag(heat.T[HeatModel::Oil]) - 1) * rub_.oily_Pa(Sp);  // what the oil resists grows as it gets thick
  fmep_ += 0.5 * (fmep - fmep_);
  q.knock_integral = c.knock_integral;
  if (wears) { const double mm2 = knock_wear_mm2(q.knock); if (s_.rotary()) seal_wear[size_t(i)] = std::min(seal_wear[size_t(i)] + mm2 / cal_.rotary.leak_mm2, 13.0); else ring_mm2[size_t(i)] = std::min(ring_mm2[size_t(i)] + mm2, 6.0); }
  last_[size_t(i)] = q;
  q = CylinderReport();
  p_exh_work_[size_t(i)] = 0;
  knock_level_ *= 0.7;
  c.begin_cycle();
}

// Exhaust pipe walls settle where the gas gives as much heat as the outside takes: free convection in moving air
// (30 W/m2K) and radiation from oxidised steel (emissivity 0.8).
// Live: metal has no steps in its temperature. All pipes changing at once would be a kink in the sound, heard as a click
// when the throttle shuts. So each glides to its next temperature during the cycle, one pipe per step in turn.
void Engine::glide_pipe(double dt) {
  const size_t n = net_.pipes.size(), k = glide_at_ = (glide_at_ + 1) % n;
  const double r = glide_rate_[k], T = net_.pipes[k].wall_K, go = glide_goal_[k];
  if (r != 0) { const double to = T + r * dt * double(n); const bool there = r > 0 ? to >= go : to <= go; net_.set_wall(int(k), there ? go : to); if (there) glide_rate_[k] = 0; }
}
// One cycle's heat to the heat masses, and their temperatures back to the walls the gas sees.
void Engine::heat_cycle() {
  HeatFlows f;
  f.seconds = t_cycle_; f.friction = friction_J_; f.rpm = crank_rpm(); f.pipe = &hot_J_;
  for (int k = 0; k < 3; k++) { f.wall[k] = heat_sum_[k]; heat_sum_[k] = 0; }
  friction_J_ = 0;
  for (int r : runner_) f.intake += pipe_heat_[size_t(r)];  // a pipe counts heat into the gas
  for (size_t k = 0; k < hot_pipes_.size(); k++) hot_J_[k] = -pipe_heat_[size_t(hot_pipes_[k])];
  std::fill(pipe_heat_.begin(), pipe_heat_.end(), 0.0); std::fill(pipe_Tg_.begin(), pipe_Tg_.end(), 0.0);
  heat.advance(f);
  for (Walls& w : walls_) for (int k = 0; k < 3; k++) w.K[k] = heat.T[k];
  auto glide = [&](int p, double K) { glide_goal_[size_t(p)] = K; glide_rate_[size_t(p)] = (K - net_.pipes[size_t(p)].wall_K) / t_cycle_; };
  for (size_t k = 0; k < hot_pipes_.size(); k++) glide(hot_pipes_[k], heat.pipe_K[k]);
  for (int r : runner_) glide(r, heat.runner_K());
  if (wears && heat.scuff_mm2 > 0) for (size_t i = 0; i < walls_.size(); i++) { if (s_.rotary()) seal_wear[i] = std::min(seal_wear[i] + heat.scuff_mm2, 13.0); else ring_mm2[i] = std::min(ring_mm2[i] + heat.scuff_mm2, 6.0); }
  heat.scuff_mm2 = 0;
}
void Engine::walls_from_heat() {
  for (Walls& w : walls_) for (int k = 0; k < 3; k++) w.K[k] = heat.T[k];
  for (size_t k = 0; k < hot_pipes_.size(); k++) net_.set_wall(hot_pipes_[k], heat.pipe_K[k]);
  for (int r : runner_) net_.set_wall(r, heat.runner_K());
  std::fill(glide_rate_.begin(), glide_rate_.end(), 0.0);
}
void Engine::set_ambient(double T_K) {
  amb_.T_K = heat.set.ambient_K = T_K;
  const auto air = gas_->mix(0, 0);
  air_in_.set(amb_.p_Pa, T_K, air, 0, 0); air_out_.set(amb_.p_Pa, T_K, air, 0, 0);
}
void Engine::warm_pipes() {
  for (size_t k = 0; k < net_.pipes.size(); k++) {
    auto& p = net_.pipes[k];
    const bool hot = std::find(header_.begin(), header_.end(), int(k)) != header_.end() || std::find(down_.begin(), down_.end(), int(k)) != down_.end() ||
                     std::find(secondary_.begin(), secondary_.end(), int(k)) != secondary_.end() || std::find(mid_.begin(), mid_.end(), int(k)) != mid_.end() || std::find(tail_.begin(), tail_.end(), int(k)) != tail_.end();
    const double Q = pipe_heat_[k] / t_cycle_, Tg = pipe_Tg_[k] / t_cycle_;
    pipe_heat_[k] = pipe_Tg_[k] = 0;
    if (!hot) continue;
    const double A = kPi * 0.5 * (p.spec.d0_m + p.spec.d1_m) * p.spec.length_m, q = -Q / A;  // W/m2 from gas to wall
    const double hin = std::clamp(q / std::max(Tg - p.wall_K, 20.0), 5.0, 5000.0);
    double lo = amb_.T_K, hi = std::max(Tg, lo + 1);
    for (int i = 0; i < 40; i++) { const double T = 0.5 * (lo + hi); if (hin * (Tg - T) > 30 * (T - amb_.T_K) + 0.8 * 5.67e-8 * (std::pow(T, 4) - std::pow(amb_.T_K, 4))) lo = T; else hi = T; }
    const double next = p.wall_K + 0.3 * (lo - p.wall_K);
    if (live_) { glide_goal_[k] = next; glide_rate_[k] = (next - p.wall_K) / t_cycle_; } else net_.set_wall(int(k), next);
  }
}

void Engine::run_cycle() {
  const double start = theta_;
  double turned = 0;
  const double cycle = chamber_->cycle();
  while (turned < cycle - 1e-9) {
    double dt = net_.max_dt(0.85);
    dt = std::min({dt, 1.0 * rl::kDeg / omega, (cycle - turned) / omega + 1e-12});
    step(dt);
    turned += dt * omega;
  }
  (void)start;
}

EngineReport Engine::report() const {
  EngineReport r;
  r.rpm = crank_rpm();
  const double n = double(last_.size()), rho = amb_.p_Pa / (gas_->R[kAir] * amb_.T_K), Vd = chamber_->displacement();
  double fuel = 0, air = 0;
  for (auto& c : last_) {
    r.knock_cyl.push_back(c.knock); r.heat_W += c.heat_J;
    r.imep_Pa += c.imep_Pa / n; r.pmep_Pa += c.pmep_Pa / n; r.p_max_Pa += c.p_max_Pa / n; r.spark_deg += c.spark_deg / n; r.mbt_deg += c.mbt_deg / n;
    r.residual += c.residual / n; r.NO_ppm += c.NO_ppm / n; r.th_50_deg += c.th_50_deg / n; r.th_pmax_deg += c.th_pmax_deg / n; r.burn_deg += c.burn_deg / n;
    r.u_prime += c.u_prime / n; r.K_speed += c.K_speed / n; r.u_ivc += c.u_ivc / n; r.T_ivc += c.T_ivc / n; r.p_ivc += c.p_ivc / n;
    r.knock = std::max(r.knock, c.knock); r.knock_integral = std::max(r.knock_integral, c.knock_integral); r.knock_limited |= c.knock_limited;
    fuel += c.fuel_kg / n; air += c.air_kg / n;
    r.imep_cyl.push_back(c.imep_Pa);
  }
  const double fa = 1 / afr_;
  r.ve = air / (1 + fa) / (rho * Vd);  // what passed the valves is air and its fuel
  r.fmep_Pa = rub_.Pa(r.p_max_Pa, chamber_->rubbing_speed(r.rpm));
  r.bmep_Pa = r.imep_Pa - r.fmep_Pa;
  r.torque_Nm = r.bmep_Pa * s_.swept_m3() / chamber_->cycle();
  r.power_W = r.torque_Nm * omega;
  // lower heating value from the same enthalpies the solver burns
  static const double lhv = [] { Moles a = fuel_air(1), b{}; const auto e = element_mol(a); b[CO2] = e[EC]; b[H2O] = e[EH] / 2; b[N2] = e[EN] / 2; return (enthalpy_J(a, 298.15) - enthalpy_J(b, 298.15)) / (a[IC8H18] * kSpeciesData[IC8H18].W_kg_mol); }();
  const double fuel_in = air * fa / (1 + fa);
  { const double per_s = crank_rpm() / 60 / (s_.cycle_deg() / 360); r.heat_W *= per_s; r.fuel_W = fuel_in * lhv * n * per_s; }
  r.bte = fuel_in > 0 ? r.bmep_Pa * Vd / (fuel_in * lhv) : 0;
  for (auto& t : turbo_) {
    const double n = double(turbo_.size()), T = std::max(t.last.t, 1e-9);
    r.p_charge_Pa += t.last.ratio / T / n * vol_[size_t(comp_in_)].p; r.T_compressor_K += t.last.T_out / std::max(t.last.m, 1e-9) / n; r.turbo_rpm += t.last.omega / T * 30 / kPi / n;
    r.z += t.last.z / T / n; r.z_min += t.last.z_min / n; r.z_max += t.last.z_max / n; r.surge += t.last.back_s / T / n; r.wastegate += t.last.gate / T / n;
    r.compressor_W += t.last.shaft_out / T; r.turbine_W += t.last.shaft_in / T; r.rim_m_s += t.last.omega / T * 0.5 * t.size.wheel_m / n; r.turbo_flow += t.last.m / T;
  }
  if (!turbo_.empty()) r.T_charge_K = charge_temperature();
  r.afr = afr_; r.T_exhaust_K = T_exh_; r.p_collector_Pa = p_col_; r.p_plenum_Pa = p_plen_;
  (void)fuel;
  return r;
}

EngineReport solve_speed(const EngineSpec& s, std::shared_ptr<const Tables> t, const Calibration& c, double rpm, const SteadyOptions& o, Engine** keep) {
  auto e = std::make_unique<Engine>(s, std::move(t), c, o.grid, o.ambient);
  e->omega = rpm / 60 * 2 * kPi; e->throttle = o.throttle; e->spark_offset_deg = o.spark_offset_deg;
  double prev = 0;
  int k = 0;
  EngineReport r;
  std::vector<EngineReport> tail;
  const bool blown = s.boost_bar > 0;
  const int least = blown ? std::max(o.min_cycles, 30) : o.min_cycles, most = blown ? 3 * o.max_cycles : o.max_cycles;
  if (!o.seal_wear.empty()) e->seal_wear = o.seal_wear;
  if (!o.ring_mm2.empty()) e->ring_mm2 = o.ring_mm2;
  for (k = 1; k <= most; k++) {
    if (o.stop && o.stop->load()) throw std::runtime_error("stopped");
    e->run_cycle();
    r = e->report();
    const double d = std::fabs(r.imep_Pa - prev) / std::max(std::fabs(r.imep_Pa), 1e4);
    prev = r.imep_Pa; r.settle = d;
    tail.push_back(r);
    if (tail.size() > 6) tail.erase(tail.begin());
    // Settled when the last six cycles all lie within the tolerance of each other. Comparing neighbours only is not
    // enough: a slow drift of metal temperature or a late change of the wave pattern slips through.
    double lo = 1e99, hi = -1e99;
    for (auto& x : tail) { lo = std::min(lo, x.imep_Pa); hi = std::max(hi, x.imep_Pa); }
    if (k >= least && tail.size() == 6 && hi - lo < 1.5 * o.tolerance * std::max(std::fabs(r.imep_Pa), 1e4)) break;
  }
  // Pipe waves can take two or three cycles to repeat. The answer is the mean of the last six.
  auto mean = [&](double EngineReport::*f) { double s = 0; for (auto& x : tail) s += x.*f; r.*f = s / double(tail.size()); };
  for (auto f : {&EngineReport::torque_Nm, &EngineReport::power_W, &EngineReport::imep_Pa, &EngineReport::pmep_Pa, &EngineReport::fmep_Pa, &EngineReport::bmep_Pa, &EngineReport::ve, &EngineReport::bte, &EngineReport::p_max_Pa, &EngineReport::T_exhaust_K, &EngineReport::residual, &EngineReport::NO_ppm, &EngineReport::p_collector_Pa, &EngineReport::p_plenum_Pa, &EngineReport::spark_deg, &EngineReport::mbt_deg}) mean(f);
  if (blown) for (auto f : {&EngineReport::p_charge_Pa, &EngineReport::T_compressor_K, &EngineReport::turbo_rpm, &EngineReport::z, &EngineReport::surge, &EngineReport::wastegate, &EngineReport::compressor_W, &EngineReport::turbine_W, &EngineReport::turbo_flow}) mean(f);
  r.cycles = std::min(k, most);
  if (keep) *keep = e.release();
  return r;
}
std::vector<EngineReport> sweep(const EngineSpec& s, std::shared_ptr<const Tables> t, const Calibration& c, const std::vector<double>& rpms, int threads, const SteadyOptions& o) {
  std::vector<EngineReport> r(rpms.size());
  std::atomic<size_t> next{0};
  std::vector<std::thread> th;
  std::string error;
  std::mutex m;
  for (int i = 0; i < threads; i++) th.emplace_back([&] {
    for (size_t k; (k = next++) < rpms.size();) {
      const size_t j = rpms.size() - 1 - k;  // fast ones last to first: slow speeds cost the most and are few
      try { r[j] = solve_speed(s, t, c, rpms[j], o); } catch (const std::exception& e) { std::lock_guard<std::mutex> l(m); error = e.what(); }
    }
  });
  for (auto& x : th) x.join();
  if (!error.empty()) throw std::runtime_error(error);
  return r;
}
}  // namespace rl
