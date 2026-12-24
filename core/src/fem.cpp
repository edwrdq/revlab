#include "fem.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace rl {
namespace {
constexpr double kG[3] = {-0.774596669241483377, 0, 0.774596669241483377}, kW[3] = {5.0 / 9, 8.0 / 9, 5.0 / 9};
constexpr double kS[8] = {-1, 1, 1, -1, 0, 1, 0, -1}, kT[8] = {-1, -1, 1, 1, -1, 0, 1, 0};
void stiffness(const Metal& m, bool round, double D[4][4]) {
  for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) D[i][j] = 0;
  const double E = m.E_Pa, n = m.nu;
  if (round) {
    const double c = E / ((1 + n) * (1 - 2 * n));
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) D[i][j] = c * (i == j ? 1 - n : n);
  } else { const double c = E / (1 - n * n); D[0][0] = D[1][1] = c; D[0][1] = D[1][0] = c * n; }
  D[3][3] = E / (2 * (1 + n));
}
}  // namespace

void Fe::build(std::vector<Point> c, const std::vector<std::array<int, 4>>& quads) {
  node = std::move(c); elem.clear(); edges.clear();
  std::map<std::pair<int, int>, std::pair<int, int>> mid;  // node, times used
  for (auto& q : quads) {
    std::array<int, 8> e{};
    for (int i = 0; i < 4; i++) {
      const int a = q[size_t(i)], b = q[size_t((i + 1) % 4)];
      auto& m = mid[{std::min(a, b), std::max(a, b)}];
      if (!m.second++) { m.first = int(node.size()); node.push_back({0.5 * (node[size_t(a)].x + node[size_t(b)].x), 0.5 * (node[size_t(a)].y + node[size_t(b)].y)}); }
      e[size_t(i)] = a; e[size_t(i + 4)] = m.first;
    }
    elem.push_back(e);
  }
  for (size_t k = 0; k < quads.size(); k++) for (int i = 0; i < 4; i++) {
    const int a = quads[k][size_t(i)], b = quads[k][size_t((i + 1) % 4)];
    const auto& m = mid[{std::min(a, b), std::max(a, b)}];
    if (m.second == 1) edges.push_back({a, m.first, b, int(k)});
  }
  if (thick.size() != elem.size()) thick.assign(elem.size(), 1);
  order();
}
Point Fe::centre(int el) const { Point p; for (int i = 0; i < 4; i++) { p.x += 0.25 * node[size_t(elem[size_t(el)][size_t(i)])].x; p.y += 0.25 * node[size_t(elem[size_t(el)][size_t(i)])].y; } return p; }
Fe::Body Fe::body() const {
  Body b;
  for (int k = 0; k < int(elem.size()); k++) for (int g = 0; g < 9; g++) {
    const auto p = shape(k, kG[g % 3], kG[g / 3], kW[g % 3] * kW[g / 3]);
    Point x; for (int i = 0; i < 8; i++) { const Point& q = node[size_t(elem[size_t(k)][size_t(i)])]; x.x += p.N[i] * q.x; x.y += p.N[i] * q.y; }
    const double m = metal.rho_kg_m3 * p.w; b.kg += m; b.c.x += m * x.x; b.c.y += m * x.y; b.I += m * (x.x * x.x + x.y * x.y);
  }
  b.c.x /= b.kg; b.c.y /= b.kg;
  return b;
}
double Fe::at_centre(const std::vector<double>& v, int el) const { double s = 0; for (int i = 0; i < 8; i++) s += (i < 4 ? -0.25 : 0.5) * v[size_t(elem[size_t(el)][size_t(i)])]; return s; }

// E. Cuthill and J. McKee, 1969: neighbours get neighbouring numbers
void Fe::order() {
  const size_t n = node.size();
  std::vector<std::vector<int>> next(n);
  for (auto& e : elem) for (int a : e) for (int b : e) if (a != b) next[size_t(a)].push_back(b);
  for (auto& v : next) { std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end()); }
  rank_.assign(n, -1);
  int k = 0;
  auto sweep = [&](int from, std::vector<int>& out) {
    std::vector<char> seen(n, 0); out.assign(1, from); seen[size_t(from)] = 1;
    for (size_t i = 0; i < out.size(); i++) { auto v = next[size_t(out[i])]; std::sort(v.begin(), v.end(), [&](int a, int b) { return next[size_t(a)].size() < next[size_t(b)].size(); }); for (int b : v) if (!seen[size_t(b)]) { seen[size_t(b)] = 1; out.push_back(b); } }
  };
  for (size_t i = 0; i < n; i++) {
    if (rank_[i] >= 0) continue;
    std::vector<int> o; sweep(int(i), o); sweep(o.back(), o);  // from one end of the part to the other
    for (int a : o) rank_[size_t(a)] = k++;
  }
}

