// The gas in one chamber, solved in two dimensions through one cycle. A section through the bore axis for a piston, with the
// depth of the slab at each place equal to the chord of the bore, so that volumes and areas are the real ones; a section across
// the rotor for a rotary, whose depth is constant.
// Compressible flow on a mesh that moves with the metal: finite volumes, HLLC fluxes with a low speed correction, second order,
// two-stage time steps. What Solve knows better it gives: port states, heat transfer coefficient, turbulence, flame speed.
#pragma once
#include <atomic>
#include <memory>
#include <vector>
#include "engine.hpp"
#include "rotor.hpp"

namespace rl {
// Where the corners of the cells are. i along the bore's diameter, or along the slot from the leading apex to the trailing one;
// j from the moving wall (piston, rotor) to the fixed one (head, housing).
class SectionMesh {
 public:
  virtual ~SectionMesh() = default;
  virtual void nodes(double deg, int nx, int ny, double* x, double* y) const = 0;  // (nx + 1)(ny + 1) each, metres
  virtual bool slab() const = 0;                    // depth differs from place to place
  virtual double depth(double x) const = 0;         // m
  virtual double volume(double deg) const = 0;      // m3 the mesh should have
  double cycle_deg = 720, fire_deg = 360;
};
class PistonMesh final : public SectionMesh {
 public:
  explicit PistonMesh(const PistonChamber& c) : g_(c.geometry()), roof_(c.shape().roof_height()), dome_(c.shape().dome_height()), gap_(c.shape().gap() - c.geometry().crevice() / c.geometry().area()) {}
  void nodes(double deg, int nx, int ny, double* x, double* y) const override;
  bool slab() const override { return true; }
  double depth(double x) const override { const double R = g_.bore_m / 2; return 2 * std::sqrt(std::max(R * R - x * x, 0.0)); }
  double volume(double deg) const override { return g_.chamber(deg * kDeg); }
  double roof(double x) const { return roof_ * (1 - std::fabs(x) / (g_.bore_m / 2)); }                     // y of the head, 0 at its lower edge
  double crown(double x, double deg) const { return dome_ * (1 - std::fabs(x) / (g_.bore_m / 2)) - gap_ - g_.drop(deg * kDeg); }
  const CrankGeometry& geometry() const { return g_; }
 private:
  CrankGeometry g_;
  double roof_, dome_, gap_;
};
class RotorMesh final : public SectionMesh {
 public:
  explicit RotorMesh(const RotorGeometry& g);
  void nodes(double deg, int nx, int ny, double* x, double* y) const override;
  bool slab() const override { return false; }
  double depth(double) const override { return g_.b_m; }
  double volume(double deg) const override { return g_.volume(deg * kDeg - 3 * kPi) - g_.crevice(); }
  const RotorGeometry& geometry() const { return g_; }
  static constexpr double kEnd = 2.0 * kDeg;       // the mesh stops this far from the apexes, where the slot has no height
 private:
  RotorGeometry g_;
  double extra_ = 0;                               // m the flank is lowered so that the volume left out at the ends and in the gaps comes out right
  static constexpr int kPsi = 361;
  std::vector<float> house_;                       // m from the rotor's centre, by place and by half degree of the shaft
  std::vector<double> flank_;
};

struct GasFrame {  // cell values, row by row from the moving wall
  double deg = 0;
  int nx = 0, ny = 0;
  std::vector<float> T, p, u, v, burned;           // K, Pa, m/s, share of burned gas from this cycle's flame
};
struct GasField {
  std::shared_ptr<const SectionMesh> mesh;
  std::vector<GasFrame> frame;                     // evenly spaced over the cycle, frame k at k * cycle / count
  struct Mean { double deg, p, T, m, burned; };
  std::vector<Mean> mean;                          // every half degree
  // cycle means at the walls, for the metal: heat transfer coefficient, and gas temperature weighted with it
  static constexpr int kAround = 120;
  std::vector<double> h_low, T_low, h_top, T_top;  // by column; moving wall and fixed wall. A rotor's housing: by direction from its middle, in kAround parts, for one chamber of the three
  std::vector<double> h_side, T_side;              // piston: by height below the head, evenly over the stroke
  double mass_error = 0;                           // relative: mass now against what the ports have brought
  long steps = 0; double seconds = 0;
  Mean at(double deg) const;
};
struct GasOptions {
  int nx = 48, ny = 24;                            // rows double when the chamber is tall
  int threads = 4, frames = 180;
  bool flows = true;                               // ports, seals and gaps. Off: closed from the start
  bool burn = true, walls = true, mix = true;      // flame; heat and friction; turbulence
  double from_deg = -1, turn_deg = -1;             // default: from the opening of the exhaust, a cycle and a quarter
  std::atomic<bool>* stop = nullptr;
  std::atomic<double>* done = nullptr;             // 0 to 1
  void (*on_thread)() = nullptr;                   // called first by every thread
};
GasOptions field_mesh(const EngineSpec& s, double rpm);  // as fine as a minute on 4 threads allows
struct FieldPorts {                                // where ports lie, in the frame of the housing or the head
  std::vector<std::vector<Point>> side_in; std::vector<Point> side_ex;  // rotary, holes in the side plates
  double round_in = NAN, round_in_half = 0, round_ex = NAN, round_ex_half = 0;  // rotary, holes in the housing: place and half width, rad
};
GasField solve_gas(const EngineSpec& s, const Tables& tab, const WorkingChamber& ch, const Engine::Trace& t, double leak_m2, const GasOptions& o);
FieldPorts rotor_field_ports(const EngineSpec& s, const RotorGeometry& g);

// For the test of the moving mesh: a uniform flow with the outside all round, turned through `turn` degrees. Returns the
// largest relative change of any quantity.
double uniform_flow_error(const SectionMesh& m, int nx, int ny, double from_deg, double turn_deg, double rpm, double u, double v, int threads);
}  // namespace rl
