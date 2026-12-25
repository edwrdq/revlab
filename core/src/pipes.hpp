// One-dimensional compressible flow in a network of pipes: MUSCL-Hancock with HLLC, varying area, wall friction,
// wall heat and carried composition. Pipe ends meet reservoirs (cylinders, volumes, the outside air) through
// orifices; every flux that leaves a pipe enters its reservoir, so the network conserves mass and energy exactly.
#pragma once
#include <algorithm>
#include <vector>
#include "gas.hpp"

namespace rl {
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

// The cells of all pipes one after another, in double precision for Solve and in single for the live engine, where eight
// fit in one instruction instead of four. Pipe ends are always solved in double.
template <class Real> struct Cells {
  using Vec = std::vector<Real>;
  Vec rho, mom, E, rf, rb;                          // conserved, per volume
  Vec u, p, T, yf, yb, R, g, c, e, cv, ef, eb;      // primitive; ef and eb: energy of fuel and burned gas less that of air
  Vec Af, iV, V, dx, iD, fric, floss, heatk, Tw, dA;  // geometry. Af[i] is the left face of cell i
  Vec l[5], r[5];                                   // states at the left and right face of each cell
  Vec F[5];                                         // flux through the left face of cell i, per area
  Vec uo, y1, y2;                                   // live engine only: last speed, and its fast changes for the wall loss
  Vec qw;                                           // heat from the wall in the last step, W/m3
  void resize(size_t n);
  Real primitives(const GasModel& gas, int lo, int hi);  // cells lo to hi - 1; returns the largest (|u| + c) / dx
  void faces(int lo, int hi, Real dt);                   // second-order states at the faces, half a step on
  void fluxes(const GasModel& gas, int lo, int hi);
  void update(int lo, int hi, Real dt);
  double wall_heat(int lo, int hi) const;                // W
};

class PipeNet {
 public:
  // null: closed. area_eff holds for both directions; cd_in is a discharge coefficient for flow that enters the
  // pipe here, see entry_cd. mdot outward, kg/s; vdot the same as volume at the face, m3/s
  struct Got { double dm = 0, dmf = 0, dmb = 0, dH = 0, out = 0, jet = 0, push = 0; };  // for the reservoir, this step
  struct End {
    Reservoir* res = nullptr; double area_eff = 0; double last_s = 0; double mdot = 0; double cd_in = 1;
    double ram = 0;       // Pa above the reservoir, see collector_ram
    double thrust = 0;    // rho u^2 inward, Pa
    double slope = 0, vdot = 0;
    double mouth_m = 0;   // above 0: opens into the open air with this radius, which answers with sound radiation
    double zp = 0, zu = 0, za = 0, zb = 0, z_dt = 0; bool z_new = false;  // that answer: outside pressure = reservoir + za u + zb, u outward
    bool own = false;     // no other share touches this reservoir: step_share hands over the gas itself
    Got got = {};
  };
  struct alignas(128) Pipe { int first = 0, n = 0; double dx = 0; End end[2]; double wall_K = 300, heat_W = 0; PipeSpec spec; };
  std::vector<Pipe> pipes;

  explicit PipeNet(const GasModel& g, bool single = false) : gas_(g), single_(single) {}
  void set_gas(const GasModel& g) { gas_ = g; }
  int add(const PipeSpec& s, double target_dx, int min_cells = 3);
  void fill(int pipe, double p_Pa, double T_K, double yf, double yb, double u = 0);
  void set_cell(int pipe, int i, double p_Pa, double T_K, double yf, double yb, double u);
  // Call after the last add and before the first step. Pipes meet only in reservoirs, so shares of them can be stepped
  // at the same time. cuts: the first pipe of each share after the first one.
  void finish(std::vector<size_t> cuts = {});
  // Leaves a page of memory unused before the next pipe. Between the pipes of two threads: a processor reads ahead up to the
  // end of a page, so without this one thread keeps taking the first cells of the other away from it, in every array.
  void part() { total_ += kGap; gaps_++; }

  // Largest stable step at the given Courant number, from the state after the last step.
  double max_dt(double cfl = 0.85) const { return cfl / speed_; }
  void step(double dt);  // all shares, one after another, then gather
  int shares() const { return int(share_.size()); }
  void step_share(int k, double dt);  // may run beside other shares
  void gather();                      // hands the gas over to the reservoirs the shares have in common, in a fixed order

  double mass() const;
  double energy() const;
  double density(int pipe, int i) const { return get(d_.rho, f_.rho, idx(pipe, i)); }
  double velocity(int pipe, int i) const { return get(d_.u, f_.u, idx(pipe, i)); }
  double pressure(int pipe, int i) const { return get(d_.p, f_.p, idx(pipe, i)); }
  double temperature(int pipe, int i) const { return get(d_.T, f_.T, idx(pipe, i)); }
  double y_burned(int pipe, int i) const { return get(d_.yb, f_.yb, idx(pipe, i)); }
  double y_fuel(int pipe, int i) const { return get(d_.yf, f_.yf, idx(pipe, i)); }
  double area(int pipe, double face) const;  // face counts from 0 to n
  int cells() const { return total_ - gaps_ * kGap; }
  void set_wall(int pipe, double wall_K);
  // Adds fuel to one cell: mass and the energy it brings (liquid fuel brings less than vapour).
  void inject(int pipe, int cell, double kg, double energy_J, double burned_kg = 0);
  // Takes over the gas of a network with the same pipes on another grid, keeping mass, momentum and energy.
  void take_state(const PipeNet& from);

 private:
  double get(const std::vector<double>& d, const std::vector<float>& f, size_t i) const { return single_ ? double(f[i]) : d[i]; }
  template <class F> auto with(F&& f) { if (single_) f(f_); else f(d_); }
  template <class F> auto with(F&& f) const { if (single_) f(f_); else f(d_); }
  size_t idx(int pipe, int i) const { return size_t(pipes[size_t(pipe)].first + i); }
  struct EndRef { int pipe, side; };
  std::vector<EndRef> common_;  // ends at reservoirs that more than one share touches
  struct alignas(64) Share { size_t first, last; double speed; std::vector<EndRef> shut, open, part, in; };  // the lists are scratch
  template <class Real> void step_cells(Cells<Real>& c, Share& q, double dt);
  template <class Real> void ghosts(Cells<Real>& c, size_t first, size_t last);
  template <class Real> void ends(Cells<Real>& c, Share& q, double dt);
  GasModel gas_;
  bool single_;
  static constexpr int kGap = 1024;  // of 4 bytes each at least
  int total_ = 0, gaps_ = 0;
  double speed_ = 1;
  std::vector<Share> share_;
  Cells<double> d_;
  Cells<float> f_;
};
}  // namespace rl