void Fe::Sky::size(const std::vector<int>& first) {
  top = first; at.resize(first.size()); size_t s = 0;
  for (size_t j = 0; j < first.size(); j++) { at[j] = s; s += j - size_t(first[j]) + 1; }
  v.assign(s, 0);
}
void Fe::Sky::factor() {  // L^T D L, column by column
  const int n = int(top.size());
  for (int j = 0; j < n; j++) {
    const int tj = top[size_t(j)]; double* cj = &v[at[size_t(j)]] - tj;
    for (int i = tj + 1; i < j; i++) {
      const int ti = top[size_t(i)], lo = std::max(ti, tj); const double* ci = &v[at[size_t(i)]] - ti;
      double s = 0; for (int k = lo; k < i; k++) s += ci[k] * cj[k];
      cj[i] -= s;
    }
    double d = cj[j];
    for (int i = tj; i < j; i++) { const double dd = v[at[size_t(i)] + size_t(i - top[size_t(i)])], u = cj[i] / dd; d -= u * cj[i]; cj[i] = u; }
    if (!(d > 0)) throw std::runtime_error("a metal part is not held in place");
    cj[j] = d;
  }
}
void Fe::Sky::solve(std::vector<double>& b) const {
  const int n = int(top.size());
  for (int j = 0; j < n; j++) { const double* c = &v[at[size_t(j)]] - top[size_t(j)]; double s = 0; for (int k = top[size_t(j)]; k < j; k++) s += c[k] * b[size_t(k)]; b[size_t(j)] -= s; }
  for (int j = 0; j < n; j++) b[size_t(j)] /= v[at[size_t(j)] + size_t(j - top[size_t(j)])];
  for (int j = n - 1; j >= 0; j--) { const double* c = &v[at[size_t(j)]] - top[size_t(j)]; for (int k = top[size_t(j)]; k < j; k++) b[size_t(k)] -= c[k] * b[size_t(j)]; }
}

Fe::Point3 Fe::shape(int el, double s, double t, double weight) const {
  Point3 p{};
  double ds[8], dt[8], J[2][2] = {};
  for (int i = 0; i < 8; i++) {
    const double a = kS[i], b = kT[i];
    if (i < 4) { p.N[i] = 0.25 * (1 + a * s) * (1 + b * t) * (a * s + b * t - 1); ds[i] = 0.25 * a * (1 + b * t) * (2 * a * s + b * t); dt[i] = 0.25 * b * (1 + a * s) * (a * s + 2 * b * t); }
    else if (a == 0) { p.N[i] = 0.5 * (1 - s * s) * (1 + b * t); ds[i] = -s * (1 + b * t); dt[i] = 0.5 * b * (1 - s * s); }
    else { p.N[i] = 0.5 * (1 + a * s) * (1 - t * t); ds[i] = 0.5 * a * (1 - t * t); dt[i] = -t * (1 + a * s); }
    const Point& q = node[size_t(elem[size_t(el)][size_t(i)])];
    J[0][0] += ds[i] * q.x; J[0][1] += ds[i] * q.y; J[1][0] += dt[i] * q.x; J[1][1] += dt[i] * q.y;
    p.r += p.N[i] * q.x;
  }
  const double det = J[0][0] * J[1][1] - J[0][1] * J[1][0];
  if (det <= 0) throw std::runtime_error("an element of a metal part is folded over");
  for (int i = 0; i < 8; i++) { p.dx[i] = (J[1][1] * ds[i] - J[0][1] * dt[i]) / det; p.dy[i] = (J[0][0] * dt[i] - J[1][0] * ds[i]) / det; }
  p.w = weight * det * (round ? 2 * kPi * p.r : thick[size_t(el)]);
  return p;
}

namespace {
// Middle and end values of a quantity along an edge: Gauss points of the quadratic edge
struct EdgePoint { double N[3], x, len; Point t; };
template <class F> void along(const std::vector<Point>& n, const Fe::Edge& e, F f) {
  const Point &a = n[size_t(e.a)], &m = n[size_t(e.m)], &b = n[size_t(e.b)];
  for (int g = 0; g < 3; g++) {
    const double s = kG[g];
    EdgePoint p; p.N[0] = 0.5 * s * (s - 1); p.N[1] = 1 - s * s; p.N[2] = 0.5 * s * (s + 1);
    const double d0 = s - 0.5, d1 = -2 * s, d2 = s + 0.5;
    p.t = {d0 * a.x + d1 * m.x + d2 * b.x, d0 * a.y + d1 * m.y + d2 * b.y};
    p.x = p.N[0] * a.x + p.N[1] * m.x + p.N[2] * b.x; p.len = kW[g];
    f(p);
  }
}
}  // namespace

