// The engine as solid bodies in millimetres, for the rendered view. Sizes follow the model. Everything that moves takes its
// place from the solver's own kinematics. World axes: x to the right seen from the front, y up, z towards the front; the
// crankshaft or eccentric shaft is the z axis, and turns clockwise seen from the front.
#pragma once
#include <memory>
#include <string>
#include "section.hpp"
#include "solid.hpp"

namespace rl {
enum class Mat : uint8_t { Iron, Aluminium, Steel, Piston, Header, Paint, Rubber, Count };
struct Body {
  std::string name, with;                        // `with`: bodies with the same word here are one piece, bolted or pressed together
  int tree = 0;                                  // the part of the model tree it belongs to
  Mat mat = Mat::Iron;
  Solid solid;
  enum Motion { Still, Crank, Piston, Rod, Valve, Cam, Rotor } motion = Still;
  int unit = 0;                                  // cylinder or rotor
  int side = 0;                                  // valves: 0 intake, 1 exhaust
  Frame3 rest;                                   // moving bodies: where their own axes sit
  int cut = -1;                                  // the plane that opens it, or none
  bool away = false;                             // left out of the cut view, because it stands in front of it
  V3 apart;                                      // mm it moves when fully exploded
};
class Block {
 public:
  explicit Block(std::shared_ptr<const SectionShape> shape);
  std::vector<Body> body;
  struct Plane { V3 n; double d; };              // what lies beyond is taken away
  std::vector<Plane> plane;
  Frame3 place(const Body& b, double engine_deg, double explode = 0) const;
  const EngineSpec& spec() const { return shape_->spec; }
  const SectionShape& shape() const { return *shape_; }
  size_t triangles() const { size_t n = 0; for (auto& b : body) n += b.solid.tri.size(); return n; }
  static bool runs_in(const Body& a, const Body& b);  // one of them moves inside a bore of the other that is not drawn, as a valve in its guide
  bool faces_left() const { return shape_->spec.rotary(); }  // where the ports are

  // For tests and the log
  double spacing_mm = 0, deck_mm = 0;            // of cylinders, or of rotors; crank to deck
  std::vector<double> header_mm, runner_mm;      // centrelines, port to collector and port to plenum
 private:
  void piston_engine();
  void rotary_engine();
  std::shared_ptr<const SectionShape> shape_;
  std::shared_ptr<Openings> valves_;
  double phase_deg_ = 0;                         // of the crank when the engine angle is 0
  std::vector<Frame3> unit_;                     // of every cylinder: a across, b up the bore, c along the engine, origin at the deck
};
// Pipes from ports to one collector, all of the length asked for.
struct Fan { std::vector<std::vector<V3>> pipe; V3 at, dir, across, up; double gap = 0, stagger = 0, clearance = -1; };
struct FanTask {                                 // bulge: which way the shorter routes go round, if not straight out of the port
  std::vector<V3> port; V3 out, bulge; std::vector<V3> way; double d = 40, length = 600, first = 30, far = 500; bool middle = false; };
bool solve_fan(const FanTask& t, Fan& f);
void add_collector(Solid& s, const Fan& f, double d, double pipe_d, double stub);
std::pair<V3, V3> add_join(Solid& s, const std::vector<std::pair<V3, V3>>& from, double d, double pipe_d);  // pipes from collectors to one place; returns it and the way on
void add_turbo(std::vector<Body>& out, V3 at, V3 dir, double wheel_mm, double turbine_cm2, V3 apart);
Solid hex(const Frame3& f, double across, double height);
Solid flywheel(double radius, double journal, double z);          // its front face at z
std::vector<Xy> pulley_profile(double radius, double z);
}  // namespace rl
