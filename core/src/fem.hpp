// Finite elements for metal parts: steady heat conduction and linear elasticity on quadrilaterals with eight nodes. Either a
// flat part with a thickness (plane stress), or a round one described by its half section (axisymmetric: x is the radius).
#pragma once
#include <array>
#include <functional>
#include <vector>
#include "rotor.hpp"

namespace rl {
struct Metal { double E_Pa, nu, alpha_K, k_W_mK, rho_kg_m3; };
// Properties at working temperature, handbook values (ASM; Heywood table 12.3 for conductivity)
inline constexpr Metal kAluminium{72e9, 0.33, 21e-6, 155, 2700}, kIron{110e9, 0.27, 11e-6, 48, 7200}, kSteel{207e9, 0.29, 12e-6, 43, 7850};

struct Stress { float x = 0, y = 0, z = 0, xy = 0; };  // Pa. z: hoop stress of a round part
inline double von_mises(double x, double y, double z, double xy) { return std::sqrt(0.5 * ((x - y) * (x - y) + (y - z) * (y - z) + (z - x) * (z - x)) + 3 * xy * xy); }

struct Load {                                           // a load case. Edges are numbered as in Fe::edges
  std::function<double(int edge)> pressure;             // Pa, pushes into the metal
  std::function<Point(int edge)> traction;              // Pa
  std::function<Point(const Point&)> accel;             // m/s2 of the part itself; its inertia pulls the other way
  const std::vector<double>* T = nullptr; double T0 = 293;  // K at the nodes
};
class Fe {
 public:
  bool round = false;
  std::vector<Point> node;                              // corners first
  std::vector<std::array<int, 8>> elem;                 // corners anticlockwise, then the nodes in the middle of each side
  std::vector<double> thick;                            // m, each element of a flat part
  Metal metal = kAluminium;
  struct Edge { int a, m, b, elem; };                   // outside edges, metal on the left
  std::vector<Edge> edges;

  void build(std::vector<Point> corners, const std::vector<std::array<int, 4>>& quads);  // makes middle nodes and edges
  Point middle(const Edge& e) const { return node[size_t(e.m)]; }
  Point centre(int el) const;
  struct Body { double kg = 0; Point c; double I = 0; };  // centre of mass, and moment of inertia about the origin
  Body body() const;

  // K at the nodes. film: transfer coefficient (W/m2/K) and temperature of what touches an edge; {0, 0} for none
  std::vector<double> heat(const std::function<std::pair<double, double>(int edge)>& film) const;
  // held: which directions of a node are fixed (bit 0 x, bit 1 y). spring: N/m^3 against movement, on edges. Factorises once.
  void hold(const std::function<int(int node)>& held, const std::function<double(int edge)>& spring = nullptr);
  std::vector<double> displace(const Load& l) const;                          // m, two per node
  std::vector<Stress> stress(const std::vector<double>& u, const Load& l) const;  // at the middle of each element
  std::vector<Stress> solve(const Load& l) const { return stress(displace(l), l); }
  double at_centre(const std::vector<double>& nodal, int el) const;

 private:
  struct Point3 { double N[8], dx[8], dy[8], w, r; };
  Point3 shape(int el, double s, double t, double weight) const;
  struct Sky {                                          // symmetric matrix by columns above the diagonal, factorised in place
    std::vector<size_t> at; std::vector<int> top; std::vector<double> v;
    void size(const std::vector<int>& first);
    double& operator()(int i, int j) { return v[at[size_t(j)] + size_t(i - top[size_t(j)])]; }
    void factor(); void solve(std::vector<double>& b) const;
  };
  void order();
  std::vector<int> rank_;                               // of each node in the matrix, for a narrow band
  std::vector<char> held_;
  Sky k_;
};
}  // namespace rl
