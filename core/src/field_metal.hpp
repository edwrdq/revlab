// Temperature and stress in the metal round one chamber, from its solved gas field: steady heat conduction with the mean of a
// cycle, then linear elasticity through the cycle. Every load is a sum of unit loads solved once per part, so a frame costs
// only additions.
#pragma once
#include <string>
#include "fem.hpp"
#include "field_gas.hpp"

namespace rl {
struct MetalPart {
  struct Pose { double x = 0, y = 0, turn = 0; };     // where its own origin is and how far it has turned, rad
  std::string name;                                    // piston, liner, head, rod, crank; housing, rotor, shaft
  Fe fe;                                               // in its own frame. A round part is the half with x > 0
  std::vector<double> T;                               // K at the nodes. Rod, crank and shaft: one temperature
  std::vector<Pose> pose;                              // by frame of the gas field
  std::vector<std::vector<float>> mises;               // Pa, by frame, then element
  double peak() const;                                 // Pa, largest of all
  double hottest() const, coolest() const;             // K
};
struct MetalField {
  std::vector<MetalPart> part;
  const MetalPart* find(const std::string& n) const { for (auto& p : part) if (p.name == n) return &p; return nullptr; }
  double crown_K = 0, liner_K = 0;                     // hottest place of the piston's or rotor's top; of the liner or housing
  double heat_in_W = 0, heat_out_W = 0;                // of the heated parts together: from the gas, to coolant and oil
  double seconds = 0;
};
MetalField metal_shapes(const WorkingChamber& ch, const SectionMesh& mesh, int frames);  // the parts and their motion alone, nothing solved
MetalField solve_metal(const EngineSpec& s, const WorkingChamber& ch, const GasField& gas, double rpm);

namespace metal {                                      // the pieces, for tests
struct Rod { double L, r_small, R_small, r_big, R_big, w_small, w_big, t_shank, t_small, t_big; };
Rod rod_size(double bore_m, double rod_m);
Fe rod(const Rod& r);
// Pressure of a pin that pushes a hole (or a shaft's round) in the direction d, spread as a half cosine, resultant 1 N
std::vector<double> pin_pressure(const Fe& f, const std::vector<int>& edges, Point centre, bool hole, double d);
std::vector<int> ring_edges(const Fe& f, Point centre, double radius);
}  // namespace metal
}  // namespace rl
