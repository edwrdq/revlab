#include "heat.hpp"
#include "chamber.hpp"
#include <algorithm>
#include <cmath>

namespace rl {
double oil_viscosity_mm2_s(double T_K) { return 0.1403 * std::exp(869.72 / (104.4 + std::clamp(T_K - kCelsius, -40.0, 200.0))); }
double oil_drag(double T_K) { static const double ref = oil_viscosity_mm2_s(100 + kCelsius); return std::max(1.0, std::pow(oil_viscosity_mm2_s(T_K) / ref, 0.3)); }

// Heat capacities in J/(kg K): aluminium 900, cast iron 460, steel 500, a half and half mix of water and glycol 3500, engine oil 2100.
static constexpr double kAlu = 900, kIron = 460, kSteel = 500, kMix = 3500, kOil = 2100;
static constexpr double kBoil_K = 129 + kCelsius;       // the mix under a cap of 1.1 bar
static constexpr double kSteam_J_kg = 2.0e6;            // to boil it off: mostly the water in it
static constexpr double kPipeWall_m = 2e-3;             // of the exhaust, estimate

void HeatModel::size(const EngineSpec& s, const double m2[3], const double R[3], std::vector<double> pipe_m2, const std::vector<char>& header) {
  rotary_ = s.rotary(); redline_ = s.redline_rpm; pipe_m2_ = std::move(pipe_m2); header_ = header;
  header_m2_ = 0; for (size_t k = 0; k < pipe_m2_.size(); k++) if (header_[k]) header_m2_ += pipe_m2_[k];
  const double n = s.cylinders, litres = s.displacement_m3() * 1e3;
  // Air through the engine at its redline, against a 2 litre four at 7900 rpm: heat goes with it, so everything that cools is fitted by it.
  size_ = litres / 2 * (s.rotary() ? 2 : 1) * s.redline_rpm / 7900 * (1 + s.boost_bar);
  for (int k = 0; k < 3; k++) G_[k] = n * m2[k] / R[k];
  // Metal between gas and coolant, thicknesses as in the resistances: head 10 mm of aluminium, piston crown and ring belt 12 mm,
  // liner 6 mm of iron; housing 10 mm of aluminium, rotor face 8 mm of iron. Estimates.
  const double kg[3] = {n * m2[0] * 0.010 * 2700, n * m2[1] * (rotary_ ? 0.008 * 7200 : 0.012 * 2700), n * m2[2] * (rotary_ ? 0.010 * 2700 : 0.006 * 7200)};
  C_[Hot] = kg[0] * kAlu; C_[Mover] = kg[1] * (rotary_ ? kIron : kAlu); C_[Cool] = kg[2] * (rotary_ ? kAlu : kIron);
  // Exhaust valve: heads of steel, 30 mm wide weighing about 25 g without the stem. 1.5 W/K of it reach the head through seat and
  // guide, which puts it near 700 to 800 C at full load, where such valves run. Estimates.
  const double d = s.exhaust_valve_mm / 30;
  const double valves = rotary_ ? 0 : n * s.exhaust_valves;
  C_[Valve] = valves * 0.025 * d * d * d * kSteel; G_valve_ = valves * 1.5 * d;
  valve_share_ = rotary_ ? 0 : s.exhaust_valves * kPi / 4 * s.exhaust_valve_mm * s.exhaust_valve_mm * 1e-6 / m2[0];
  // its back and stem stand in the port: 1.5 times the face, and the gas is quicker there than in the pipe
  valve_back_ = rotary_ || header_m2_ <= 0 ? 0 : std::min(0.3, 2 * valve_share_ * m2[0] * n * 1.5 / header_m2_);
  // Coolant with the rest of block and head, which it wets. A 2 litre car holds about 6 kg of coolant and 4 kg of oil; bare
  // aluminium fours weigh some 90 kg, of which about 40 warm up with the coolant. Estimates.
  water_kg_ = 3 * litres * (rotary_ ? 2 : 1);
  C_[Coolant] = water_kg_ * kMix + 20 * litres * (rotary_ ? 1.5 : 1) * kAlu;
  C_[Oil] = 2 * litres * (rotary_ ? 1.5 : 1) * kOil;
  pipe_K.assign(pipe_m2_.size(), set.ambient_K);
}
void HeatModel::start(bool cold) {
  level = 1; boiling = melted = false; scuff_mm2 = worn_mm2 = 0; books_ = {};
  const double a = set.ambient_K;
  if (cold) { for (double& t : T) t = a; for (double& t : pipe_K) t = a; }
  else {  // near what a warm engine has at part load
    T[Hot] = 450; T[Mover] = 500; T[Cool] = 400; T[Valve] = 800; T[Coolant] = set.thermostat_K + 6; T[Oil] = 370;
    for (size_t k = 0; k < pipe_K.size(); k++) pipe_K[k] = header_[k] ? 750 : 600;
  }
}
void HeatModel::take_state(const HeatModel& o) {
  for (int k = 0; k < kNodes; k++) T[k] = o.T[k];
  if (T[Valve] <= 0) T[Valve] = 800;
  if (pipe_K.size() == o.pipe_K.size()) pipe_K = o.pipe_K; else { const double h = o.header_K(); for (double& t : pipe_K) t = h; }
  level = o.level; worn_mm2 = o.worn_mm2; melted = o.melted; set = o.set; books_ = {};
}
double HeatModel::header_K() const { double s = 0; for (size_t k = 0; k < pipe_K.size(); k++) if (header_[k]) s += pipe_K[k] * pipe_m2_[k]; return header_m2_ > 0 ? s / header_m2_ : set.ambient_K; }
double HeatModel::headroom_K() const { return rotary_ ? 603 - T[Hot] : std::min({583 - T[Hot], 523 - T[Cool], 673 - T[Mover]}); }
double HeatModel::runner_K() const { return set.ambient_K + (T[Coolant] - set.ambient_K) * (330 - 298.15) / (365 - 298.15); }
double HeatModel::stored_J() const {
  double s = 0;
  for (int k = 0; k < kNodes; k++) s += C_[k] * T[k];
  for (size_t k = 0; k < pipe_K.size(); k++) s += pipe_m2_[k] * kPipeWall_m * 7850 * kSteel * pipe_K[k];
  return s;
}
void HeatModel::advance(const HeatFlows& f) {
  if (f.seconds <= 0) return;
  const double all = f.seconds * set.speedup;
  const int n = std::clamp(int(std::ceil(all / 0.1)), 1, 200);  // the quickest mass, a valve, takes about 8 s
  for (int i = 0; i < n; i++) part(all / n, f);
}
void HeatModel::part(double dt, const HeatFlows& f) {
  const double a = set.ambient_K, s = dt / f.seconds;  // of the cycle's heat
  double Q[kNodes] = {};                               // J into each
  double in = 0, out = 0;
  // ---- from the gas, as solved ----
  const double to_valve = valve_share_ * f.wall[0];
  Q[Hot] += (f.wall[0] - to_valve) * s; Q[Valve] += to_valve * s; Q[Mover] += f.wall[1] * s; Q[Cool] += f.wall[2] * s;
  Q[Coolant] -= f.intake * s;
  in += (f.wall[0] + f.wall[1] + f.wall[2] - f.intake) * s;
  books_.cylinders += (f.wall[0] + f.wall[1] + f.wall[2]) * s; books_.intake += f.intake * s; books_.friction += f.friction * s;
  // ---- friction: about half of it is made by pistons and rings on the liner (Heywood, ch. 13), or by the seals on the housing; the rest in bearings and valve gear goes to the oil ----
  // The rubbing heat is spread over the whole bore, most of it below the hot top, so it goes to the block and not to the node that stands for the hot top.
  Q[Coolant] += 0.5 * f.friction * s; Q[Oil] += 0.5 * f.friction * s; in += f.friction * s;
  // ---- through the metal ----
  // Less coolant leaves part of the walls dry. Steam cools them hardly at all.
  const double wet = std::max(level, 0.05), Tc = T[Coolant], To = T[Oil];
  auto pass = [&](Node from, Node to, double W_K) { const double q = W_K * (T[from] - T[to]) * dt; Q[from] -= q; Q[to] += q; };
  pass(Hot, Coolant, G_[0] * wet); pass(Cool, Coolant, G_[2] * wet);
  // A piston gives about 64% of its heat to the liner through rings and skirt and the rest to the oil. A rotor gives all to the oil inside it.
  if (rotary_) pass(Mover, Oil, G_[1]); else { pass(Mover, Coolant, 0.64 * G_[1] * wet); pass(Mover, Oil, 0.36 * G_[1]); pass(Valve, Hot, G_valve_); }
  // Oil warms and cools with the block around it, and in most engines through a plate cooler in the coolant. Estimate.
  pass(Oil, Coolant, (rotary_ ? 100 : 700) * size_ * wet);
  // ---- radiator ----
  // The pump turns with the engine: 2 kg/s at the redline of the 2 litre four. Air: 2 m/s that always moves on a test stand, 8 with
  // the fan. Heat passes by the usual formula for crossed streams (Incropera, ch. 11) with 0.23 m2 of core for that engine and
  // 2600 W/K at 8 m/s, growing with the 0.6th power of the air. All sizes are estimates.
  const double want = set.fan == 1 ? 1 : set.fan == 0 ? 0 : std::clamp((Tc - (95 + kCelsius)) / 3 + 0.5, 0.0, 1.0);
  air_m_s = 2 + 6 * want;
  open = std::clamp((Tc - set.thermostat_K) / 12, 0.0, 1.0);
  const double pump = 2 * size_ * std::min(f.rpm / redline_, 1.3) * open * wet;
  auto exchanger = [&](double Cl, double Ca, double UA) {  // W per kelvin between the two inlets
    const double lo = std::min(Cl, Ca), hi = std::max(Cl, Ca);
    if (lo <= 1e-6) return 0.0;
    const double r = lo / hi, N = UA / lo;
    return lo * (1 - std::exp(std::pow(N, 0.22) / r * (std::exp(-r * std::pow(N, 0.78)) - 1)));
  };
  const double rho_cp = 99000 / (287.05 * a) * 1006;
  const double rad = exchanger(pump * kMix, 0.23 * size_ * set.radiator * air_m_s * rho_cp, 2600 * size_ * set.radiator * std::pow(air_m_s / 8, 0.6)) * (Tc - a) * dt;
  Q[Coolant] -= rad; out += rad; books_.radiator += rad;
  // A rotary has oil coolers in the air, behind a valve that opens from 60 to 70 C.
  if (rotary_) {
    const double go = std::clamp((To - 333) / 10, 0.0, 1.0);
    const double q = go * exchanger(0.6 * size_ * f.rpm / redline_ * kOil, 0.10 * size_ * air_m_s * rho_cp, 900 * size_ * std::pow(air_m_s / 8, 0.6)) * (To - a) * dt;
    Q[Oil] -= q; out += q; books_.cooler += q;
  }
  // Block and sump to the air around them, estimate
  { const double q = 15 * size_ * (Tc - a) * dt, p = 10 * size_ * (To - a) * dt; Q[Coolant] -= q; Q[Oil] -= p; out += q + p; books_.outside += q + p; }
  // ---- exhaust pipes: gas in, free convection in moving air (30 W/m2K) and radiation out, as in Solve ----
  if (f.pipe) for (size_t k = 0; k < pipe_K.size() && k < f.pipe->size(); k++) {
    if (pipe_m2_[k] <= 0) continue;
    double q = (*f.pipe)[k] * s; in += q; books_.pipes += q;
    if (header_[k] && valve_back_ > 0) { Q[Valve] += valve_back_ * q; q -= valve_back_ * q; }
    const double C = pipe_m2_[k] * kPipeWall_m * 7850 * kSteel, t = pipe_K[k], t2 = t * t, slope = pipe_m2_[k] * (30 + 4 * 0.8 * 5.67e-8 * t2 * t);
    const double loss0 = pipe_m2_[k] * (30 * (t - a) + 0.8 * 5.67e-8 * (t2 * t2 - a * a * a * a)), rise = (q - loss0 * dt) / (C + slope * dt);  // half implicit, so no step is too long
    pipe_K[k] += rise; const double gone = q - C * rise; out += gone; books_.outside += gone;
  }
  for (int k = 0; k < kNodes; k++) if (C_[k] > 0) T[k] += Q[k] / C_[k];
  // ---- the coolant can't be hotter than it boils: what is too much leaves as steam past the cap ----
  boiling = T[Coolant] > kBoil_K && level > 0;
  if (boiling) {
    const double q = (T[Coolant] - kBoil_K) * C_[Coolant], kg = std::min(q / kSteam_J_kg, level * water_kg_);
    T[Coolant] -= kg * kSteam_J_kg / C_[Coolant]; level -= kg / water_kg_; out += kg * kSteam_J_kg; books_.steam += kg * kSteam_J_kg;
  }
  // ---- damage ----
  // The oil film on a liner gives up near 250 C, aluminium pistons go soft above 400 C and heads warp above 310 C. A rotary's
  // housing warps and its seals lose their springs above 330 C at the hot side. For every 10 K over, 0.02 mm2 a second opens past
  // the rings of each cylinder, or a rotary's seals leak 0.04 more. All estimates.
  const double worn = (rotary_ ? 0.004 : 0.002) * std::max(0.0, -headroom_K()) * dt;
  scuff_mm2 += worn; worn_mm2 += worn;
  if (T[Hot] > 577 + kCelsius || (!rotary_ && T[Mover] > 577 + kCelsius)) melted = true;
  books_.in += in; books_.out += out;
}
}  // namespace rl
