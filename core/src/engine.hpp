// A complete engine: cylinders, valves, pipes and volumes stepped together. Live and Solve both use this class,
// with different grids and time steps.
#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "cylinder.hpp"
#include "heat.hpp"
#include "pipes.hpp"
#include "spec.hpp"
#include "turbo.hpp"

namespace rl {
class Team;
struct Ambient { double p_Pa = 99000, T_K = 298.15; };  // SAE J1349 reference air: 25 C, 99 kPa dry
// No two cylinders are alike, and no two burns. Spreads are standard deviations, drawn from the seed: the same seed gives
// the same engine and the same cycles. All are estimates, see docs/AUDIO.md. seed 0: none of it, as in Solve.
struct Scatter {
  uint32_t seed = 0;
  double cycle_burn = 0.10;       // turbulence that one burn meets, relative
  double cylinder_burn = 0.02;    // the same, fixed for a cylinder
  double cylinder_valve = 0.015;  // valve flow
  double cylinder_fuel = 0.015;   // injector flow
  double cylinder_seal = 0.10;    // leakage of an apex seal
  double header_reach = 0.3;      // part of the distance from port to collector that the bends don't even out
  double bank_pipe = 0.03;        // the second bank's pipe is longer by this much
};
struct Grid { double intake_m = 0.012, exhaust_m = 0.014; bool single = false; Scatter scatter = {}; double tail_m = 0, duct_m = 0; };  // single: the live engine, pipe cells in single precision. tail, duct: cells of the two pipes that end in the open, 0: 1.5 times the rest

struct LiftCurve {  // smooth lift with continuous acceleration that starts and ends at zero
  double centre = 0, half = 1, lift = 0;  // rad, rad, m; centre in local crank angle
  double at(double th) const {
    double x = th - centre;
    if (x > 2 * kPi) x -= 4 * kPi; else if (x < -2 * kPi) x += 4 * kPi;
    x /= half;
    const double z = x * x;
    if (z >= 1) return 0;
    const double z4 = z * z * z * z;
    return lift * (1 + z * (-5.0 / 3) + z4 * (5.0 / 3 - z));  // powers 2, 8 and 10
  }
};
// Valves on cams, one or two sets of lobes.
class PistonValves final : public Openings {
 public:
  PistonValves(const EngineSpec& s, double discharge, double measured_flow);
  void set_speed(double rpm) override;
  double intake(double th) override;
  double exhaust(double th) override;
  double intake_closes() const override { return in_.centre + in_.half; }
  double exhaust_opens() const override { return ex_.centre - ex_.half; }
  double intake_lift(double th) const override { return in_.at(th) / 0.012; }
  double exhaust_lift(double th) const override { return ex_.at(th) / 0.012; }
  void take_state(const Openings& o) override { const auto& v = static_cast<const PistonValves&>(o); in_ = v.in_; ex_ = v.ex_; }
 private:
  const EngineSpec& s_;
  double discharge_, level_;
  LiftCurve in_, ex_;
};
// Effective flow area of one valve, m2. See DECISIONS.md for the discharge data.
double valve_area(double lift_m, double head_d_m, double discharge);
// The same for an intake valve, from measured heads: Honda R&D Technical Review 11-1 (1999), fig. 16. `level` is 1 for the F20C, and
// kFlowF20B for the F20B, whose 34 mm valves flow that much of what the F20C's 36 mm ones would at their size.
double intake_area(double lift_m, double head_d_m, double level);
constexpr double kFlowF20B = 0.934;
Friction friction_law(const EngineSpec& s, const Calibration& cal);

struct CylinderReport {  // one finished cycle of one cylinder
  double imep_Pa = 0, pmep_Pa = 0, p_max_Pa = 0, air_kg = 0, fuel_kg = 0, heat_J = 0, spark_deg = 0, mbt_deg = 0, knock = -1, residual = 0;
  double th_pmax_deg = 0, th_50_deg = 0, burn_deg = 0, NO_ppm = 0, u_prime = 0, p_ivc = 0, T_ivc = 0, unburned = 0, knock_integral = 0;
  double K_speed = 0, u_ivc = 0;  // mean flow and turbulence speed at intake closing, in mean piston speeds
  bool knock_limited = false;
};
struct EngineReport {  // average over the cylinders, one engine cycle
  double rpm = 0, torque_Nm = 0, power_W = 0, imep_Pa = 0, pmep_Pa = 0, fmep_Pa = 0, bmep_Pa = 0, ve = 0, bte = 0, p_max_Pa = 0;
  double T_exhaust_K = 0, spark_deg = 0, mbt_deg = 0, knock = -1, residual = 0, NO_ppm = 0, th_50_deg = 0, th_pmax_deg = 0, burn_deg = 0, p_collector_Pa = 0, p_plenum_Pa = 0, afr = 0;
  double u_prime = 0, K_speed = 0, u_ivc = 0, T_ivc = 0, p_ivc = 0, knock_integral = 0;
  bool knock_limited = false;
  int cycles = 0;
  // turbo, mean of all; zero without one. z: place on the compressor map, -1 no flow, 0 surge line, 1 choke
  double p_charge_Pa = 0, T_charge_K = 0, T_compressor_K = 0, turbo_rpm = 0, z = 0, z_min = 0, z_max = 0, surge = 0, wastegate = 0, compressor_W = 0, turbine_W = 0, rim_m_s = 0, turbo_flow = 0;
  double settle = 1;  // relative change of indicated pressure over the last cycle
  std::vector<double> imep_cyl, knock_cyl;
  double heat_W = 0, fuel_W = 0;  // lost to the walls of the cylinders, and the energy of the fuel
};

// How far the end of the charge is from going off by itself: 1 far away, 0 it would as the last of it burns, below 0 the share
// that does, which up to 0.05 is trace knock.
inline double knock_margin(double integral, double knock) { return knock > 0 ? -knock : 1 - std::min(integral, 1.0); }

class Engine {
 public:
  Engine(EngineSpec spec, std::shared_ptr<const Tables> tables, const Calibration& cal, const Grid& grid, const Ambient& amb = {});

