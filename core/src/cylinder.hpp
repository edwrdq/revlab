// One cylinder: crank geometry, pent-roof chamber, and the two-zone gas model.
// Crank angle of a cylinder: 0 is top centre between exhaust and intake, 2 pi is firing top centre, 4 pi the cycle.
#pragma once
#include <memory>
#include <vector>
#include "gas.hpp"
#include "tables.hpp"

namespace rl {
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kDeg = kPi / 180;

struct CrankGeometry {
  double bore_m = 0.086, stroke_m = 0.086, rod_m = 0.139, pin_offset_m = 0, compression = 11, valve_angle_rad = 50 * kDeg;
  // Gas pressed into the gaps around the piston top and rings, part of the clearance volume. 1.2e-3 bore^3 is 0.76 cm3
  // at 86 mm, 1.5% of the clearance volume at 11:1; measured engines have 1 to 2% and trap 5 to 9% of the charge there at
  // peak pressure (M. Namazian and J. B. Heywood, SAE 820088; Heywood ch. 8.3). Estimate, the same rule for every engine.
  double crevice_ratio = 1.2e-3;
  double crevice() const { return crevice_ratio * bore_m * bore_m * bore_m; }
  double area() const { return kPi / 4 * bore_m * bore_m; }
  double displacement() const { return area() * stroke_m; }
  double clearance() const { return displacement() / (compression - 1); }
  double drop(double th) const;       // piston travel below its highest point
  double drop_rate(double th) const;  // d drop / d theta
  double drop_accel(double th) const; // second derivative
  double volume(double th) const { return clearance() + area() * drop(th); }     // all of it
  double chamber(double th) const { return volume(th) - crevice(); }                // without the crevices
  double mean_piston_speed(double rpm) const { return 2 * stroke_m * rpm / 60; }
};

// Areas of a flame ball growing from a central plug, cut by the pent roof, the piston and the bore.
// Tabulated once per engine over q = (flame volume / chamber volume)^(1/3) and piston travel.
class Chamber {
 public:
  explicit Chamber(const CrankGeometry& g);
  struct Areas { double flame, head, piston, liner; };  // m2: flame front, then walls behind it
  Areas at(double q, double drop_m) const;
  double head_area() const { return head_; }
  double piston_area() const { return piston_; }
  double liner_area(double drop_m) const { return kPi * bore_ * (liner0_ + drop_m); }
  double roof_height() const { return roof_; }
  double dome_height() const { return dome_; }
  double gap() const { return gap_; }
 private:
  static constexpr int kQ = 41, kS = 28;
  double bore_, stroke_, roof_, dome_, gap_, head_ = 0, piston_ = 0, liner0_ = 0;
  std::vector<float> t_;
};

// The six numbers that may be calibrated, one set for every engine. See docs/CALIBRATION.md.
struct Calibration {
  double turbulence_intensity = 0.9;
  double turbulence_decay = 1.0;
  double wall_heat = 1.5;
  double friction_A_Pa = 0.2e5;
  double friction_C_Pa_s_m = 0.094e5;
  double valve_discharge = 0.96;

  // Friction, S. K. Chen and P. F. Flynn, SAE 650733: FMEP = A + B p_max + C Sp + D Sp^2. Pumping is not in it.
  // B and D are fixed at commonly used values (https://x-engineer.org/mechanical-efficiency-friction-mean-effective-pressure-fmep/).
  static constexpr double friction_B = 0.005, friction_D_Pa_s2_m2 = 0.0009e5;
  double fmep_Pa(double p_max_Pa, double Sp) const { return friction_A_Pa + friction_B * p_max_Pa + friction_C_Pa_s_m * Sp + friction_D_Pa_s2_m2 * Sp * Sp; }
};

struct Walls { double head_K = 450, piston_K = 500, liner_K = 400; };

struct Inflow {
  double open = -1;  // part of the step with a valve open; -1: all or nothing, as `closed` says  // what the valves move during one step; positive into the cylinder
  double m[kLumps] = {};
  double H = 0;         // J, total enthalpy
  double jet_J = 0;     // kinetic energy carried in by the intake jet
  double m_out = 0;     // kg leaving, for the turbulence that leaves with it
};

class Cylinder {
 public:
  Cylinder(const CrankGeometry& g, std::shared_ptr<const Chamber> ch, std::shared_ptr<const Tables> t);
  void set_gas(std::shared_ptr<const GasModel> gas);
  void fill(double theta, double T_K, double p_Pa, double phi, double residual, double mean_speed, double u_prime);

  // Moves the crank from th0 to th1 in dt seconds. closed: both valves shut.
  // spark_rad is the angle of ignition, or NaN for none this cycle.
  void step(double th0, double th1, double dt, bool closed, const Inflow& in, double spark_rad, const Calibration& cal, const Walls& w, double rpm);

