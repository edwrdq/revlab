#include "field_metal.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <stdexcept>
#include "rotary.hpp"

namespace rl {
namespace {
// What touches the metal besides the gas. The sinks are the ones of Solve's own wall model (chamber.hpp, cooling()). The films
// are estimates of the size that boiling coolant, splashed oil and sliding rings have; those of piston, head and rotor are then
// scaled, all of a part by one factor, until the part resists heat as much as Solve says it does. So the two agree on how
// hot a wall is, and the elements only add where. The housing keeps its film: Solve's number for it holds the iron side plates too.
constexpr double kCoolant_K = 365, kCoolant_h = 10000;     // W/m2/K
constexpr double kOil_K = 390, kOil_h = 1500;              // underside of a piston
constexpr double kRotorOil_K = 380, kRotorOil_h = 2500;    // oil thrown about inside a rotor
constexpr double kRing_h = 3000, kSkirt_h = 500;           // piston to liner, over the belt with the rings and over the skirt
constexpr double kAir_K = 330, kAir_h = 20;
constexpr double kAtm = 101325;

// Quadrilaterals from patches of curves; corners that meet become one
struct Mesher {
  std::vector<Point> p; std::vector<std::array<int, 4>> q; std::vector<double> t;
  std::map<std::pair<long, long>, int> at;
  int put(Point a) {
    const long x = std::lround(a.x * 1e6), y = std::lround(a.y * 1e6);
    for (long i = x - 1; i <= x + 1; i++) for (long j = y - 1; j <= y + 1; j++) if (auto f = at.find({i, j}); f != at.end()) return f->second;
    p.push_back(a); return at[{x, y}] = int(p.size()) - 1;
  }
  template <class F, class K, class H> void patch(int nx, int ny, F f, K keep, H thick) {
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
      if (!keep(i, j)) continue;
      const Point c[4] = {f(double(i) / nx, double(j) / ny), f(double(i + 1) / nx, double(j) / ny), f(double(i + 1) / nx, double(j + 1) / ny), f(double(i) / nx, double(j + 1) / ny)};
      double A = 0; for (int k = 0; k < 4; k++) A += c[k].x * c[(k + 1) % 4].y - c[(k + 1) % 4].x * c[k].y;
      std::array<int, 4> e; for (int k = 0; k < 4; k++) e[size_t(k)] = put(c[A > 0 ? k : 3 - k]);
      q.push_back(e); t.push_back(thick(Point{(c[0].x + c[1].x + c[2].x + c[3].x) / 4, (c[0].y + c[1].y + c[2].y + c[3].y) / 4}));
    }
  }
  template <class F> void patch(int nx, int ny, F f, double thick = 1) { patch(nx, ny, f, [](int, int) { return true; }, [=](Point) { return thick; }); }
  Fe make(const Metal& m, bool round) { Fe f; f.metal = m; f.round = round; f.thick = t; f.build(p, q); return f; }
};
double lerp(double a, double b, double t) { return a + (b - a) * t; }

// Stress of a part as a sum of cases: s = sum of f_k * unit_k
struct Cases {
  std::vector<std::vector<Stress>> unit;
  int add(const Fe& f, const Load& l) { unit.push_back(f.solve(l)); return int(unit.size()) - 1; }
  std::vector<float> mises(const std::vector<std::pair<int, double>>& mix) const {
    const size_t n = unit[0].size();
    std::vector<float> x(n, 0), y(n, 0), z(n, 0), s(n, 0), out(n);
    for (auto [k, f] : mix) { const auto& u = unit[size_t(k)]; const float g = float(f); for (size_t i = 0; i < n; i++) { x[i] += g * u[i].x; y[i] += g * u[i].y; z[i] += g * u[i].z; s[i] += g * u[i].xy; } }
    for (size_t i = 0; i < n; i++) out[i] = float(von_mises(x[i], y[i], z[i], s[i]));
    return out;
  }
};
// A pin's push in any direction, from solutions for 24 of them
struct Push {
  static constexpr int kN = 24;
  int first = 0;
  void solve(Cases& c, const Fe& f, const std::vector<int>& edges, Point centre, bool hole) {
    first = int(c.unit.size());
    for (int k = 0; k < kN; k++) { const auto p = metal::pin_pressure(f, edges, centre, hole, k * 2 * kPi / kN); Load l; l.pressure = [&](int e) { return p[size_t(e)]; }; c.add(f, l); }
  }
  void mix(std::vector<std::pair<int, double>>& m, Point F) const {
    const double step = 2 * kPi / kN; double a = std::atan2(F.y, F.x); if (a < 0) a += 2 * kPi;
    const int k = std::min(int(a / step), kN - 1); const double A = std::hypot(F.x, F.y), d = a - k * step;
    m.push_back({first + k, A * std::sin(step - d) / std::sin(step)}); m.push_back({first + (k + 1) % kN, A * std::sin(d) / std::sin(step)});
  }
};
Point turned(Point p, double a) { const double c = std::cos(a), s = std::sin(a); return {c * p.x - s * p.y, s * p.x + c * p.y}; }
// Three supports that a balanced part barely leans on: one node fixed, a second against turning
std::function<int(int)> three(const Fe& f, Point a, Point b) {
  auto near = [&](Point q) { int k = 0; double d = 1e9; for (size_t i = 0; i < f.node.size(); i++) { const double e = std::hypot(f.node[i].x - q.x, f.node[i].y - q.y); if (e < d) { d = e; k = int(i); } } return k; };
  const int i = near(a), j = near(b), other = std::fabs(f.node[size_t(i)].x - f.node[size_t(j)].x) > std::fabs(f.node[size_t(i)].y - f.node[size_t(j)].y) ? 2 : 1;
  return [=](int n) { return n == i ? 3 : n == j ? other : 0; };
}
// Heat that films bring in (gas side: `hot`) or take out
void add_heat(const Fe& f, const std::vector<double>& T, const std::function<std::pair<double, double>(int)>& film, const std::function<bool(int)>& hot, MetalField& out) {
  for (int k = 0; k < int(f.edges.size()); k++) {
    const auto [h, Tf] = film(k); if (h <= 0) continue;
    const auto& e = f.edges[size_t(k)]; const Point &a = f.node[size_t(e.a)], &b = f.node[size_t(e.b)];
    const double A = std::hypot(b.x - a.x, b.y - a.y) * (f.round ? kPi * (a.x + b.x) : f.thick[size_t(e.elem)]), Tm = (T[size_t(e.a)] + 4 * T[size_t(e.m)] + T[size_t(e.b)]) / 6, Q = h * A * (Tf - Tm);
    (hot(k) ? out.heat_in_W : out.heat_out_W) += hot(k) ? Q : -Q;
  }
}
// The factor on the films of a part, which `solve` applies, that gives the resistance `want` between the gas side's mean
// temperature and the sink. It falls evenly with the factor's inverse, so a secant finds it at once.
struct Side { double area = 0, mean = 0, heat = 0; };       // m2, K, W
Side gas_side(const Fe& f, const std::vector<double>& T, const std::function<std::pair<double, double>(int)>& film, const std::function<bool(int)>& hot) {
  Side s;
  for (int k = 0; k < int(f.edges.size()); k++) if (hot(k)) {
    const auto [h, Tf] = film(k); const auto& e = f.edges[size_t(k)]; const Point &a = f.node[size_t(e.a)], &b = f.node[size_t(e.b)];
    const double A = std::hypot(b.x - a.x, b.y - a.y) * (f.round ? kPi * (a.x + b.x) : f.thick[size_t(e.elem)]), Tm = (T[size_t(e.a)] + 4 * T[size_t(e.m)] + T[size_t(e.b)]) / 6;
    s.area += A; s.mean += A * Tm; s.heat += h * A * (Tf - Tm);
  }
  s.mean /= s.area; return s;
}
template <class F> void match(double want, double sink, F solve) {  // solve(factor) -> Side
  auto off = [&](double x) { const Side s = solve(std::exp(-x)); return (s.mean - sink) / (s.heat / s.area) - want; };
  double x0 = 0, y0 = off(x0), x1 = y0 > 0 ? -0.3 : 0.3;
  for (int i = 0; i < 12; i++) {
    const double y1 = off(x1); if (std::fabs(y1) < 1e-3 * want || std::fabs(y1 - y0) < 1e-12) return;
    const double x2 = std::clamp(x1 - y1 * (x1 - x0) / (y1 - y0), x1 - 1.5, x1 + 1.5); x0 = x1; y0 = y1; x1 = std::clamp(x2, -3.0, 3.0);
  }
}
double mix_at(const std::vector<double>& v, double s) { s = std::clamp(s, 0.0, double(v.size()) - 1); const size_t i = std::min(size_t(s), v.size() - 2); return lerp(v[i], v[i + 1], s - double(i)); }

// Proportions after Heywood and common practice. Estimates
struct PistonSizes {
  double B, R, r, L, dome, crown, belt, skirt, pin_y, Ri, x0, x1, under, wall, deep, Rh, th, rm, rc; metal::Rod rod;
  static constexpr int rows = 36;  // of the liner
  explicit PistonSizes(const PistonChamber& ch) {
    const CrankGeometry& g = ch.geometry();
    B = g.bore_m; R = B / 2; r = g.stroke_m / 2; L = g.rod_m; dome = ch.shape().dome_height();
    crown = 0.09 * B; belt = 0.30 * B; skirt = 0.62 * B; pin_y = -0.36 * B - std::max(-dome, 0.0); Ri = 0.41 * B; x0 = 0.22 * B; x1 = 0.30 * B; under = std::min(dome, 0.0) - crown;
    wall = 0.07 * B; deep = g.stroke_m + 0.45 * B; Rh = 0.66 * B; th = 0.13 * B;
    rod = metal::rod_size(B, L); rm = 0.32 * B; rc = rod.r_big;
  }
};
struct RodAt { double yp, s, q, phi; };  // height of the wrist pin, place of the crank pin beside the bore's axis, its depth below the wrist pin, lean
RodAt rod_at(const PistonSizes& z, const PistonMesh& mesh, double th) {
  RodAt a; a.yp = mesh.crown(z.R, th / kDeg) + z.pin_y; a.s = z.r * std::sin(th) - mesh.geometry().pin_offset_m; a.q = std::sqrt(z.L * z.L - a.s * a.s); a.phi = std::asin(a.s / z.L); return a;
}
void piston_shapes(const PistonChamber& ch, const PistonMesh& mesh, int n, MetalField& out) {
  const PistonSizes z(ch); const CrankGeometry& g = ch.geometry();
  const double B = z.B, R = z.R, r = z.r, L = z.L, dome = z.dome, belt = z.belt, skirt = z.skirt, pin_y = z.pin_y, Ri = z.Ri, x0 = z.x0, x1 = z.x1, under = z.under, wall = z.wall, deep = z.deep, Rh = z.Rh, th = z.th, rm = z.rm, rc = z.rc;
  const int rows = PistonSizes::rows; const metal::Rod size = z.rod; (void)L;
  // ---- piston: height 0 at the crown's edge; the two bosses as a ring
  auto top = [&](double x) { return dome * (1 - x / R); };
  Mesher mp;
  auto col = [&](double a, double b, int k) { mp.patch(k, 4, [=, &top](double u, double v) { const double x = lerp(a, b, u); return Point{x, lerp(top(x) + under - std::min(dome, 0.0), top(x), v)}; }); };
  col(0, x0, 6); col(x0, x1, 2); col(x1, Ri, 3); col(Ri, R, 3);
  auto low = [=, &top](double x) { return top(x) + under - std::min(dome, 0.0); };
  mp.patch(2, 6, [&](double u, double v) { const double x = lerp(x0, x1, u); return Point{x, lerp(low(x), pin_y, v)}; });
  mp.patch(3, 6, [&](double u, double v) { const double x = lerp(Ri, R, u); return Point{x, lerp(low(x), -belt, v)}; });
  mp.patch(3, 8, [&](double u, double v) { const double in = lerp(Ri, R - 0.05 * B, std::min(1.0, 2.5 * v)); return Point{lerp(in, R, u), lerp(-belt, -skirt, v)}; });
  MetalPart piston; piston.name = "piston"; piston.fe = mp.make(kAluminium, true);
  // ---- liner: height 0 at the deck
  Mesher ml;
  ml.patch(3, rows, [&](double u, double v) { return Point{R + wall * u, -deep * v}; });
  MetalPart liner; liner.name = "liner"; liner.fe = ml.make(kIron, true);
  // ---- head: a cone over the bore and a deck beyond it; ports, valves and jacket left out
  Mesher mh;
  mh.patch(12, 4, [&](double u, double v) { const double x = R * u; return Point{x, mesh.roof(x) + v * th}; });
  mh.patch(4, 4, [&](double u, double v) { return Point{lerp(R, Rh, u), v * th}; });
  MetalPart head; head.name = "head"; head.fe = mh.make(kAluminium, true);
  // ---- rod
  MetalPart rod; rod.name = "rod"; rod.fe = metal::rod(size);
  // ---- crank: one throw across the shaft, both webs as one plate, held in its main bearing
  const double low_y = -std::max(r + 0.25 * B, 1.5 * rm);
  auto half = [&](double y) {
    const double Rp = 1.3 * rc, Rm = 1.25 * rm; double w = 0;
    if (std::fabs(y - r) < Rp) w = std::max(w, std::sqrt(Rp * Rp - (y - r) * (y - r)));
    if (std::fabs(y) < Rm) w = std::max(w, std::sqrt(Rm * Rm - y * y));
    if (y > 0 && y < r) w = std::max(w, lerp(Rm, Rp, y / r) * 0.98);
    if (y < 0) w = std::max(w, std::min(std::sqrt(std::max(low_y * low_y - y * y, 0.0)), Rm - 0.9 * y));  // the counterweight
    return w;
  };
  Mesher mc; const double yt = r + 1.3 * rc * 0.93, yl = low_y * 0.95;
  mc.patch(12, 34, [&](double u, double v) { const double y = lerp(yl, yt, v); return Point{(2 * u - 1) * half(y), y}; }, [](int, int) { return true; },
           [&](Point c) { return 0.40 * B + (std::hypot(c.x, c.y - r) < rc || std::hypot(c.x, c.y) < rm ? 0.28 * B : 0.0); });
  MetalPart crank; crank.name = "crank"; crank.fe = mc.make(kSteel, false);
  for (int k = 0; k < n; k++) {
    const double a = k * 4 * kPi / n; const RodAt q = rod_at(z, mesh, a);
    piston.pose.push_back({0, mesh.crown(R, a / kDeg), 0}); liner.pose.push_back({}); head.pose.push_back({});
    rod.pose.push_back({q.s, q.yp - q.q, q.phi}); crank.pose.push_back({-g.pin_offset_m, q.yp - q.q - r * std::cos(a), -a});
  }
  for (auto* q : {&head, &liner, &piston, &rod, &crank}) out.part.push_back(std::move(*q));
}
void piston_engine(const EngineSpec& s, const PistonChamber& ch, const GasField& gas, double rpm, MetalField& out) {
  const CrankGeometry& g = ch.geometry(); const auto& mesh = static_cast<const PistonMesh&>(*gas.mesh);
  const int n = int(gas.frame.size()), cols = int(gas.h_low.size()), rows = PistonSizes::rows;
  piston_shapes(ch, mesh, n, out);
  MetalPart &head = out.part[0], &liner = out.part[1], &piston = out.part[2], &rod = out.part[3], &crank = out.part[4];
  const PistonSizes z(ch); const metal::Rod size = z.rod;
  const double B = z.B, R = z.R, r = z.r, L = z.L, skirt = z.skirt, pin_y = z.pin_y, x0 = z.x0, x1 = z.x1, wall = z.wall, deep = z.deep, th = z.th, rm = z.rm, rc = z.rc, om = rpm / 60 * 2 * kPi;
  auto top = [&](double x) { return z.dome * (1 - x / R); };
  auto crown_h = [&](const std::vector<double>& v, double x) { const double a = (1 - x / R) * cols / 2 - 0.5, b = (1 + x / R) * cols / 2 - 0.5; return 0.5 * (mix_at(v, a) + mix_at(v, b)); };  // both sides of the axis
  // ---- heat. The piston passes some to the liner where rings and skirt touch it, for the share of the cycle they are there
  const double ring0 = -0.06 * B, ring1 = -0.27 * B;
  auto covered = [&](double y, double a, double b) { int c = 0; for (int k = 0; k < 360; k++) { const double e = mesh.crown(R, 2.0 * k); c += y < e + a && y > e + b; } return c / 360.0; };
  const double Lmax = -deep / rows;
  std::vector<double> share_ring, share_skirt; for (int k = 0; k < 2 * rows; k++) { share_ring.push_back(covered(Lmax * 0.5 * (k + 0.5), ring0, ring1)); share_skirt.push_back(covered(Lmax * 0.5 * (k + 0.5), ring1, -skirt)); }
  const Fe &fp = piston.fe, &fl = liner.fe, &fh = head.fe;
  auto on_crown = [&](const Point& m) { return m.y > top(m.x) - 1e-6 * B - 1e-9 && m.x < R - 1e-9; };
  auto on_side = [&](const Point& m) { return m.x > R - 1e-9; };
  std::vector<double> Tl(size_t(2 * rows), 400), Tr(1, 420), Ts(1, 420);
  double T_belt = 400, T_low = 390, fp_ = 1, fh_ = 1;  // the two factors
  auto film_p = [&](int k) -> std::pair<double, double> {
    const Point m = fp.middle(fp.edges[size_t(k)]);
    if (on_crown(m)) return {crown_h(gas.h_low, m.x), crown_h(gas.T_low, m.x)};
    if (on_side(m)) return m.y > ring0 ? std::pair{0.0, 0.0} : m.y > ring1 ? std::pair{fp_ * kRing_h, T_belt} : std::pair{fp_ * kSkirt_h, T_low};
    return {fp_ * kOil_h, kOil_K};
  };
  auto film_l = [&](int k) -> std::pair<double, double> {
    const Point m = fl.middle(fl.edges[size_t(k)]);
    if (m.x > R + wall - 1e-9) return m.y > -g.stroke_m - 0.1 * B ? std::pair{kCoolant_h, kCoolant_K} : std::pair{100.0, kOil_K};
    if (m.x > R + 1e-9) return {0, 0};
    const size_t c = std::min(size_t(m.y / (0.5 * Lmax)), share_ring.size() - 1);
    const double hg = -m.y < g.stroke_m ? mix_at(gas.h_side, -m.y / g.stroke_m * double(gas.h_side.size()) - 0.5) : 0, Tg = mix_at(gas.T_side, -m.y / g.stroke_m * double(gas.T_side.size()) - 0.5);
    const double hr = fp_ * kRing_h * share_ring[c], hs = fp_ * kSkirt_h * share_skirt[c], h = hg + hr + hs;
    return {h, h > 0 ? (hg * Tg + hr * Tr[0] + hs * Ts[0]) / h : 400};
  };
  auto film_h = [&](int k) -> std::pair<double, double> {
    const Point m = fh.middle(fh.edges[size_t(k)]);
    if (m.x < R && m.y < mesh.roof(m.x) + 0.5 * th) return {crown_h(gas.h_top, m.x), crown_h(gas.T_top, m.x)};
    return m.y > mesh.roof(std::min(m.x, R)) + th - 1e-9 ? std::pair{fh_ * kCoolant_h, kCoolant_K} : std::pair{0.0, 0.0};
  };
  auto hot_p = [&](int k) { return on_crown(fp.middle(fp.edges[size_t(k)])); };
  auto hot_h = [&](int k) { const Point m = fh.middle(fh.edges[size_t(k)]); return m.x < R && m.y < mesh.roof(m.x) + 0.5 * th; };
  auto settle = [&] {
  for (int turn = 0; turn < 6; turn++) {
    piston.T = fp.heat(film_p);
    double a = 0, A = 0, b = 0, C = 0;
    for (size_t i = 0; i < fp.node.size(); i++) if (on_side(fp.node[i])) { const double y = fp.node[i].y; if (y <= ring0 && y >= ring1) { a += piston.T[i]; A++; } else if (y < ring1) { b += piston.T[i]; C++; } }
    Tr[0] = a / A; Ts[0] = b / C;
    liner.T = fl.heat(film_l);
    a = A = b = C = 0;
    for (size_t i = 0; i < fl.node.size(); i++) if (fl.node[i].x < R + 1e-9) { const size_t c = std::min(size_t(fl.node[i].y / (0.5 * Lmax)), share_ring.size() - 1); a += share_ring[c] * liner.T[i]; A += share_ring[c]; b += share_skirt[c] * liner.T[i]; C += share_skirt[c]; }
    T_belt = a / A; T_low = b / C;
  }
  };
  match(ch.cooling(1).m2K_W, ch.cooling(1).K, [&](double f) { fp_ = f; settle(); return gas_side(fp, piston.T, film_p, hot_p); });
  match(ch.cooling(0).m2K_W, ch.cooling(0).K, [&](double f) { fh_ = f; head.T = fh.heat(film_h); return gas_side(fh, head.T, film_h, hot_h); });
  add_heat(fp, piston.T, film_p, hot_p, out);
  add_heat(fh, head.T, film_h, hot_h, out);
  for (size_t i = 0; i < fp.node.size(); i++) if (on_crown(fp.node[i])) out.crown_K = std::max(out.crown_K, piston.T[i]);
  out.liner_K = liner.hottest();
  // ---- loads. Pressures are above that of the surroundings
  Cases cp, cl, ch_;
  piston.fe.hold([&](int i) { const Point& p = fp.node[size_t(i)]; return std::fabs(p.y - pin_y) < 1e-9 && p.x < x1 + 1e-9 && p.x > x0 - 1e-9 ? 2 : 0; });
  { Load l; l.pressure = [&](int k) { const Point m = fp.middle(fp.edges[size_t(k)]); return on_crown(m) || (on_side(m) && m.y > ring0) ? 1.0 : 0.0; }; cp.add(fp, l); }
  { Load l; l.accel = [](const Point&) { return Point{0, 1}; }; cp.add(fp, l); }
  { Load l; l.T = &piston.T; cp.add(fp, l); }
  liner.fe.hold([&](int i) { return fl.node[size_t(i)].y > -1e-9 ? 2 : 0; });
  for (int j = 0; j < rows; j++) { Load l; l.pressure = [&, j](int k) { const Point m = fl.middle(fl.edges[size_t(k)]); return m.x < R + 1e-9 && int(m.y / Lmax) == j ? 1.0 : 0.0; }; cl.add(fl, l); }
  { Load l; l.T = &liner.T; cl.add(fl, l); }
  head.fe.hold([&](int i) { const Point& p = fh.node[size_t(i)]; return p.y < 1e-9 && p.x > R + 0.05 * B ? 2 : 0; });  // the bolts and the block under them
  { Load l; l.pressure = [&](int k) { const Point m = fh.middle(fh.edges[size_t(k)]); return m.x < R && m.y < mesh.roof(m.x) + 0.5 * th ? 1.0 : 0.0; }; ch_.add(fh, l); }
  { Load l; l.T = &head.T; ch_.add(fh, l); }
  // ---- rod
  const Fe& fr = rod.fe; const auto rb = fr.body();
  rod.fe.hold(three(fr, {0, size.R_big}, {0, 0.6 * L}));
  Cases cr; Push small, big;
  small.solve(cr, fr, metal::ring_edges(fr, {0, L}, size.r_small), {0, L}, true); big.solve(cr, fr, metal::ring_edges(fr, {0, 0}, size.r_big), {0, 0}, true);
  const int ax = int(cr.unit.size());
  for (int k = 0; k < 4; k++) { Load l; l.accel = [k](const Point& q) { return k == 0 ? Point{1, 0} : k == 1 ? Point{0, 1} : k == 2 ? Point{-q.y, q.x} : Point{-q.x, -q.y}; }; cr.add(fr, l); }
  // ---- crank
  const Fe& fc = crank.fe;
  crank.fe.hold([&](int i) { return std::hypot(fc.node[size_t(i)].x, fc.node[size_t(i)].y) < 0.6 * rm ? 3 : 0; });
  Cases cc;
  double pin_kg = 0; { for (size_t k = 0; k < fc.elem.size(); k++) { const Point c = fc.centre(int(k)); if (std::hypot(c.x, c.y - r) < rc) { double A = 0; const auto& e = fc.elem[k]; for (int i = 0; i < 4; i++) { const Point &a = fc.node[size_t(e[size_t(i)])], &b = fc.node[size_t(e[size_t((i + 1) % 4)])]; A += 0.5 * (a.x * b.y - b.x * a.y); } pin_kg += A * fc.thick[k] * fc.metal.rho_kg_m3; } } }
  for (int d = 0; d < 2; d++) { Load l; l.accel = [&, d](const Point& q) { return std::hypot(q.x, q.y - r) < rc ? Point{d ? 0 : -1 / pin_kg, d ? -1 / pin_kg : 0} : Point{}; }; cc.add(fc, l); }  // the rod's push, spread over the pin
  { Load l; l.accel = [](const Point& q) { return Point{-q.x, -q.y}; }; cc.add(fc, l); }
  // ---- through the cycle
  auto at = [&](double a) { return rod_at(z, mesh, a); };
  const double piston_kg = std::max(s.recip_kg - rb.kg * rb.c.y / L, 0.3 * s.recip_kg);
  const double step = 4 * kPi / n;
  for (int k = 0; k < n; k++) {
    const double th = k * step, d = 0.004, p = gas.at(th / kDeg).p - kAtm;
    const RodAt a = at(th), b = at(th - d), c = at(th + d);
    auto dd = [&](double x, double y, double z) { return (x - 2 * y + z) / (d * d) * om * om; };
    const double w = (c.phi - b.phi) / (2 * d) * om, al = dd(b.phi, a.phi, c.phi), acc = dd(b.yp, a.yp, c.yp);
    piston.mises.push_back(cp.mises({{0, p}, {1, acc}, {2, 1.0}}));
    std::vector<std::pair<int, double>> m; const double edge = mesh.crown(R, th / kDeg) + ring0;
    for (int j = 0; j < rows; j++) { const double part = std::clamp((j * Lmax - edge) / -Lmax, 0.0, 1.0); if (part > 0) m.push_back({j, p * part}); }
    m.push_back({rows, 1.0}); liner.mises.push_back(cl.mises(m));
    head.mises.push_back(ch_.mises({{0, p}, {1, 1.0}}));
    // forces on the rod in its own frame: the pin's push along the bore is known, the rest follows from the rod's motion
    const Point aO = turned({-r * om * om * std::sin(th), -r * om * om * std::cos(th)}, -a.phi);
    const double M = rb.kg * (rb.c.x * aO.y - rb.c.y * aO.x) + rb.I * al, Fy = -(p * g.area() + piston_kg * acc);
    Point Fs; Fs.x = -M / L; Fs.y = (Fy - std::sin(a.phi) * Fs.x) / std::cos(a.phi);
    const Point Fb{rb.kg * (aO.x - al * rb.c.y - w * w * rb.c.x) - Fs.x, rb.kg * (aO.y + al * rb.c.x - w * w * rb.c.y) - Fs.y};
    m = {{ax, aO.x}, {ax + 1, aO.y}, {ax + 2, al}, {ax + 3, w * w}}; small.mix(m, Fs); big.mix(m, Fb);
    rod.mises.push_back(cr.mises(m));
    const Point onto = turned({-Fb.x, -Fb.y}, a.phi + th);  // to the world, then to the crank
    crank.mises.push_back(cc.mises({{0, onto.x}, {1, onto.y}, {2, om * om}}));
  }
  rod.T.assign(fr.node.size(), 380); crank.T.assign(fc.node.size(), 370);  // estimates: they stand in oil and see no gas
}

struct RotorSizes {
  double R, bearing, journal, skin, t1, t2, t3; std::vector<double> rad;  // rad: of the flanks, every 10 / 3 degrees
  explicit RotorSizes(const RotorGeometry& g) {
    R = g.R_m; bearing = 0.355 * R; journal = 0.205 * R;  // 13B: 74 mm rotor bearing and 43 mm main journal at R = 105 mm
    skin = 0.085 * R; t1 = 0.09 * R; t2 = 0.14 * R; t3 = 0.075 * R;
    for (auto& p : g.rotor_shape(36)) rad.push_back(std::hypot(p.x, p.y));
  }
};
void rotary_shapes(const RotorGeometry& g, int n, MetalField& out) {
  const RotorSizes z(g); const double R = z.R, bearing = z.bearing, journal = z.journal, skin = z.skin, t1 = z.t1, t2 = z.t2, t3 = z.t3; const std::vector<double>& rad = z.rad;
  // ---- rotor: hub, ribs, skin and solid tips. The proportions are read off pictures of a 13B rotor. Estimates
  const double hub = bearing + 0.09 * R;
  Mesher mr;
  mr.patch(108, 7, [&](double u, double v) {
    const int i = int(std::lround(u * 108)) % 108, j = int(std::lround(v * 7)); const double a = u * 2 * kPi, o = rad[size_t(i)], in = o - skin;
    const double x = j <= 2 ? lerp(bearing, hub, j / 2.0) : j <= 5 ? lerp(hub, in, (j - 2) / 3.0) : lerp(in, o, (j - 5) / 2.0);
    return Point{x * std::cos(a), x * std::sin(a)};
  }, [](int i, int j) { const int c = i % 36; return j < 2 || j >= 5 || c < 2 || c >= 34 || c == 11 || c == 12 || c == 23 || c == 24; }, [&](Point) { return g.b_m; });
  MetalPart rotor; rotor.name = "rotor"; rotor.fe = mr.make(kIron, false);
  // ---- housing: a wall, coolant between ribs, an outer wall. Holes of ports and plugs left out
  const int around = 120;
  Mesher mw;
  mw.patch(around, 8, [&](double u, double v) {
    const double a = 2 * kPi * std::lround(u * around) / around, e = 1e-5; const Point p = g.housing(a), f = g.housing(a + e), b = g.housing(a - e);
    const double tx = f.x - b.x, ty = f.y - b.y, l = std::hypot(tx, ty); const int j = int(std::lround(v * 8));
    const double d = j <= 3 ? t1 * j / 3 : j <= 6 ? t1 + t2 * (j - 3) / 3 : t1 + t2 + t3 * (j - 6) / 2;
    return Point{p.x + d * ty / l, p.y - d * tx / l};
  }, [](int i, int j) { return j < 3 || j >= 6 || i % 6 == 0; }, [&](Point) { return g.b_m; });
  MetalPart house; house.name = "housing"; house.fe = mw.make(kAluminium, false);
  // ---- shaft: the lobe across the shaft, with an oil hole along it, held where the main journal is
  Mesher ms; const double hole = 0.057 * R;
  ms.patch(48, 12, [&](double u, double v) {
    const double a = 2 * kPi * std::lround(u * 48) / 48, c = std::cos(a), s = std::sin(a), b = g.e_m * s, out_r = b + std::sqrt(b * b + bearing * bearing - g.e_m * g.e_m), x = v <= 0.5 ? lerp(hole, journal, 2 * v) : lerp(journal, out_r, 2 * v - 1);
    return Point{x * c, x * s};
  }, [](int, int) { return true; }, [&](Point) { return 0.75 * g.b_m; });
  MetalPart shaft; shaft.name = "shaft"; shaft.fe = ms.make(kSteel, false);
  for (int k = 0; k < n; k++) { const double th = 1080.0 * k / n * kDeg - 3 * kPi; const Point c = g.centre(th); rotor.pose.push_back({c.x, c.y, g.rotor_angle(th)}); house.pose.push_back({}); shaft.pose.push_back({0, 0, th}); }
  for (auto* q : {&house, &rotor, &shaft}) out.part.push_back(std::move(*q));
}
void rotary_engine(const RotorChamber& ch, const GasField& gas, double rpm, MetalField& out) {
  const RotorGeometry& g = ch.geometry();
  const int n = int(gas.frame.size()), cols = int(gas.h_low.size());
  rotary_shapes(g, n, out);
  MetalPart &house = out.part[0], &rotor = out.part[1], &shaft = out.part[2];
  const RotorSizes z(g); const double R = z.R, bearing = z.bearing, journal = z.journal, skin = z.skin, t1 = z.t1, t2 = z.t2, t3 = z.t3, om = rpm / 60 * 2 * kPi, third = 2 * kPi / 3; const std::vector<double>& rad = z.rad;
  const Fe &fr = rotor.fe, &fw = house.fe;
  // Edges by where they lie: 0 gas side, 1 inside, 2 outside or bearing
  std::vector<int> kind_r, kind_w; std::vector<double> dir_r, dir_w;
  for (auto& e : fr.edges) {
    const Point m = fr.middle(e); double a = std::atan2(m.y, m.x); if (a < 0) a += 2 * kPi; dir_r.push_back(a);
    const double x = a / (2 * kPi) * 108; const int i = int(x) % 108; const double o = lerp(rad[size_t(i)], rad[size_t((i + 1) % 108)], x - int(x)), d = std::hypot(m.x, m.y);
    kind_r.push_back(d > o - 0.2 * skin ? 0 : d < bearing + 0.01 * R ? 2 : 1);
  }
  for (auto& e : fw.edges) {
    const Point m = fw.middle(e); double a = std::atan2(m.y, m.x); if (a < 0) a += 2 * kPi; dir_w.push_back(a);
    double d = 1e9; for (int k = 0; k < 720; k++) { const Point p = g.housing(k * kPi / 360); d = std::min(d, std::hypot(p.x - m.x, p.y - m.y)); }
    kind_w.push_back(d < 0.3 * t1 ? 0 : d > t1 + t2 + 0.9 * t3 ? 2 : 1);
  }
  double fr_ = 1;
  auto film_r = [&](int k) -> std::pair<double, double> {
    if (kind_r[size_t(k)]) return {fr_ * kRotorOil_h, kRotorOil_K};
    const double psi = std::fmod(dir_r[size_t(k)], third), i = cols * (1 - (psi - RotorMesh::kEnd) / (third - 2 * RotorMesh::kEnd)) - 0.5;
    return {mix_at(gas.h_low, i), mix_at(gas.T_low, i)};
  };
  auto film_w = [&](int k) -> std::pair<double, double> {
    if (kind_w[size_t(k)] == 1) return {kCoolant_h, kCoolant_K};
    if (kind_w[size_t(k)] == 2) return {kAir_h, kAir_K};
    const size_t i = std::min(size_t(dir_w[size_t(k)] / (2 * kPi) * GasField::kAround), size_t(GasField::kAround - 1));
    return {3 * gas.h_top[i], gas.T_top[i]};  // three chambers pass by in a cycle, the field is one of them
  };
  match(ch.cooling(1).m2K_W, ch.cooling(1).K, [&](double f) { fr_ = f; rotor.T = fr.heat(film_r); return gas_side(fr, rotor.T, film_r, [&](int k) { return kind_r[size_t(k)] == 0; }); });
  house.T = fw.heat(film_w);
  add_heat(fr, rotor.T, film_r, [&](int k) { return kind_r[size_t(k)] == 0; }, out); add_heat(fw, house.T, film_w, [&](int k) { return kind_w[size_t(k)] == 0; }, out);
  out.crown_K = rotor.hottest(); out.liner_K = house.hottest();
  // ---- unit loads
  Cases cr, cw, cs; Push push, lobe;
  rotor.fe.hold(three(fr, {bearing, 0}, {-bearing, 0}));
  for (int f = 0; f < 3; f++) { Load l; l.pressure = [&, f](int k) { return kind_r[size_t(k)] == 0 && int(dir_r[size_t(k)] / third) == f ? 1.0 : 0.0; }; cr.add(fr, l); }
  { Load l; l.accel = [](const Point&) { return Point{1, 0}; }; cr.add(fr, l); }
  { Load l; l.accel = [](const Point&) { return Point{0, 1}; }; cr.add(fr, l); }
  { Load l; l.accel = [](const Point& q) { return Point{-q.x, -q.y}; }; cr.add(fr, l); }
  { Load l; l.T = &rotor.T; cr.add(fr, l); }
  push.solve(cr, fr, metal::ring_edges(fr, {0, 0}, bearing), {0, 0}, true);
  constexpr int kBands = 60;
  house.fe.hold([](int) { return 0; }, [&](int k) { return kind_w[size_t(k)] == 2 ? 2e10 : 0.0; });  // the bolts and plates that hold the stack. Estimate
  for (int f = 0; f < kBands; f++) { Load l; l.pressure = [&, f](int k) { return kind_w[size_t(k)] == 0 && int(dir_w[size_t(k)] / (2 * kPi) * kBands) == f ? 1.0 : 0.0; }; cw.add(fw, l); }
  { Load l; l.T = &house.T; cw.add(fw, l); }
  // ---- shaft
  const Fe& fs = shaft.fe;
  shaft.fe.hold([&](int i) { return std::hypot(fs.node[size_t(i)].x, fs.node[size_t(i)].y) < 0.6 * journal ? 3 : 0; });
  { Load l; l.accel = [](const Point& q) { return Point{-q.x, -q.y}; }; cs.add(fs, l); }
  lobe.solve(cs, fs, metal::ring_edges(fs, {0, g.e_m}, bearing), {0, g.e_m}, false);
  Point flank[3];  // N per Pa on each flank
  for (size_t k = 0; k < fr.edges.size(); k++) if (kind_r[k] == 0) { const auto& e = fr.edges[k]; const Point &a = fr.node[size_t(e.a)], &b = fr.node[size_t(e.b)]; Point& F = flank[int(dir_r[k] / third)]; F.x -= g.b_m * (b.y - a.y); F.y += g.b_m * (b.x - a.x); }
  const auto body = fr.body();
  for (int k = 0; k < n; k++) {
    const double deg = 1080.0 * k / n, th = deg * kDeg - 3 * kPi, turn = g.rotor_angle(th); const Point c = g.centre(th);
    double p[3]; for (int f = 0; f < 3; f++) p[f] = gas.at(std::fmod(deg + 360 * f, 1080)).p - kAtm;
    const Point a = turned({-om * om * c.x, -om * om * c.y}, -turn);
    Point F{body.kg * a.x, body.kg * a.y}; for (int f = 0; f < 3; f++) { F.x -= p[f] * flank[f].x; F.y -= p[f] * flank[f].y; }
    std::vector<std::pair<int, double>> m{{0, p[0]}, {1, p[1]}, {2, p[2]}, {3, a.x}, {4, a.y}, {5, om * om / 9}, {6, 1.0}};
    push.mix(m, F); rotor.mises.push_back(cr.mises(m));
    m.clear();
    for (int f = 0; f < kBands; f++) {  // which chamber is there
      const double d = (f + 0.5) * 2 * kPi / kBands; double best = -1; int who = 0;
      for (int q = 0; q < 3; q++) { const Point x = g.apex(th, q), y = g.apex(th, (q + 1) % 3); const double u = std::atan2(x.y, x.x); double span = std::atan2(y.y, y.x) - u, at = d - u; while (span < 0) span += 2 * kPi; while (at < 0) at += 2 * kPi; while (at >= 2 * kPi) at -= 2 * kPi; if (at < span && span - at > best) { best = span - at; who = q; } }
      m.push_back({f, p[who]});
    }
    m.push_back({kBands, 1.0}); house.mises.push_back(cw.mises(m));
    const Point onto = turned({-F.x, -F.y}, turn - th);
    m = {{0, om * om}}; lobe.mix(m, onto); shaft.mises.push_back(cs.mises(m));
  }
  shaft.T.assign(fs.node.size(), 380);
}
}  // namespace