  // ---- controls ----
  double omega = 100;           // rad/s
  Team* team = nullptr;         // shares each step between two threads, a bank each; not owned
  double throttle = 1;          // 0 closed to 1 wide open
  double idle_air = 0;          // m2 of extra opening past the throttle
  bool fuel_on = true, spark_on = true;
  enum class SparkMode { Optimise, Map } spark_mode = SparkMode::Optimise;
  double spark_deg = 20;        // before top centre, for Map
  double spark_offset_deg = 0;  // added to the optimum

  void step(double dt);         // one time step
  double max_dt() const { return net_.max_dt(); }
  void run_cycle();             // one engine cycle at constant speed, steps as large as the pipes allow
  // One more cycle, written down for one cylinder every half degree: what the field solver takes from Solve.
  struct Trace {
    static constexpr double kStep = 0.5;  // degrees
    struct Port { double area = 0, p0 = 1e5, T0 = 300, yb = 0, p = 1e5; };  // effective m2; the gas in the pipe brought to rest, which feeds the chamber; and its pressure as it flows, which the chamber empties against
    struct Row {
      double p = 0, T = 0, T_u = 0, T_b = 0, burned = 0, m = 0, m_all = 0, flame_m_s = 0, u_prime = 0, eddy_m = 0, h = 0;  // flame: burned mass flow over fresh density and front
      std::vector<Port> in; Port ex;
      WorkingChamber::Flame flame; double v_u = 0;  // where the zone model has its fronts, and m3/kg of the fresh gas
    };
    double rpm = 0, cycle_deg = 720, fire_deg = 360, ivc_deg = 0, evo_deg = 0, spark_deg = 0, phi = 1, T_crevice = 430, yb_fresh = 0;
    Walls wall;
    std::vector<Row> row;  // [0, cycle], both ends
    Row at(double deg) const;
  };
  Trace trace(int cyl);
  EngineReport report() const;  // from each cylinder's last finished cycle