  // ---- state ----
  double m[kLumps] = {};          // kg in the chamber. While burning only the proportions of the fresh side count
  double mcr[kLumps] = {};        // kg in the crevices, at the temperature of the metal around them
  double p = 1e5, T = 300, U = 0; // pressure, mean temperature, internal energy
  double V = 0;
  bool two_zone = false;
  // For the live engine, whose steps are fixed and short: the flame grows in the rest of the step the spark falls in, and
  // searches stop at an error of 1e-8 or so. Solve keeps the scheme it was calibrated with.
  bool live = false;
  double burn_factor = 1;  // this burn's turbulence over the mean one's
  bool burning() const { return two_zone && m_b < M_; }  // some of the charge is still unburned
  double m_b = 0, m_e = 0, T_u = 0, T_b = 0, h_u = 0, H_b = 0, V_b = 0;
  double K = 0, k = 0;            // J, mean flow and turbulence energy
  double nNO = 0;                 // mol
  double knock_integral = 0, knock_unburned = -1, knock_theta = 0;  // unburned fraction when the integral reached one
  double phi_cyl = 1, residual = 0;
  double spark_used = 0;
  double octane = 100;            // of the fuel: scales the ignition delay by (ON/100)^3.402

  // ---- per cycle records, cleared by begin_cycle ----
  struct Cycle {
    double work_J = 0, heat_J = 0, fuel_kg = 0, p_max = 0, th_pmax = 0, th_10 = 0, th_50 = 0, th_90 = 0, T_u_max = 0, T_b_max = 0;
    double heat_head = 0, heat_piston = 0, heat_liner = 0, knock = -1, unburned = 0, u_prime_spark = 0;
  } cyc;
  void begin_cycle() { cyc = Cycle(); }

  double chamber_mass() const { return two_zone ? M_ : m[0] + m[1] + m[2]; }
  double crevice_mass() const { return mcr[0] + mcr[1] + mcr[2]; }
  double mass() const { return chamber_mass() + crevice_mass(); }
  double energy() const;           // J, chamber and crevices
  double u_prime() const { const double M = chamber_mass(); return M > 0 && k > 0 ? std::sqrt(2 * k / (3 * M)) : 0; }
  double burned_fraction() const { return two_zone ? (m_b + burned_cr_) / mass() : 0; }
  bool fuel_burnable() const;
  const GasModel& gas() const { return *gas_; }
  const CrankGeometry& geometry() const { return g_; }
  const Chamber& chamber() const { return *ch_; }
  GasModel::Mix fresh_mix() const { const double M = m[0] + m[1] + m[2]; return gas_->mix(m[kFuel] / M, m[kBurned] / M); }

 private:
  double crevice_flow(const Walls& w);      // moves gas so the crevices are at chamber pressure; returns heat to the wall, J
  double M_ = 0;                            // kg in the chamber while burning
  double T_cr_ = 430, burned_cr_ = 0;       // K, and kg of burned gas in the crevices
  void burned_lumps(double y[kLumps]) const;
  void ignite_now();
  void merge();
  void step_single(double th0, double th1, double dt, bool closed, const Inflow& in, const Calibration& c, const Walls& w, double rpm);
  void step_burning(double th0, double th1, double dt, double open, const Calibration& c, const Walls& w, double rpm);
  double woschni(double Tm, double rpm, double open, const Calibration& c) const;  // open: part of the step with a valve open
  void turbulence(double dt, double rho_ratio, double jet_J, double m_out, const Calibration& c);
  CrankGeometry g_;
  std::shared_ptr<const Chamber> ch_;
  std::shared_ptr<const Tables> tab_;
  double bore_factor_;
  std::shared_ptr<const GasModel> gas_;
  GasModel::Mix mu_{};
  static constexpr double kRichStep = 0.05;
  BurnedTable::Slice burned_, burned_rich_;  // the second a little richer, for the oxygen held in NO
  IgnitionTable::Slice ign_;
  double slice_phi_ = -1, ign_phi_ = -1, ign_res_ = -1;
  double ref_T_ = 300, ref_p_ = 1e5, ref_V_ = 1; bool was_closed_ = false;
};

// Finds the spark angle that gives the most torque (gas work less the friction that grows with peak pressure), valves shut, without knock.
// Works on copies: the cylinder is not changed. A cycle counts as knocking when more than kTraceKnock of the
// charge is unburned as the knock integral reaches one.
inline constexpr double kTraceKnock = 0.05;
struct SparkResult { double best = 0, mbt = 0, work_J = 0; bool knock_limited = false; };
SparkResult best_spark(const Cylinder& at_ivc, double th_ivc, double th_evo, double rpm, const Calibration& c, const Walls& w, double step_rad = 1.0 * kDeg);
}  // namespace rl