std::vector<double> Fe::heat(const std::function<std::pair<double, double>(int)>& film) const {
  const size_t n = node.size();
  std::vector<int> first(n); for (size_t i = 0; i < n; i++) first[i] = int(i);
  for (auto& e : elem) { int lo = 1 << 30; for (int a : e) lo = std::min(lo, rank_[size_t(a)]); for (int a : e) { int& f = first[size_t(rank_[size_t(a)])]; f = std::min(f, lo); } }
  Sky K; K.size(first);
  std::vector<double> q(n, 0);
  auto add = [&](int a, int b, double v) { const int i = rank_[size_t(a)], j = rank_[size_t(b)]; if (i <= j) K(i, j) += v; };
  for (int k = 0; k < int(elem.size()); k++) for (int g = 0; g < 9; g++) {
    const auto p = shape(k, kG[g % 3], kG[g / 3], kW[g % 3] * kW[g / 3]);
    for (int i = 0; i < 8; i++) for (int j = 0; j < 8; j++) add(elem[size_t(k)][size_t(i)], elem[size_t(k)][size_t(j)], metal.k_W_mK * p.w * (p.dx[i] * p.dx[j] + p.dy[i] * p.dy[j]));
  }
  for (int k = 0; k < int(edges.size()); k++) {
    const auto [h, T] = film(k); if (h <= 0) continue;
    const Edge& e = edges[size_t(k)]; const int id[3] = {e.a, e.m, e.b};
    along(node, e, [&](const EdgePoint& p) {
      const double A = p.len * std::hypot(p.t.x, p.t.y) * (round ? 2 * kPi * p.x : thick[size_t(e.elem)]) * h;
      for (int i = 0; i < 3; i++) { q[size_t(rank_[size_t(id[i])])] += A * T * p.N[i]; for (int j = 0; j < 3; j++) add(id[i], id[j], A * p.N[i] * p.N[j]); }
    });
  }
  K.factor(); K.solve(q);
  std::vector<double> T(n); for (size_t i = 0; i < n; i++) T[i] = q[size_t(rank_[i])];
  return T;
}

void Fe::hold(const std::function<int(int)>& held, const std::function<double(int)>& spring) {
  const size_t n = node.size();
  held_.assign(2 * n, 0);
  for (size_t i = 0; i < n; i++) { const int h = held(int(i)) | (round && std::fabs(node[i].x) < 1e-9 ? 1 : 0); held_[2 * i] = h & 1; held_[2 * i + 1] = (h >> 1) & 1; }
  std::vector<int> first(2 * n); for (size_t i = 0; i < 2 * n; i++) first[i] = int(i);
  for (auto& e : elem) { int lo = 1 << 30; for (int a : e) lo = std::min(lo, 2 * rank_[size_t(a)]); for (int a : e) for (int c = 0; c < 2; c++) { int& f = first[size_t(2 * rank_[size_t(a)] + c)]; f = std::min(f, lo); } }
  k_.size(first);
  auto add = [&](int a, int ca, int b, int cb, double v) {
    if (held_[size_t(2 * a + ca)] || held_[size_t(2 * b + cb)]) return;
    const int i = 2 * rank_[size_t(a)] + ca, j = 2 * rank_[size_t(b)] + cb; if (i <= j) k_(i, j) += v;
  };
  double D[4][4]; stiffness(metal, round, D);
  for (int k = 0; k < int(elem.size()); k++) for (int g = 0; g < 9; g++) {
    const auto p = shape(k, kG[g % 3], kG[g / 3], kW[g % 3] * kW[g / 3]);
    double B[4][16] = {}, DB[4][16] = {};
    for (int i = 0; i < 8; i++) { B[0][2 * i] = p.dx[i]; B[1][2 * i + 1] = p.dy[i]; if (round) B[2][2 * i] = p.N[i] / p.r; B[3][2 * i] = p.dy[i]; B[3][2 * i + 1] = p.dx[i]; }
    for (int a = 0; a < 4; a++) for (int c = 0; c < 4; c++) if (D[a][c] != 0) for (int j = 0; j < 16; j++) DB[a][j] += D[a][c] * B[c][j];
    for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) { double s = 0; for (int a = 0; a < 4; a++) s += B[a][i] * DB[a][j]; add(elem[size_t(k)][size_t(i / 2)], i % 2, elem[size_t(k)][size_t(j / 2)], j % 2, s * p.w); }
  }
  if (spring) for (int k = 0; k < int(edges.size()); k++) {
    const double c = spring(k); if (c <= 0) continue;
    const Edge& e = edges[size_t(k)]; const int id[3] = {e.a, e.m, e.b};
    along(node, e, [&](const EdgePoint& p) { const double A = p.len * std::hypot(p.t.x, p.t.y) * (round ? 2 * kPi * p.x : thick[size_t(e.elem)]) * c; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) for (int d = 0; d < 2; d++) add(id[i], d, id[j], d, A * p.N[i] * p.N[j]); });
  }
  for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) if (held_[2 * i + size_t(c)]) { const int j = 2 * rank_[i] + c; k_(j, j) = 1; }
  k_.factor();
}