  // ---- readouts ----
  const EngineSpec& spec() const { return s_; }
  double theta() const { return theta_; }                          // 0 to one cycle, cylinder 1 fires at chamber().fire()
  double local_angle(int cyl) const;
  int cylinders() const { return s_.cylinders; }
  const Cylinder& cylinder(int i) const { return cyl_[size_t(i)]; }
  Cylinder& cylinder_mut(int i) { return cyl_[size_t(i)]; }
  double gas_torque() const { return torque_; }                    // N m, gas pressure and piston inertia, this instant
  double friction_torque() const;                                  // N m, always positive
  double inlet_flow() const;                                       // kg/s into the mouth
  int outlets() const { return int(tail_.size()); }
  double outlet_flow(int k) const;                                 // kg/s out of tailpipe k
  double outlet_velocity(int k) const;
  double outlet_density(int k) const;
  double inlet_velocity() const;
  double inlet_volume_flow() const;                                // m3/s of gas through the mouth, inward
  double outlet_volume_flow(int k) const;                          // m3/s outward: what the outside air feels
  void take_state(const Engine& from);                             // goes on where the same engine on another grid was
  double plenum_pressure() const { return vol_[size_t(plenum_)].p; }
  // Behind the throttle: the plenum, or the runners when each has its own
  double manifold_pressure() const {
    if (!s_.runner_throttles) return plenum_pressure();
    double p = 0; for (int r : runner_) p += net_.pressure(r, net_.pipes[size_t(r)].n / 2) / double(runner_.size());
    return p;
  }
  const CylinderReport& last(int cyl) const { return last_[size_t(cyl)]; }
  double intake_lift(int cyl) const { return ports_->intake_lift(local_angle(cyl)); }
  double exhaust_lift(int cyl) const { return ports_->exhaust_lift(local_angle(cyl)); }
  const WorkingChamber& chamber() const { return *chamber_; }
  int cells() const { return net_.cells(); }
  const PipeNet& net() const { return net_; }
  const Walls& walls(int cyl) const { return walls_[size_t(cyl)]; }
  double total_mass() const;
  uint64_t firings() const { return firings_; }
  double knock_level() const { return knock_level_; }
  int closings() const { return closings_; }     // counts every time a cylinder has just shut its valves to compress
  int last_closed() const { return last_closed_; }
  double ivc_angle(int cyl) const { return ivc_[size_t(cyl)]; }
  double evo_angle() const { return evo_; }
  int header_pipe(int cyl) const { return header_[size_t(s_.pipe_of(cyl))]; }                          // number in net()
  int runner_pipe(int cyl) const { return runner_[size_t(s_.pipe_of(cyl) * s_.ports_per_rotor())]; }  // the first, when a rotor has several
  double header_length_m(int cyl) const { return net_.pipes[size_t(header_[size_t(s_.pipe_of(cyl))])].spec.length_m; }
  // rotary: leakage of the seal at a chamber's trailing apex over that of a sound one
  std::vector<double> seal_wear;
  std::vector<double> ring_mm2;                                    // pistons: opening that knock has worn past the rings
  bool wears = false;                                              // whether knock damages this engine as it runs
  const std::vector<Turbo>& turbos() const { return turbo_; }
  std::vector<Turbo>& turbos_mut() { return turbo_; }
  double charge_pressure() const { return vol_[size_t(throttle_vol_)].p; }
  double charge_temperature() const { return vol_[size_t(throttle_vol_)].T; }
  double afr() const { return afr_; }
  // advance the tuning adds to the best there is
  double extra_spark_deg() const { return spark_offset_deg + s_.ignition_deg + (s_.ignition_map.empty() ? 0 : s_.ignition_map.at(crank_rpm(), p_plen_ * 1e-5, 0)); }
  double leaked_kg() const { double m = leaked_; for (auto& q : group_) m += q.leak; return m; }                     // past side and corner seals to the case, net
  double leaked_J() const { double h = leaked_H_; for (auto& q : group_) h += q.leak_H; return h; }
  void leak_seals(int rotor, double dt);                           // one step of flow past the seals of a rotor
  Openings& ports() { return *ports_; }
  // What has crossed the walls of all chambers since the start, to close the balance
  struct Ledger { double port_J = 0, work_J = 0, heat_J = 0; };
  const Ledger& ledger() const { return ledger_; }
  double outlet_area(int k) const { const int p = tail_[size_t(k)]; return net_.area(p, net_.pipes[size_t(p)].n); }
  double header_pressure(int cyl) const { return net_.pressure(header_[size_t(s_.pipe_of(cyl))], 0); }  // Pa, next to the port
  double header_wall_K(int cyl) const { return net_.pipes[size_t(header_[size_t(s_.pipe_of(cyl))])].wall_K; }
  void set_afr(double afr);
  void set_ambient(double T_K);                                    // of the air outside; the live engine changes it in small steps
  // Live only: where the wall heat and the friction go, once a cycle. Solve keeps its walls at what a warm, well cooled engine has.
  HeatModel heat;
  double thick_oil_torque() const { return live_ ? (oil_drag(heat.T[HeatModel::Oil]) - 1) * rub_.oily_Pa(chamber_->rubbing_speed(crank_rpm())) * s_.swept_m3() / chamber_->cycle() : 0; }  // N m more friction than with oil at 100 C
  double exhaust_K() const { return T_exh_; }                      // where the headers end, mean of the last cycle
  void walls_from_heat();                                          // after heat has been set from outside, before the first step
  double crank_rpm() const { return omega * 60 / (2 * kPi); }

