// Ideal-gas species with NASA 7-coefficient properties, and chemical equilibrium.
#pragma once
#include <array>

namespace rl {
inline constexpr double kR = 8.314462618;      // J/mol/K
inline constexpr double kAtm_Pa = 101325.0;    // also the reference pressure of the entropy data
enum Species { IC8H18, O2, N2, CO2, H2O, CO, H2, OH, H, O, NO, N, AR, HO2, CH4, kSpecies };
enum Element { EC, EH, EO, EN, EAr, kElements };
using Moles = std::array<double, kSpecies>;  // mol, usually per kg of mixture

struct SpeciesData {
  const char* name;
  int atoms[kElements];
  double W_kg_mol;
  double T_mid;
  double lo[7], hi[7];
};
extern const SpeciesData kSpeciesData[kSpecies];

struct Nasa { double cp_R, h_RT, s_R; };  // s at 1 atm
Nasa nasa(int species, double T_K);

double mass_kg(const Moles& n);
double total_mol(const Moles& n);
std::array<double, kElements> element_mol(const Moles& n);
double enthalpy_J(const Moles& n, double T_K);         // includes the enthalpy of formation
double internal_energy_J(const Moles& n, double T_K);
double cp_J_K(const Moles& n, double T_K);
double entropy_J_K(const Moles& n, double T_K, double p_Pa);

// One kilogram of iso-octane and air (O2 + 3.76 N2) at equivalence ratio phi.
Moles fuel_air(double phi);
inline constexpr double kStoichFuelAir = 0.114232 / (12.5 * (0.031998 + 3.76 * 0.028014));

// Equilibrium by Gibbs energy minimisation (Gordon and McBride, NASA RP-1311, 1994).
// Atoms come from n. Species set in frozen keep their amount and take no part.
Moles equilibrium_TP(const Moles& n, double T_K, double p_Pa, unsigned frozen_mask = 0);
struct EqResult { double T_K, p_Pa; Moles n; };
EqResult equilibrium_HP(const Moles& n, double T0_K, double p_Pa);
EqResult equilibrium_UV(const Moles& n, double T0_K, double p0_Pa);

// Frozen isentropic volume change by V1/V2 = ratio. Returns T2, p2.
struct TP { double T_K, p_Pa; };
TP isentropic_compression(const Moles& n, double T1_K, double p1_Pa, double ratio);
}  // namespace rl
