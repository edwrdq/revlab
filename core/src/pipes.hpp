// One-dimensional compressible flow in a network of pipes: MUSCL-Hancock with HLLC, varying area, wall friction,
// wall heat and carried composition. Pipe ends meet reservoirs (cylinders, volumes, the outside air) through
// orifices; every flux that leaves a pipe enters its reservoir, so the network conserves mass and energy exactly.
#pragma once
#include <algorithm>
#include <vector>
#include "gas.hpp"

namespace rl {
class Team;
inline constexpr double kPiPipe = 3.14159265358979323846;
// Isentropic nozzle mass flow over area times p0 / sqrt(R T0). The subsonic branch is the ellipse of ISO 6358,
// corrected at small pressure drops. It stays within 0.2% of the exact expression and needs no powers.
struct NozzleGamma { double psi_c, r_c; };
NozzleGamma nozzle_gamma(double gamma);
double nozzle_psi(double ratio, const NozzleGamma& g);

struct Reservoir {  // gas at rest that pipe ends and orifices see
  double p = 1e5, T = 300, R = 287, gamma = 1.4, h = 0, yf = 0, yb = 0;
  // what has flowed in during this step
  double dm = 0, dmf = 0, dmb = 0, dH = 0, out = 0, jet = 0, push = 0;  // push: momentum, kg m/s
  void clear() { dm = dmf = dmb = dH = out = jet = push = 0; }
  void set(double p_Pa, double T_K, const GasModel::Mix& m, double y_fuel, double y_burned) {
    p = p_Pa; T = T_K; R = m.R; gamma = 1 + m.R / m.cv(T_K); h = m.enthalpy(T_K); yf = y_fuel; yb = y_burned;
  }
};
// Flow from a to b through an effective area, for one step. Returns kg/s. head: dynamic pressure of the gas in a, when a
// is a stretch of pipe that leads straight to the opening. Only flow from a to b can use it.
double orifice(Reservoir& a, Reservoir& b, double area_eff, double dt, double head = 0);

struct Volume {  // a plenum or junction
  double V = 1e-3, m[kLumps] = {}, U = 0, T = 300, p = 1e5;
  double wall_area = 0, wall_K = 300, h_W_m2K = 0;
  Reservoir res;
  double push = 0, head = 0;       // of the gas inside, as it came in: momentum flux in N and dynamic pressure in Pa
  void fill(const GasModel& g, double p_Pa, double T_K, double yf, double yb);
  void update(const GasModel& g, double dt);  // takes in res.d*, then clears it
  double mass() const { return m[0] + m[1] + m[2]; }
};

struct PipeSpec {
  double length_m = 0.3, d0_m = 0.04, d1_m = 0.04;  // diameter tapers in a straight line
  double wall_K = 350;
  double friction = 1.0;  // times the smooth pipe law, for rough castings and bends
  double loss_K = 0;      // extra loss coefficient spread along the pipe
  double heat = 1.0;      // times the Reynolds analogy value
};

// A collector is a volume whose pipes point down its outlet, so the gas does not stop in it. Momentum across it gives
//   p A + J cos = p_out A + rho_out u_out^2 A, with J the momentum flux that came in,
// which for one pipe is the Borda-Carnot loss of a sudden widening, (1 - a)^2 velocity heads (Idelchik, ch. 4). To the
// outlet pipe that looks like a reservoir at p + ram. No more than the dynamic pressure that came in can be regained.
inline double collector_ram(const Volume& v, double outlet_area_m2, double thrust_out_Pa, double cos_angle) {
  return std::clamp(v.push * cos_angle / outlet_area_m2 - 0.5 * thrust_out_Pa, 0.0, v.head);
}

// Discharge coefficient of a pipe entry that loses K velocity heads: the drop from rest is (1 + K) heads, so the
// flow is 1 / sqrt(1 + K) of the ideal.
inline double entry_cd(double K) { return 1 / std::sqrt(1 + K); }

class PipeNet {
 public:
  // null: closed. area_eff holds for both directions; cd_in is a discharge coefficient for flow that enters the
  // pipe here, see entry_cd. mdot outward, kg/s
  struct Got { double dm = 0, dmf = 0, dmb = 0, dH = 0, out = 0, jet = 0, push = 0; };  // for the reservoir, this step
  struct End { Reservoir* res = nullptr; double area_eff = 0; double last_s = 0; double mdot = 0; double cd_in = 1; double ram = 0; double thrust = 0; double slope = 0; Got got = {}; };  // ram: Pa above the reservoir, see collector_ram; thrust: rho u^2 inward, Pa
  struct Pipe { int first = 0, n = 0; double dx = 0; End end[2]; double wall_K = 300, heat_W = 0; PipeSpec spec; };
  std::vector<Pipe> pipes;

