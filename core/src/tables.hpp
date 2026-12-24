// Chemistry solved ahead of time: ignition delay and burned gas state, stored as compact binary tables.
#pragma once
#include <array>
#include <string>
#include <vector>
#include <cstdint>
#include "kinetics.hpp"

namespace rl {
struct Axis {
  double x0 = 0, dx = 1; int n = 0;
  double at(int i) const { return x0 + dx * i; }
};

// Exhaust gas of phi as it freezes: equilibrium at 1700 K and 5 bar, per kg. Without nitrogen oxides, and without
// radicals: they recombine within microseconds, long before this gas meets a fresh charge.
Moles burned_frozen(double phi);
// Fresh charge at phi mixed with a mass fraction of burned gas of the same phi, per kg.
Moles charge_moles(double phi, double residual);

// ln(delay / s) over 1000/T, ln p, phi and residual mass fraction. Cubic in every direction.
class IgnitionTable {
 public:
  Axis invT{0.8, 0.036, 26}, lnp, phi{0.5, 0.1, 13}, res{0.0, 0.1, 6};
  std::vector<float> v;
  IgnitionTable();
  double T_max() const { return 1000 / invT.x0; }
  double T_min() const { return 1000 / invT.at(invT.n - 1); }
  size_t size() const { return size_t(invT.n) * size_t(lnp.n) * size_t(phi.n) * size_t(res.n); }
  double solve_node(const Mechanism& m, size_t i) const;  // direct integration at one grid point
  void node(size_t i, double& T, double& p, double& ph, double& f) const;
  void build(const Mechanism& m, int threads);
  double delay_s(double T_K, double p_Pa, double ph, double residual) const;

  // The two gas state directions only, for one charge. Cheap enough for the live model.
  struct Slice {
    Axis invT, lnp; std::array<float, 260> v;  // no allocation: the sound thread makes one at every spark
    double ln_delay(double T_K, double p_Pa) const;  // continues in a straight line outside the table
  };
  Slice slice(double ph, double residual) const;
};

// Burned gas in equilibrium over T, ln p and phi. Below 1700 K the composition is frozen.
class BurnedTable {
 public:
  enum { U, R, XO, XO2, XOH, XH, XN2, kFields };  // J/kg, J/kg/K, then mol/kg
  Axis T{300, 25, 141}, lnp, phi{0.5, 0.05, 25};
  std::vector<float> v;
  BurnedTable();
  size_t size() const { return size_t(T.n) * size_t(lnp.n) * size_t(phi.n); }
  static void solve(double T_K, double p_Pa, double ph, double out[kFields]);
  void build(int threads);

  struct State { double u, R, du_dT, du_dp, dR_dT, dR_dp; };
  struct Slice {  // the table at one phi. Points into it and blends as it reads, so making one costs nothing
    Axis T, lnp; const float *a = nullptr, *b = nullptr; double w = 0;
    double phi = 1;
    State state(double T_K, double p_Pa) const;
    void radicals(double T_K, double p_Pa, double out[5]) const;  // O, O2, OH, H, N2 in mol/kg
  };
  void slice(double ph, Slice& out) const;
};

struct Tables {
  IgnitionTable ignition; BurnedTable burned;
  void save(const std::string& path) const;
  static Tables load(const std::string& path);  // throws std::runtime_error
};
}  // namespace rl