 private:
  void build(const Grid& g);
  void set_ports();
  void end_of_cycle(int cyl);
  void warm_pipes();
  void glide_pipe(double dt);
  void heat_cycle();
  double heat_sum_[3] = {0, 0, 0}, friction_J_ = 0;                // J since the cycle began
  std::vector<int> hot_pipes_; std::vector<double> hot_J_;         // exhaust pipes, in the order the heat model has them
  std::vector<double> glide_goal_, glide_rate_;  // K and K/s, for each pipe of the live engine
  size_t glide_at_ = 0;
  EngineSpec s_;
  std::shared_ptr<const Tables> tab_;
  Calibration cal_;
  Friction rub_{};
  Ambient amb_;
  std::shared_ptr<const GasModel> gas_;
  std::shared_ptr<const WorkingChamber> chamber_;
  std::unique_ptr<Openings> ports_;
  PipeNet net_;
  std::vector<Volume> vol_;
  Reservoir air_in_, air_out_;
  std::vector<Reservoir> mouth_;  // the gas just outside each tailpipe, live engine only
  void stir_mouth(Reservoir& r, double radius_m);
  std::vector<Cylinder> cyl_;
  struct Task { Inflow in; double a0 = 0, knock = 0, work = 0, heat = 0; bool closed = false, was = false, shut = false; };  // one cylinder's part of a step
  struct Merge { int vol, pipe; };
  struct alignas(64) Group {  // cylinders first to last - 1 with their pipes: work for one thread
    int first = 0, last = 0;
    size_t pipe0 = 0, pipe1 = 0;
    std::vector<int> vols;       // junctions that only pipes of this group reach
    std::vector<Merge> merges;   // and the pipes they point into
    double torque = 0, exh_H = 0, exh_m = 0, col_sum = 0, leak = 0, leak_H = 0;  // this step's share of the sums
  };
  std::vector<Group> group_;
  void step_group(int g, double dt);
  void step_turbos(double dt);
  void end_turbo_cycle();
  void leak_rings(int cyl, double dt);
  std::vector<Turbo> turbo_;
  std::vector<int> turbine_out_;
  int comp_in_ = -1;
  double boost_err_ = 0;
  std::vector<std::pair<double, std::shared_ptr<const GasModel>>> mixtures_;  // for every air to fuel ratio of the map, made ahead: the sound thread takes no memory
  double plate_share() const;  // open part of the throttle
  void step_junctions(const std::vector<int>& vols, const std::vector<Merge>& merges, Group& sum, double dt);
  std::vector<Task> task_;
  std::vector<Reservoir> cres_;
  // rotary: what a rotor's pipes see. While two chambers share a port the pipe sees both, by area.
  struct PortView { Reservoir gas; int who[2] = {-1, -1}; double share[2] = {0, 0}; };
  std::vector<PortView> pin_, pex_;
  void open_rotor_ports(int rotor, double dt);
  void hand_out(PortView& v, int port, double dt);
  std::vector<double> port_open_;  // of every intake port, chamber by chamber
  double port_area(int chamber, int port) const { return port < 0 ? open_ex_[size_t(chamber)] : port_open_[size_t(chamber * s_.ports_per_rotor() + port)]; }  // -1: the exhaust port
  std::vector<int> shared_vols_;
  std::vector<Merge> merges_;  // shared collectors and the pipe each points into
  std::vector<Walls> walls_;
  std::vector<CylinderReport> now_, last_;
  std::vector<double> fire_, ivc_, spark_, spark_follow_, open_in_, open_ex_, p_exh_work_;
  std::vector<char> is_collector_;
  std::vector<int> runner_, header_, secondary_, down_, mid_, tail_, collector_;
  int duct_ = -1, plenum_ = -1, throttle_vol_ = -1;
  double evo_ = 0, cam_rpm_ = -1;
  Scatter scatter_;
  struct Own { double burn = 1, valve = 1, fuel = 1, seal = 1; uint64_t rng = 0; };  // what sets a cylinder apart
  std::vector<Own> own_;
  bool live_ = false;  // steps are set by the sound rate
  double theta_ = 0, torque_ = 0, afr_ = 12.8;
  double exh_H_ = 0, exh_m_ = 0, T_exh_ = 900, plen_sum_ = 0, col_sum_ = 0, t_cycle_ = 0, p_plen_ = 0, p_col_ = 0;
  std::vector<double> pipe_heat_, pipe_Tg_;
  Ledger ledger_;
  double knock_level_ = 0, fmep_ = 1e5, leaked_ = 0, leaked_H_ = 0;
  int closings_ = 0, last_closed_ = 0;
  uint64_t firings_ = 0;
};

// Runs an engine at one speed until cycles repeat.
std::shared_ptr<const WorkingChamber> make_chamber(const EngineSpec& s, const Calibration& cal = {});
std::unique_ptr<Openings> make_openings(const EngineSpec& s, const Calibration& cal = {});
struct SteadyOptions { double throttle = 1, spark_offset_deg = 0, tolerance = 0.002; int min_cycles = 12, max_cycles = 60; Grid grid; Ambient ambient; std::vector<double> seal_wear, ring_mm2; std::atomic<bool>* stop = nullptr; };
double knock_wear_mm2(double knock);  // what one cycle adds to the opening past rings or an apex seal
EngineReport solve_speed(const EngineSpec& s, std::shared_ptr<const Tables> t, const Calibration& c, double rpm, const SteadyOptions& o = {}, Engine** keep = nullptr);
std::vector<EngineReport> sweep(const EngineSpec& s, std::shared_ptr<const Tables> t, const Calibration& c, const std::vector<double>& rpms, int threads, const SteadyOptions& o = {});
}  // namespace rl