  explicit PipeNet(const GasModel& g) : gas_(g) {}
  void set_gas(const GasModel& g) { gas_ = g; }
  int add(const PipeSpec& s, double target_dx, int min_cells = 3);
  void fill(int pipe, double p_Pa, double T_K, double yf, double yb, double u = 0);
  void set_cell(int pipe, int i, double p_Pa, double T_K, double yf, double yb, double u);
  void finish();  // call after the last add and before the first step

  // Largest stable step at the given Courant number, from the state after the last step.
  double max_dt(double cfl = 0.85) const { return cfl / speed_; }
  // With a team two threads share the pipes. Pipes meet only in reservoirs, which are filled afterwards in a fixed
  // order, and the shares are the same without a team, so the answer is the same to the last bit.
  void step(double dt, Team* team = nullptr);

  double mass() const;
  double energy() const;
  double density(int pipe, int i) const { return rho_[idx(pipe, i)]; }
  double velocity(int pipe, int i) const { return u_[idx(pipe, i)]; }
  double pressure(int pipe, int i) const { return p_[idx(pipe, i)]; }
  double temperature(int pipe, int i) const { return T_[idx(pipe, i)]; }
  double y_burned(int pipe, int i) const { return yb_[idx(pipe, i)]; }
  double y_fuel(int pipe, int i) const { return yf_[idx(pipe, i)]; }
  double area(int pipe, double face) const;  // face counts from 0 to n
  int cells() const { return total_; }
  // Adds fuel to one cell: mass and the energy it brings (liquid fuel brings less than vapour).
  void set_wall(int pipe, double wall_K);
  void inject(int pipe, int cell, double kg, double energy_J, double burned_kg = 0);
  int cell_index(int pipe, int i) const { return pipes[size_t(pipe)].first + i; }

 private:
  size_t idx(int pipe, int i) const { return size_t(pipes[size_t(pipe)].first + i); }
  double primitives(int lo, int hi);            // cells lo to hi - 1; returns the largest (|u| + c) / dx
  double step_pipes(size_t a, size_t b, double dt);  // pipes a to b - 1
  void end_flux(Pipe& p, int side, double dt);
  void face_state(int cell, int side, double& r, double& u, double& p, double& yf, double& yb) const;
  GasModel gas_;
  int total_ = 0;
  double speed_ = 1;
  struct alignas(64) Share { size_t first, last; double speed; };
  std::vector<Share> share_;                       // pipes first to last - 1 are stepped together
  using Vec = std::vector<double>;
  Vec rho_, mom_, E_, rf_, rb_;                    // conserved, per volume
  Vec u_, p_, T_, yf_, yb_, R_, g_, c_, e_, cv_, ef_, eb_;  // primitive; ef and eb: energy of fuel and burned gas less that of air
  Vec Af_, iV_, dx_, iD_, fric_, floss_, heatk_, Tw_, dA_;   // geometry. Af_[i] is the left face of cell i
  Vec l_[5], r_[5];                                // states at the left and right face of each cell
  Vec F_[5];                                       // flux through the left face of cell i, per area
  Vec qw_;                                         // heat from the wall in the last step, W
};
}  // namespace rl
