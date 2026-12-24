// Do two closed bodies run through each other? Looks for edges of one that cross a face of the other, by more than `eps` on
// both sides of it. Bodies that only touch don't count.
#pragma once
#include <algorithm>
#include <set>
#include "block.hpp"

namespace meet {
using namespace rl;
struct Box { V3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
  void add(V3 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
  bool hits(const Box& b) const { return lo.x <= b.hi.x && b.lo.x <= hi.x && lo.y <= b.hi.y && b.lo.y <= hi.y && lo.z <= b.hi.z && b.lo.z <= hi.z; } };
struct Shape {
  std::vector<V3> p; std::vector<std::array<int, 3>> tri; std::vector<std::array<int, 2>> edge;
  struct Node { Box box; int a = 0, n = 0, left = -1, right = -1; }; std::vector<Node> node; std::vector<int> order; Box all;
  explicit Shape(const Solid& s) : p(s.p), tri(s.tri) {
    std::set<std::array<long, 6>> seen; auto r = [](double v) { return std::lround(v * 100); };
    for (auto& t : tri) for (int k = 0; k < 3; k++) { int a = t[size_t(k)], b = t[size_t((k + 1) % 3)]; V3 A = p[size_t(a)], B = p[size_t(b)]; std::array<long, 3> x{r(A.x), r(A.y), r(A.z)}, y{r(B.x), r(B.y), r(B.z)}; if (y < x) std::swap(x, y); if (seen.insert({x[0], x[1], x[2], y[0], y[1], y[2]}).second) edge.push_back({a, b}); }
    for (auto& v : p) all.add(v);
    order.resize(tri.size()); for (size_t i = 0; i < order.size(); i++) order[i] = int(i); build(0, int(order.size()));
  }
  int build(int a, int n) {
    const int me = int(node.size()); node.push_back({}); Box b; for (int i = a; i < a + n; i++) for (int v : tri[size_t(order[size_t(i)])]) b.add(p[size_t(v)]);
    node[size_t(me)].box = b; node[size_t(me)].a = a; node[size_t(me)].n = n;
    if (n > 6) {
      const V3 d = b.hi - b.lo; const int ax = d.x > d.y && d.x > d.z ? 0 : d.y > d.z ? 1 : 2; auto mid = [&](int t) { double s = 0; for (int v : tri[size_t(t)]) s += ax == 0 ? p[size_t(v)].x : ax == 1 ? p[size_t(v)].y : p[size_t(v)].z; return s; };
      std::nth_element(order.begin() + a, order.begin() + a + n / 2, order.begin() + a + n, [&](int x, int y) { return mid(x) < mid(y); });
      node[size_t(me)].n = 0; const int l = build(a, n / 2), q = build(a + n / 2, n - n / 2); node[size_t(me)].left = l; node[size_t(me)].right = q;
    }
    return me;
  }
};
inline V3 into(const Frame3& f, V3 w) { const V3 d = w - f.o; return {dot(d, f.a), dot(d, f.b), dot(d, f.c)}; }
inline bool edges_cross(const Shape& A, const Frame3& fa, const Shape& B, const Frame3& fb, double eps, V3* where) {
  std::vector<V3> q(A.p.size()); for (size_t i = 0; i < q.size(); i++) q[i] = into(fb, fa.at(A.p[i]));
  std::vector<int> stack;
  for (auto& e : A.edge) {
    const V3 a = q[size_t(e[0])], b = q[size_t(e[1])]; Box x; x.add(a); x.add(b); if (!x.hits(B.all)) continue;
    stack.assign(1, 0);
    while (!stack.empty()) {
      const auto& n = B.node[size_t(stack.back())]; stack.pop_back(); if (!n.box.hits(x)) continue;
      if (!n.n) { stack.push_back(n.left); stack.push_back(n.right); continue; }
      for (int i = n.a; i < n.a + n.n; i++) {
        const auto& t = B.tri[size_t(B.order[size_t(i)])]; const V3 u = B.p[size_t(t[0])], v = B.p[size_t(t[1])], w = B.p[size_t(t[2])], m = cross(v - u, w - u); const double l = length(m); if (l < 1e-9) continue;
        const double da = dot(m, a - u) / l, db = dot(m, b - u) / l; if (!((da > eps && db < -eps) || (da < -eps && db > eps))) continue;
        const V3 h = a + (b - a) * (da / (da - db)); const double tol = 0.02 * l;
        if (dot(cross(v - u, h - u), m) < tol * l || dot(cross(w - v, h - v), m) < tol * l || dot(cross(u - w, h - w), m) < tol * l) continue;
        if (where) *where = fb.at(h);
        return true;
      }
    }
  }
  return false;
}
inline bool boxes(const Shape& A, const Frame3& fa, const Shape& B, const Frame3& fb) {
  Box a, b; for (int k = 0; k < 8; k++) { a.add(fa.at(k & 1 ? A.all.lo.x : A.all.hi.x, k & 2 ? A.all.lo.y : A.all.hi.y, k & 4 ? A.all.lo.z : A.all.hi.z)); b.add(fb.at(k & 1 ? B.all.lo.x : B.all.hi.x, k & 2 ? B.all.lo.y : B.all.hi.y, k & 4 ? B.all.lo.z : B.all.hi.z)); }
  return a.hits(b);
}
struct Hit { std::string what; double deg; V3 at; };
// every pair of bodies over a whole cycle, `step` degrees apart
inline std::vector<Hit> through_cycle(const Block& b, double step, double eps = 0.05) {
  std::vector<Shape> s; for (auto& x : b.body) s.emplace_back(x.solid);
  std::vector<Hit> out; std::set<std::string> said; const size_t n = b.body.size();
  for (double d = 0; d < b.spec().cycle_deg(); d += step) {
    std::vector<Frame3> f; for (auto& x : b.body) f.push_back(b.place(x, d));
    for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) {
      const Body &A = b.body[i], &B = b.body[j]; const bool still = (A.motion == Body::Still && B.motion == Body::Still) || (A.motion == Body::Crank && B.motion == Body::Crank); if ((still && d > 0) || Block::runs_in(A, B) || !boxes(s[i], f[i], s[j], f[j])) continue;
      V3 at; if (!edges_cross(s[i], f[i], s[j], f[j], eps, &at) && !edges_cross(s[j], f[j], s[i], f[i], eps, &at)) continue;
      const std::string what = A.name + " and " + B.name; if (said.insert(what).second) out.push_back({what, d, at});
    }
  }
  return out;
}
}  // namespace meet
