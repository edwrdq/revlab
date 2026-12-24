#include "solid.hpp"
#include <algorithm>
#include <map>
#include <stdexcept>
#include "chamber.hpp"

namespace rl {
Frame3 Frame3::along(V3 o, V3 axis) {
  const V3 c = unit(axis), t = std::fabs(c.z) < 0.9 ? V3{0, 0, 1} : V3{0, 1, 0}, a = unit(cross(t, c));
  return {o, a, cross(c, a), c};
}
void Solid::add(const Solid& s) {
  const int k = int(p.size());
  p.insert(p.end(), s.p.begin(), s.p.end()); n.insert(n.end(), s.n.begin(), s.n.end());
  for (auto t : s.tri) tri.push_back({t[0] + k, t[1] + k, t[2] + k});
  for (auto e : s.edge) edge.push_back({e[0] + k, e[1] + k});
}
void Solid::move(const Frame3& f) { for (auto& q : p) q = f.at(q); for (auto& q : n) q = f.turn(q); }
double Solid::volume() const { double v = 0; for (auto& t : tri) v += dot(p[size_t(t[0])], cross(p[size_t(t[1])], p[size_t(t[2])])); return v / 6; }
int Solid::open_edges() const {
  std::map<std::array<long, 3>, int> id; std::vector<int> at(p.size());
  for (size_t i = 0; i < p.size(); i++) at[i] = id.emplace(std::array<long, 3>{std::lround(p[i].x * 1e3), std::lround(p[i].y * 1e3), std::lround(p[i].z * 1e3)}, int(id.size())).first->second;
  std::map<std::pair<int, int>, int> run;
  for (auto& t : tri) for (int k = 0; k < 3; k++) { const int a = at[size_t(t[size_t(k)])], b = at[size_t(t[size_t((k + 1) % 3)])]; if (a < b) run[{a, b}]++; else if (b < a) run[{b, a}]--; }
  int open = 0; for (auto& r : run) open += r.second != 0;
  return open;
}

Solid shaded(const Solid& raw, double crease_deg) {
  Solid s; const double crease = std::cos(crease_deg * kDeg);
  std::map<std::array<long, 3>, int> id; std::vector<int> at(raw.p.size()); std::vector<V3> pos;
  auto key = [](V3 v) { return std::array<long, 3>{std::lround(v.x * 1e3), std::lround(v.y * 1e3), std::lround(v.z * 1e3)}; };
  for (size_t i = 0; i < raw.p.size(); i++) { auto [k, fresh] = id.emplace(key(raw.p[i]), int(pos.size())); if (fresh) pos.push_back(raw.p[i]); at[i] = k->second; }
  std::vector<std::array<int, 3>> tri; std::vector<V3> face; std::vector<std::vector<int>> round(pos.size());
  for (auto& t : raw.tri) {
    const std::array<int, 3> q{at[size_t(t[0])], at[size_t(t[1])], at[size_t(t[2])]}; if (q[0] == q[1] || q[1] == q[2] || q[2] == q[0]) continue;
    for (int v : q) round[size_t(v)].push_back(int(tri.size()));
    tri.push_back(q); face.push_back(cross(pos[size_t(q[1])] - pos[size_t(q[0])], pos[size_t(q[2])] - pos[size_t(q[0])]));
  }
  std::map<std::array<long, 4>, int> made; std::map<std::pair<int, int>, int> side;
  for (size_t f = 0; f < tri.size(); f++) {
    std::array<int, 3> out{};
    for (size_t k = 0; k < 3; k++) {
      const int v = tri[f][k]; V3 n; const V3 own = unit(face[f]);
      for (int g : round[size_t(v)]) if (dot(own, unit(face[size_t(g)])) >= crease) n = n + face[size_t(g)];
      n = unit(n); const std::array<long, 4> q{v, std::lround(n.x * 500), std::lround(n.y * 500), std::lround(n.z * 500)};
      auto [m, fresh] = made.emplace(q, int(s.p.size())); if (fresh) { s.p.push_back(pos[size_t(v)]); s.n.push_back(n); } out[k] = m->second;
    }
    for (size_t k = 0; k < 3; k++) {
      const int a = tri[f][k], b = tri[f][(k + 1) % 3]; auto [m, fresh] = side.emplace(std::pair{std::min(a, b), std::max(a, b)}, int(f));
      if (!fresh && dot(unit(face[f]), unit(face[size_t(m->second)])) < crease) s.edge.push_back({out[k], out[(k + 1) % 3]});
    }
    s.tri.push_back(out);
  }
  return s;
}
Solid revolve(const std::vector<std::vector<V3>>& row, double crease_deg) {
  Solid s; const int n = int(row[0].size());
  for (auto& r : row) s.p.insert(s.p.end(), r.begin(), r.end());
  for (int j = 0; j + 1 < int(row.size()); j++) for (int i = 0; i < n; i++) { const int a = j * n + i, b = j * n + (i + 1) % n; s.tri.push_back({a, b, b + n}); s.tri.push_back({a, b + n, a + n}); }
  return shaded(s, crease_deg);
}

double area(const Loop& p) { double s = 0; for (size_t i = 0; i < p.size(); i++) { const Xy &a = p[i], &b = p[(i + 1) % p.size()]; s += a.x * b.y - b.x * a.y; } return s / 2; }
Loop circle(double r, int n, double cx, double cy, double phase) { Loop o; for (int i = 0; i < n; i++) { const double a = phase + 2 * kPi * i / n; o.push_back({cx + r * std::cos(a), cy + r * std::sin(a)}); } return o; }
Loop rounded_box(double x0, double y0, double x1, double y1, double r, int n) {
  r = std::min({r, 0.499 * (x1 - x0), 0.499 * (y1 - y0)}); Loop o;
  const Xy c[4] = {{x1 - r, y1 - r}, {x0 + r, y1 - r}, {x0 + r, y0 + r}, {x1 - r, y0 + r}};
  for (int k = 0; k < 4; k++) for (int i = 0; i <= n; i++) { const double a = (k + double(i) / n) * kPi / 2; o.push_back({c[k].x + r * std::cos(a), c[k].y + r * std::sin(a)}); }
  return o;
}
Loop hull(Loop p) {
  std::sort(p.begin(), p.end(), [](Xy a, Xy b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
  Loop h; auto turn = [](Xy a, Xy b, Xy c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
  for (int pass = 0; pass < 2; pass++) {
    const size_t base = h.size();
    for (auto& q : p) { while (h.size() >= base + 2 && turn(h[h.size() - 2], h.back(), q) <= 1e-9) h.pop_back(); h.push_back(q); }
    h.pop_back(); std::reverse(p.begin(), p.end());
  }
  return h;
}
Loop clip(const Loop& p, double nx, double ny, double d) {
  Loop o;
  for (size_t i = 0; i < p.size(); i++) {
    const Xy a = p[i], b = p[(i + 1) % p.size()]; const double u = nx * a.x + ny * a.y - d, v = nx * b.x + ny * b.y - d;
    if (u <= 0) o.push_back(a);
    if ((u < 0 && v > 0) || (u > 0 && v < 0)) { const double t = u / (u - v); o.push_back({a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)}); }
  }
  return o;
}

// Ears cut one by one, holes first joined to the outline by a bridge (Eberly, "Triangulation by Ear Clipping").
std::vector<std::array<int, 3>> triangulate(const Loop& outline, const std::vector<Loop>& holes) {
  Loop q = outline; std::vector<int> ring; for (size_t i = 0; i < outline.size(); i++) ring.push_back(int(i));
  auto turn = [&](int a, int b, int c) { const Xy &A = q[size_t(a)], &B = q[size_t(b)], &C = q[size_t(c)]; return (B.x - A.x) * (C.y - A.y) - (B.y - A.y) * (C.x - A.x); };
  struct H { std::vector<int> id; double x; };
  std::vector<H> hs;
  for (auto& h : holes) { H k; k.x = -1e300; for (auto& v : h) { k.id.push_back(int(q.size())); q.push_back(v); k.x = std::max(k.x, v.x); } hs.push_back(std::move(k)); }
  std::sort(hs.begin(), hs.end(), [](const H& a, const H& b) { return a.x > b.x; });
  for (auto& h : hs) {
    size_t m = 0; for (size_t i = 1; i < h.id.size(); i++) if (q[size_t(h.id[i])].x > q[size_t(h.id[m])].x) m = i;
    const Xy M = q[size_t(h.id[m])];
    // the nearest corner of the ring that sees M
    std::vector<std::pair<double, size_t>> near;
    for (size_t i = 0; i < ring.size(); i++) { const Xy& v = q[size_t(ring[i])]; near.push_back({(v.x - M.x) * (v.x - M.x) + (v.y - M.y) * (v.y - M.y), i}); }
    std::sort(near.begin(), near.end());
    size_t best = ring.size();
    for (auto& [d, i] : near) {
      const Xy V = q[size_t(ring[i])]; bool ok = true;
      const Xy P = q[size_t(ring[(i + ring.size() - 1) % ring.size()])], N = q[size_t(ring[(i + 1) % ring.size()])];
      auto side = [](Xy a, Xy b, Xy c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
      const bool convex = side(P, V, N) >= 0, l1 = side(P, V, M) > 0, l2 = side(V, N, M) > 0;
      if (convex ? !(l1 && l2) : !(l1 || l2)) continue;  // M lies outside the corner at V
      auto cuts = [&](Xy a, Xy b) {
        auto same = [](Xy s, Xy t) { return s.x == t.x && s.y == t.y; };
        if (same(a, V) || same(b, V) || same(a, M) || same(b, M)) return false;
        return side(M, V, a) * side(M, V, b) <= 0 && side(a, b, M) * side(a, b, V) <= 0;
      };
      for (size_t k = 0; ok && k < ring.size(); k++) ok = !cuts(q[size_t(ring[k])], q[size_t(ring[(k + 1) % ring.size()])]);
      for (auto& g : hs) for (size_t k = 0; ok && k < g.id.size(); k++) ok = !cuts(q[size_t(g.id[k])], q[size_t(g.id[(k + 1) % g.id.size()])]);
      if (ok) { best = i; break; }
    }
    if (best == ring.size()) throw std::runtime_error("a hole lies outside its outline");
    std::vector<int> in; for (size_t i = 0; i <= h.id.size(); i++) in.push_back(h.id[(m + i) % h.id.size()]);
    in.push_back(ring[best]);
    ring.insert(ring.begin() + long(best) + 1, in.begin(), in.end());
  }
  std::vector<std::array<int, 3>> out;
  auto inside = [&](int a, int b, int c, int v) { const Xy &A = q[size_t(a)], &B = q[size_t(b)], &C = q[size_t(c)], &P = q[size_t(v)];
    if ((P.x == A.x && P.y == A.y) || (P.x == B.x && P.y == B.y) || (P.x == C.x && P.y == C.y)) return false;
    return turn(a, b, v) >= 0 && turn(b, c, v) >= 0 && turn(c, a, v) >= 0; };
  size_t i = 0, idle = 0;
  while (ring.size() > 3) {
    const size_t n = ring.size(); i %= n;
    const int a = ring[(i + n - 1) % n], b = ring[i], c = ring[(i + 1) % n];
    bool ear = turn(a, b, c) > (idle > n ? -1e-9 : 1e-12);
    if (ear) for (size_t k = 0; ear && k < n; k++) if (ring[k] != a && ring[k] != b && ring[k] != c) ear = !inside(a, b, c, ring[k]);
    if (ear || idle > 3 * n) { out.push_back({a, b, c}); ring.erase(ring.begin() + long(i)); idle = 0; i = i ? i - 1 : 0; i += 1; } else { i++; idle++; }
  }
  if (ring.size() == 3) out.push_back({ring[0], ring[1], ring[2]});
  return out;
}

namespace {
void clean(Loop& l) { Loop o; for (auto& p : l) if (o.empty() || std::hypot(p.x - o.back().x, p.y - o.back().y) > 1e-6) o.push_back(p); while (o.size() > 1 && std::hypot(o[0].x - o.back().x, o[0].y - o.back().y) <= 1e-6) o.pop_back(); l = std::move(o); }
}
Solid prism(const Frame3& f, Loop outline, std::vector<Loop> holes, double z0, double z1, double crease_deg) {
  Solid s; clean(outline);
  if (area(outline) < 0) std::reverse(outline.begin(), outline.end());
  for (auto& h : holes) { clean(h); if (area(h) > 0) std::reverse(h.begin(), h.end()); }
  const double crease = std::cos(crease_deg * kDeg);
  const auto cap = triangulate(outline, holes);
  Loop all = outline; for (auto& h : holes) all.insert(all.end(), h.begin(), h.end());
  for (int side = 0; side < 2; side++) {
    const int base = int(s.p.size());
    for (auto& v : all) { s.p.push_back(f.at(v.x, v.y, side ? z1 : z0)); s.n.push_back(side ? f.c : f.c * -1.0); }
    for (auto t : cap) if (side) s.tri.push_back({base + t[0], base + t[1], base + t[2]}); else s.tri.push_back({base + t[0], base + t[2], base + t[1]});
  }
  const int top = int(all.size());
  int start = 0;
  auto walls = [&](const Loop& l) {
    const int n = int(l.size());
    std::vector<Xy> d(static_cast<size_t>(n)), out(static_cast<size_t>(n));
    for (int i = 0; i < n; i++) { const Xy a = l[size_t(i)], b = l[size_t((i + 1) % n)]; const double h = std::hypot(b.x - a.x, b.y - a.y); d[size_t(i)] = {(b.y - a.y) / h, -(b.x - a.x) / h}; }
    std::vector<char> sharp(static_cast<size_t>(n), 0);
    for (int i = 0; i < n; i++) {
      const Xy u = d[size_t((i + n - 1) % n)], v = d[size_t(i)];
      sharp[size_t(i)] = u.x * v.x + u.y * v.y < crease; const double k = std::hypot(u.x + v.x, u.y + v.y); if (k > 1e-9) out[size_t(i)] = {(u.x + v.x) / k, (u.y + v.y) / k};
    }
    for (int i = 0; i < n; i++) {
      const int j = (i + 1) % n, base = int(s.p.size());
      const Xy na = sharp[size_t(i)] ? d[size_t(i)] : out[size_t(i)], nb = sharp[size_t(j)] ? d[size_t(i)] : out[size_t(j)];
      for (int k = 0; k < 4; k++) { const Xy v = l[size_t(k == 1 || k == 2 ? j : i)], m = k == 1 || k == 2 ? nb : na; s.p.push_back(f.at(v.x, v.y, k < 2 ? z0 : z1)); s.n.push_back(f.turn({m.x, m.y, 0})); }
      s.tri.push_back({base, base + 1, base + 2}); s.tri.push_back({base, base + 2, base + 3});
      s.edge.push_back({start + i, start + j}); s.edge.push_back({top + start + i, top + start + j});
      if (sharp[size_t(i)]) s.edge.push_back({base, base + 3});
    }
    start += n;
  };
  walls(outline); for (auto& h : holes) walls(h);
  return s;
}

Solid lathe(const Frame3& f, const std::vector<Xy>& pr, int sides, bool ring, double crease_deg) {
  Solid s; const double crease = std::cos(crease_deg * kDeg);
  const int n = int(pr.size()), pieces = ring ? n : n - 1;
  std::vector<Xy> d(static_cast<size_t>(pieces));
  for (int i = 0; i < pieces; i++) { const Xy a = pr[size_t(i)], b = pr[size_t((i + 1) % n)]; const double h = std::max(1e-12, std::hypot(b.x - a.x, b.y - a.y)); d[size_t(i)] = {(b.y - a.y) / h, -(b.x - a.x) / h}; }
  auto normal = [&](int piece, int point) {
    const int other = point == piece ? piece - 1 : piece + 1;
    const int o = ring ? (other + pieces) % pieces : other;
    if (o < 0 || o >= pieces || d[size_t(piece)].x * d[size_t(o)].x + d[size_t(piece)].y * d[size_t(o)].y < crease) return d[size_t(piece)];
    const Xy m{d[size_t(piece)].x + d[size_t(o)].x, d[size_t(piece)].y + d[size_t(o)].y}; const double k = std::hypot(m.x, m.y); return Xy{m.x / k, m.y / k};
  };
  auto sharp = [&](int point) { const int a = point - 1, b = point; if (!ring && (a < 0 || b >= pieces)) return false; const Xy u = d[size_t((a + pieces) % pieces)], v = d[size_t(b % pieces)]; return u.x * v.x + u.y * v.y < crease && pr[size_t(point)].x > 1e-6; };
  for (int i = 0; i < pieces; i++) {
    const Xy a = pr[size_t(i)], b = pr[size_t((i + 1) % n)], na = normal(i, i), nb = normal(i, i + 1); const int base = int(s.p.size());
    for (int k = 0; k <= sides; k++) { const double t = 2 * kPi * k / sides, c = k == sides ? 1 : std::cos(t), q = k == sides ? 0 : std::sin(t);
      s.p.push_back(f.at(a.x * c, a.x * q, a.y)); s.n.push_back(f.turn({na.x * c, na.x * q, na.y})); s.p.push_back(f.at(b.x * c, b.x * q, b.y)); s.n.push_back(f.turn({nb.x * c, nb.x * q, nb.y})); }
    for (int k = 0; k < sides; k++) { const int q = base + 2 * k; if (a.x > 1e-9) s.tri.push_back({q, q + 2, q + 1}); if (b.x > 1e-9) s.tri.push_back({q + 1, q + 2, q + 3}); if (sharp(i)) s.edge.push_back({q, q + 2}); }
  }
  return s;
}

Solid loft(const std::vector<std::vector<V3>>& r, double) {
  Solid s; const int m = int(r.size()), n = int(r[0].size());
  for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
    const V3 a = r[size_t(j)][size_t((i + 1) % n)] - r[size_t(j)][size_t((i + n - 1) % n)], b = r[size_t(std::min(j + 1, m - 1))][size_t(i)] - r[size_t(std::max(j - 1, 0))][size_t(i)];
    s.p.push_back(r[size_t(j)][size_t(i)]); s.n.push_back(unit(cross(a, b)));
  }
  for (int j = 0; j + 1 < m; j++) for (int i = 0; i < n; i++) { const int a = j * n + i, b = j * n + (i + 1) % n; s.tri.push_back({a, b, b + n}); s.tri.push_back({a, b + n, a + n}); }
  for (int e = 0; e < 2; e++) {
    const auto& q = r[size_t(e ? m - 1 : 0)]; V3 c, w; for (auto& v : q) c = c + v * (1.0 / n);
    for (int i = 0; i < n; i++) w = w + cross(q[size_t(i)] - c, q[size_t((i + 1) % n)] - c);
    w = unit(w) * (e ? 1.0 : -1.0); const int base = int(s.p.size());
    for (auto& v : q) { s.p.push_back(v); s.n.push_back(w); } s.p.push_back(c); s.n.push_back(w);
    for (int i = 0; i < n; i++) { const int j = (i + 1) % n; if (e) s.tri.push_back({base + i, base + j, base + n}); else s.tri.push_back({base + j, base + i, base + n}); s.edge.push_back({base + i, base + j}); }
  }
  return s;
}
double path_length(const std::vector<V3>& p) { double s = 0; for (size_t i = 1; i < p.size(); i++) s += length(p[i] - p[i - 1]); return s; }
Solid tube(const std::vector<V3>& path, const std::function<double(double)>& radius, int sides) { return oval_tube(path, [&](double x) { const double r = radius(x); return std::pair{r, r}; }, sides); }
Solid oval_tube(const std::vector<V3>& path, const std::function<std::pair<double, double>(double)>& radius, int sides) {
  const size_t n = path.size(); const double all = path_length(path);
  std::vector<std::vector<V3>> ring; V3 a; double run = 0;
  for (size_t i = 0; i < n; i++) {
    const V3 t = unit(path[std::min(i + 1, n - 1)] - path[i ? i - 1 : 0]);
    if (i == 0) a = Frame3::along({}, t).a; else { a = unit(a - t * dot(a, t)); run += length(path[i] - path[i - 1]); }
    const V3 b = cross(t, a); const auto [ra, rb] = radius(all > 0 ? run / all : 0); std::vector<V3> q;
    for (int k = 0; k < sides; k++) { const double u = 2 * kPi * k / sides; q.push_back(path[i] + a * (ra * std::cos(u)) + b * (rb * std::sin(u))); }
    ring.push_back(std::move(q));
  }
  return loft(ring);
}
std::vector<V3> bent_path(const std::vector<V3>& c, double bend, double step_deg) {
  std::vector<V3> o{c[0]};
  for (size_t i = 1; i + 1 < c.size(); i++) {
    const V3 u = unit(c[i] - c[i - 1]), v = unit(c[i + 1] - c[i]); const double turn = std::acos(std::clamp(dot(u, v), -1.0, 1.0));
    if (turn < 1e-4) continue;
    const double la = length(c[i] - c[i - 1]), lb = length(c[i + 1] - c[i]), room = std::min(i == 1 ? std::max(0.85 * la, la - 5) : 0.499 * la, i + 2 == c.size() ? std::max(0.85 * lb, lb - 5) : 0.499 * lb), back = std::min(bend * std::tan(turn / 2), room), r = back / std::tan(turn / 2);
    const V3 from = c[i] - u * back, side = unit(v - u * dot(u, v)); const int n = std::max(1, int(std::ceil(turn / kDeg / step_deg)));
    for (int k = 0; k <= n; k++) { const double a = turn * k / n; o.push_back(from + u * (r * std::sin(a)) + side * (r * (1 - std::cos(a)))); }
  }
  o.push_back(c.back());
  std::vector<V3> q{o[0]}; for (auto& p : o) if (length(p - q.back()) > 0.05) q.push_back(p);
  return q;
}
}  // namespace rl
