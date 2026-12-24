// Detailed chemistry: reads a Cantera YAML mechanism, computes rates, integrates a constant-volume reactor.
#pragma once
#include <string>
#include <vector>
#include "thermo.hpp"

namespace rl {
struct Arrhenius { double A = 0, b = 0, Ea_R = 0; };  // SI: mol, m3, s, K
struct Reaction {
  enum Type { Elementary, ThreeBody, Falloff } type = Elementary;
  std::vector<int> reac, prod;  // one entry per molecule
  Arrhenius k, low;             // k is the high pressure limit for falloff
  bool troe = false, reversible = false;
  double troe_A = 0, troe_T3 = 0, troe_T1 = 0, troe_T2 = 0;
  bool has_T2 = false;
  std::vector<std::pair<int, double>> eff;  // third-body efficiency minus one
};
class Mechanism {
 public:
  struct Sp { std::string name; double W = 0, T_mid = 0; double lo[7], hi[7]; int atoms[kElements] = {}; };
  std::vector<Sp> species;
  std::vector<Reaction> reactions;
  static Mechanism load(const std::string& yaml_path);  // throws std::runtime_error
  int index(const std::string& name) const;             // -1 when absent
  size_t size() const { return species.size(); }

  struct Work { std::vector<double> cp_R, h_RT, g_RT, kf, kr, q; };
  // wdot[mol/m3/s] from c[mol/m3]. With J (n x n, row major, d wdot_i / d c_j) also fills the Jacobian.
  void rates(double T, const double* c, double* wdot, double* J, Work& w) const;
  void thermo(double T, Work& w) const;
};

struct IgnitionResult {
  double delay_s = 0;       // time of the fastest temperature rise
  double T_K = 0, p_Pa = 0; // state at the end of the integration
  int steps = 0, factorisations = 0;
  bool ignited = false;
  double atom_error = 0;
};
// Constant-volume adiabatic reactor. n is any amount of gas, named by the species in thermo.hpp.
// Runs to t_after seconds past the ignition peak, or gives up at t_max.
IgnitionResult ignite(const Mechanism& m, const Moles& n, double T0_K, double p0_Pa, double t_max_s = 100, double t_after_s = 0, double rtol = 1e-6);

// Extended Zeldovich NO. Radicals are equilibrium values; N is quasi-steady.
struct NoRates { double k1f, k1r, k2f, k2r, k3f, k3r; };  // m3/mol/s
NoRates zeldovich_rates(double T_K);
// d[NO]/dt in mol/m3/s from concentrations in mol/m3
double zeldovich_dNO(const NoRates& k, double cO, double cO2, double cOH, double cH, double cN2, double cNO);
}  // namespace rl
