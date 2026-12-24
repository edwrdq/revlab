// Solid bodies made of triangles: extruded outlines with holes, turned parts, pipes. Every body is closed and its faces look
// outward, so that a cut can be filled and a test can ask whether two bodies meet. Millimetres.
#pragma once
#include <array>
#include <cmath>
#include <functional>
#include <vector>

namespace rl {
struct V3 {
  double x = 0, y = 0, z = 0;
  V3 operator+(V3 b) const { return {x + b.x, y + b.y, z + b.z}; }
  V3 operator-(V3 b) const { return {x - b.x, y - b.y, z - b.z}; }
  V3 operator*(double k) const { return {x * k, y * k, z * k}; }
};
inline double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unit(V3 a) { const double l = length(a); return l > 0 ? a * (1 / l) : V3{0, 0, 1}; }

struct Frame3 {                                  // where a body sits: right-handed axes and an origin
  V3 o, a{1, 0, 0}, b{0, 1, 0}, c{0, 0, 1};
  V3 at(double x, double y, double z) const { return o + a * x + b * y + c * z; }
  V3 at(V3 p) const { return at(p.x, p.y, p.z); }
  V3 turn(V3 d) const { return a * d.x + b * d.y + c * d.z; }
  Frame3 then(const Frame3& inner) const { return {at(inner.o), turn(inner.a), turn(inner.b), turn(inner.c)}; }
  static Frame3 along(V3 o, V3 axis);            // c along `axis`
};
struct Xy { double x = 0, y = 0; };
using Loop = std::vector<Xy>;

struct Solid {
  std::vector<V3> p, n;                          // corners, and the normal used for shading
  std::vector<std::array<int, 3>> tri;
  std::vector<std::array<int, 2>> edge;          // sharp edges, to be drawn as lines
  void add(const Solid& s);
  void move(const Frame3& f);
  double volume() const;
  int open_edges() const;                        // edges without a partner running the other way; 0 for a closed body
};

// Outline in the frame's a-b plane, from z0 to z1 along c. Corners sharper than `crease` get an edge.
Solid prism(const Frame3& f, Loop outline, std::vector<Loop> holes, double z0, double z1, double crease_deg = 32);
// Turned about the frame's c axis: points (radius, height), going up along the outside. It is closed along the axis, or, if
// `ring`, from the last point back to the first.
Solid lathe(const Frame3& f, const std::vector<Xy>& profile, int sides, bool ring = false, double crease_deg = 32);
// A pipe of changing radius along a path, closed at its ends.
Solid tube(const std::vector<V3>& path, const std::function<double(double)>& radius, int sides);  // radius of the share of the length, 0 to 1
Solid oval_tube(const std::vector<V3>& path, const std::function<std::pair<double, double>(double)>& radii, int sides);  // across the bends, and along their axis
// Skin over sections with equally many points each, closed at both ends.
Solid loft(const std::vector<std::vector<V3>>& ring, double crease_deg = 32);

// Shading normals and sharp edges for a body given only as corners and triangles.
Solid shaded(const Solid& raw, double crease_deg = 32);
// Skin over rows of equally many points, each row running round the c axis, from one end of the body to the other. A row whose
// points all coincide closes an end.
Solid revolve(const std::vector<std::vector<V3>>& row, double crease_deg = 32);

// Straight pieces joined by arcs. Bends have the radius `bend`, or less where a piece is too short for it.
std::vector<V3> bent_path(const std::vector<V3>& corner, double bend, double step_deg = 9);
double path_length(const std::vector<V3>& p);

Loop circle(double r, int sides, double cx = 0, double cy = 0, double phase = 0);
Loop rounded_box(double x0, double y0, double x1, double y1, double r, int per_corner = 4);
Loop hull(Loop p);                               // convex, anticlockwise
Loop clip(const Loop& p, double nx, double ny, double d);  // of a convex outline, the part with nx x + ny y <= d
double area(const Loop& p);
std::vector<std::array<int, 3>> triangulate(const Loop& outline, const std::vector<Loop>& holes);  // corners numbered through outline, then holes
}  // namespace rl
