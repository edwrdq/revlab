// The picture in the middle of the window: a section through every cylinder or rotor, coloured by the chosen result in nine
// flat bands. It shows solved fields where there are some, and else the zones of the thermodynamic model, one value each.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "raster.hpp"
#include "solve_job.hpp"

namespace rl {
class SectionShape {                             // the metal of one engine, ready to be placed at any angle
 public:
  explicit SectionShape(const EngineSpec& s);
  EngineSpec spec;
  std::shared_ptr<const WorkingChamber> chamber;
  std::shared_ptr<const SectionMesh> mesh;
  int nx = 48, ny = 24;                          // cells of the gas, as Solve takes them
  MetalField metal;                              // a pose for every degree
  std::vector<double> fire_deg;                  // of every chamber
  struct Place { int row = 0, col = 0; bool flip = false; };
  std::vector<Place> place;                      // of every cylinder or rotor
  int rows = 1, cols = 1;
  float half = 0, top = 0, bottom = 0;           // m, room that one of them takes
  double local_deg(int chamber, double engine_deg) const;
  int units() const { return spec.pipes_in(); }  // cylinders or rotors
};
enum class Plot { Temperature, Pressure, Velocity, Stress, Solid };
struct SectionScene {
  std::shared_ptr<const SectionShape> shape;
  std::shared_ptr<const Field> field;            // of the engine as it is now, or none
  int field_of = 0;                              // its chamber
  double field_rpm = 0;
  std::shared_ptr<const ZoneCycle> zones;        // or none
  bool zones_solved = false;
  Plot plot = Plot::Temperature;
  bool mesh = true;
  int show = 0;                                  // 0 all, else one of them
  double deg = 0;                                // of the engine
};
struct SectionNotes {
  std::string name, unit, foot;
  double level[10] = {}; bool has_scale = false;
  double min = 0, max = 0; bool has_range = false;
  struct Label { std::string text; float x, y; };
  std::vector<Label> label;
};
void draw_section(Frame& f, const SectionScene& s, SectionNotes& n);
}  // namespace rl