std::vector<double> Fe::displace(const Load& l) const {
  const size_t n = node.size();
  std::vector<double> f(2 * n, 0);
  auto add = [&](int a, int c, double v) { if (!held_[size_t(2 * a + c)]) f[size_t(2 * rank_[size_t(a)] + c)] += v; };
  double D[4][4]; stiffness(metal, round, D);
  if (l.accel || l.T) for (int k = 0; k < int(elem.size()); k++) for (int g = 0; g < 9; g++) {
    const auto p = shape(k, kG[g % 3], kG[g / 3], kW[g % 3] * kW[g / 3]); const auto& e = elem[size_t(k)];
    if (l.accel) { Point x; for (int i = 0; i < 8; i++) { x.x += p.N[i] * node[size_t(e[size_t(i)])].x; x.y += p.N[i] * node[size_t(e[size_t(i)])].y; } const Point a = l.accel(x); for (int i = 0; i < 8; i++) { add(e[size_t(i)], 0, -metal.rho_kg_m3 * a.x * p.N[i] * p.w); add(e[size_t(i)], 1, -metal.rho_kg_m3 * a.y * p.N[i] * p.w); } }
    if (l.T) {
      double T = 0; for (int i = 0; i < 8; i++) T += p.N[i] * (*l.T)[size_t(e[size_t(i)])];
      const double x = metal.alpha_K * (T - l.T0), s[4] = {D[0][0] * x + D[0][1] * x + D[0][2] * x, D[1][0] * x + D[1][1] * x + D[1][2] * x, D[2][0] * x + D[2][1] * x + D[2][2] * x, 0};
      for (int i = 0; i < 8; i++) { add(e[size_t(i)], 0, (p.dx[i] * s[0] + (round ? p.N[i] / p.r * s[2] : 0)) * p.w); add(e[size_t(i)], 1, p.dy[i] * s[1] * p.w); }
    }
  }
  if (l.pressure || l.traction) for (int k = 0; k < int(edges.size()); k++) {
    const double p0 = l.pressure ? l.pressure(k) : 0; const Point t0 = l.traction ? l.traction(k) : Point();
    if (p0 == 0 && t0.x == 0 && t0.y == 0) continue;
    const Edge& e = edges[size_t(k)]; const int id[3] = {e.a, e.m, e.b};
    along(node, e, [&](const EdgePoint& p) {
      const double w = p.len * (round ? 2 * kPi * p.x : thick[size_t(e.elem)]), L = std::hypot(p.t.x, p.t.y);
      const double fx = -p0 * p.t.y + t0.x * L, fy = p0 * p.t.x + t0.y * L;  // the metal is on the left of the edge
      for (int i = 0; i < 3; i++) { add(id[i], 0, w * fx * p.N[i]); add(id[i], 1, w * fy * p.N[i]); }
    });
  }
  k_.solve(f);
  std::vector<double> u(2 * n);
  for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) u[2 * i + size_t(c)] = f[size_t(2 * rank_[i] + c)];
  return u;
}
std::vector<Stress> Fe::stress(const std::vector<double>& u, const Load& l) const {
  std::vector<Stress> out(elem.size());
  double D[4][4]; stiffness(metal, round, D);
  for (int k = 0; k < int(elem.size()); k++) {
    const auto p = shape(k, 0, 0, 1); const auto& e = elem[size_t(k)];
    double x[4] = {}, T = 0;
    for (int i = 0; i < 8; i++) {
      const double ux = u[size_t(2 * e[size_t(i)])], uy = u[size_t(2 * e[size_t(i)] + 1)];
      x[0] += p.dx[i] * ux; x[1] += p.dy[i] * uy; x[2] += round ? p.N[i] / p.r * ux : 0; x[3] += p.dy[i] * ux + p.dx[i] * uy;
      if (l.T) T += p.N[i] * (*l.T)[size_t(e[size_t(i)])];
    }
    if (l.T) { const double a = metal.alpha_K * (T - l.T0); x[0] -= a; x[1] -= a; if (round) x[2] -= a; }
    double s[4]; for (int a = 0; a < 4; a++) { s[a] = 0; for (int b = 0; b < 4; b++) s[a] += D[a][b] * x[b]; }
    out[size_t(k)] = {float(s[0]), float(s[1]), float(s[2]), float(s[3])};
  }
  return out;
}
}  // namespace rl