double MetalPart::peak() const { float m = 0; for (auto& f : mises) for (float x : f) m = std::max(m, x); return m; }
double MetalPart::hottest() const { return *std::max_element(T.begin(), T.end()); }
double MetalPart::coolest() const { return *std::min_element(T.begin(), T.end()); }

namespace metal {
// K20A2: 22 mm wrist pin, 45 mm journal, 86 mm bore. The rest in the proportions of common steel rods. Estimates
Rod rod_size(double B, double L) {
  Rod r; r.L = L; r.r_small = 0.128 * B; r.R_small = 0.186 * B; r.r_big = 0.262 * B; r.R_big = 0.345 * B;
  const double q = std::min(1.0, 0.8 * L / (r.R_small + r.R_big));  // a rod too short for its bore gets smaller ends
  r.r_small *= q; r.R_small *= q; r.r_big *= q; r.R_big *= q;
  r.w_small = 0.21 * B * q; r.w_big = 0.29 * B * q; r.t_shank = 0.085 * B; r.t_small = 0.24 * B; r.t_big = 0.24 * B;
  return r;
}
Fe rod(const Rod& r) {
  Mesher m; const int across = 6;
  // each end: a ring whose nodes meet those of the shank over the arc where it joins
  auto end = [&](Point c, double in, double out, double w, double toward, double t) {
    const double half = std::asin(0.5 * w / out);
    m.patch(across, 4, [=](double u, double v) { const double a = toward + half * (1 - 2 * u), x = lerp(in, out, v); return Point{c.x + x * std::cos(a), c.y + x * std::sin(a)}; }, t);
    m.patch(28, 4, [=](double u, double v) { const double a = toward + half + (2 * kPi - 2 * half) * u, x = lerp(in, out, v); return Point{c.x + x * std::cos(a), c.y + x * std::sin(a)}; }, t);
    return half;
  };
  const double a = end({0, 0}, r.r_big, r.R_big, r.w_big, kPi / 2, r.t_big), b = end({0, r.L}, r.r_small, r.R_small, r.w_small, -kPi / 2, r.t_small);
  m.patch(across, 16, [&](double u, double v) {
    const double p = kPi / 2 + a * (1 - 2 * u), q = -kPi / 2 - b * (1 - 2 * u);
    return Point{lerp(r.R_big * std::cos(p), r.R_small * std::cos(q), v), lerp(r.R_big * std::sin(p), r.L + r.R_small * std::sin(q), v)};
  }, r.t_shank);
  return m.make(kSteel, false);
}
std::vector<int> ring_edges(const Fe& f, Point c, double radius) {
  std::vector<int> o;
  for (int k = 0; k < int(f.edges.size()); k++) { const auto& e = f.edges[size_t(k)]; bool on = true; for (int i : {e.a, e.b}) on = on && std::fabs(std::hypot(f.node[size_t(i)].x - c.x, f.node[size_t(i)].y - c.y) - radius) < 2e-3 * radius; if (on) o.push_back(k); }
  if (o.empty()) throw std::runtime_error("a metal part has lost its bearing");
  return o;
}
std::vector<double> pin_pressure(const Fe& f, const std::vector<int>& edges, Point c, bool hole, double d) {
  std::vector<double> p(f.edges.size(), 0); double F = 0;
  for (int k : edges) {
    const auto& e = f.edges[size_t(k)]; const Point m = f.middle(e), &a = f.node[size_t(e.a)], &b = f.node[size_t(e.b)];
    const double x = std::cos(std::atan2(m.y - c.y, m.x - c.x) - d) * (hole ? 1 : -1);
    if (x <= 0) continue;
    p[size_t(k)] = x; F += x * f.thick[size_t(e.elem)] * (-(b.y - a.y) * std::cos(d) + (b.x - a.x) * std::sin(d));
  }
  for (double& x : p) x /= F;
  return p;
}
}  // namespace metal

MetalField metal_shapes(const WorkingChamber& ch, const SectionMesh& mesh, int frames) {
  MetalField out;
  if (const auto* r = dynamic_cast<const RotorChamber*>(&ch)) rotary_shapes(r->geometry(), frames, out);
  else piston_shapes(static_cast<const PistonChamber&>(ch), static_cast<const PistonMesh&>(mesh), frames, out);
  return out;
}
MetalField solve_metal(const EngineSpec& s, const WorkingChamber& ch, const GasField& gas, double rpm) {
  const auto t0 = std::chrono::steady_clock::now();
  MetalField out;
  if (const auto* r = dynamic_cast<const RotorChamber*>(&ch)) rotary_engine(*r, gas, rpm, out);
  else piston_engine(s, static_cast<const PistonChamber&>(ch), gas, rpm, out);
  out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  return out;
}
}  // namespace rl
