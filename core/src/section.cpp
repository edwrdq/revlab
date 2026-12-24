#include "section.hpp"
#include <algorithm>
#include <cmath>
#include "rotary.hpp"

namespace rl {
namespace {
constexpr uint32_t kBand[9] = {0x0018ff, 0x0090ff, 0x00e0ff, 0x00f0a0, 0x10e010, 0xa8f000, 0xffee00, 0xff9000, 0xff1000};
constexpr uint8_t kGrey = 10, kGreyEdge = 11, kDark = 20;  // kDark + band: its mesh lines
constexpr double kLevelT[10] = {300, 380, 460, 560, 700, 900, 1200, 1600, 2100, 2550};
double round_up(double v) {  // to a number that nine steps divide well
  if (!(v > 0)) return 9;
  const double p = std::pow(10, std::floor(std::log10(v)));
  for (double m : {0.9, 1.35, 1.8, 2.25, 2.7, 3.6, 4.5, 5.4, 6.3, 7.2, 9.0, 13.5}) if (m * p >= v) return m * p;
  return 18 * p;
}
struct To {                                      // metres of one unit to pixels
  float ox, oy, k, flip;
  P2 operator()(double x, double y) const { return {ox + float(x) * k, oy - float(y) * k * flip}; }
};
}  // namespace

SectionShape::SectionShape(const EngineSpec& s) : spec(s), chamber(make_chamber(s)) {
  if (const auto* r = dynamic_cast<const RotorChamber*>(chamber.get())) mesh = std::make_shared<RotorMesh>(r->geometry());
  else mesh = std::make_shared<PistonMesh>(static_cast<const PistonChamber&>(*chamber));
  const GasOptions g = field_mesh(s, 6000); nx = g.nx; ny = g.ny;
  const int cycle = int(mesh->cycle_deg);
  metal = metal_shapes(*chamber, *mesh, cycle);
  fire_deg = s.firing_angles_deg();
  const int n = units();
  if (s.rotary()) { place.resize(size_t(n)); for (int i = 0; i < n; i++) place[size_t(i)] = {0, i, false}; cols = n; }
  else {
    const bool two = s.layout != Layout::Inline;
    int count[2] = {0, 0};
    for (int i = 0; i < n; i++) { const int b = two ? s.bank[size_t(i)] : 0; place.push_back({b, count[b]++, b == 1}); }
    rows = two ? 2 : 1; cols = std::max(count[0], count[1]);
  }
  for (auto& p : metal.part) for (int k = 0; k < cycle; k += 15) {
    const auto& q = p.pose[size_t(k)]; const double c = std::cos(q.turn), sn = std::sin(q.turn);
    for (auto& v : p.fe.node) for (int m = 0; m < (p.fe.round ? 2 : 1); m++) {
      const double x = m ? -v.x : v.x, X = q.x + c * x - sn * v.y, Y = q.y + sn * x + c * v.y;
      half = std::max(half, float(std::fabs(X)) * (p.name == "crank" ? 0.88f : 1.02f)); top = std::max(top, float(Y)); bottom = std::min(bottom, float(Y));
    }
  }
}
double SectionShape::local_deg(int c, double deg) const {
  const double cycle = mesh->cycle_deg, a = std::fmod(deg - fire_deg[size_t(c)], cycle);
  return a < 0 ? a + cycle : a;
}

void draw_section(Frame& f, const SectionScene& s, SectionNotes& n) {
  n = {};
  f.color(0, 0); f.color(kGrey, 0x38424c); f.color(kGreyEdge, 0x8fa0ae); f.color(12, 0xffffff);
  for (int i = 0; i < 9; i++) { f.color(1 + i, kBand[i]); f.color(kDark + 1 + i, uint32_t(0.4 * (kBand[i] >> 16)) << 16 | uint32_t(0.4 * (kBand[i] >> 8 & 255)) << 8 | uint32_t(0.4 * (kBand[i] & 255))); }
  f.clear(0);
  if (!s.shape) return;
  const SectionShape& e = *s.shape; const EngineSpec& sp = e.spec; const bool rot = sp.rotary();
  const Field* fd = s.field.get(); const ZoneCycle* z = s.zones && s.zones->at.size() == size_t(sp.cylinders * ZoneCycle::kBins) ? s.zones.get() : nullptr;
  static const char* names[] = {"Temperature", "Pressure", "Velocity", "Stress", "Solid model"}; static const char* units[] = {"K", "bar", "m/s", "MPa", ""};
  n.name = names[int(s.plot)]; n.unit = units[int(s.plot)];

  // ---- levels ----
  double z_top = 0;
  if (z) for (auto& a : z->at) z_top = std::max(z_top, double(s.plot == Plot::Pressure ? a.p_bar : a.T_b));
  if (s.plot == Plot::Temperature) {
    std::copy(kLevelT, kLevelT + 10, n.level);
    const double top = fd ? fd->T_top : z_top;
    if (top > n.level[9]) n.level[9] = std::ceil(top / 50) * 50;
    n.has_scale = fd || z;
  } else {
    const double top = s.plot == Plot::Pressure ? (fd ? fd->p_top * 1e-5 : z_top) : !fd ? 0 : s.plot == Plot::Velocity ? fd->v_top : fd->stress_top * 1e-6;
    const double hi = round_up(top);
    for (int i = 0; i < 10; i++) n.level[i] = hi * i / 9;
    n.has_scale = top > 0;
  }
  auto band = [&](double v) { int i = 0; while (i < 8 && v >= n.level[i + 1]) i++; return uint8_t(1 + i); };
  double lo = 1e30, hi = -1e30;
  auto colour = [&](double v) { if (!(v == v)) return kGrey; lo = std::min(lo, v); hi = std::max(hi, v); return band(v); };

  // ---- where everything goes: the column at the left is for the legend ----
  const bool one = s.show > 0 && s.show <= e.units(), two = !one && e.rows == 2;
  int cols = one ? 1 : e.cols, rows = 1;
  const float W = float(f.w) - 118 - 14, H = float(f.h) - (two && !rot ? 96 : 74), wide = 2.12f * e.half, tall = e.top - e.bottom, up = two ? 2 * e.top - 2 * float(rot ? 0 : e.metal.part.back().pose[0].y) : tall;
  if (rot && !one) { float best = 0; for (int r = 1; r <= e.units(); r++) { const int c = (e.units() + r - 1) / r; const float k = std::min(W / (float(c) * wide), H / (float(r) * tall * 1.06f)); if (k > best * 1.05f) { best = k; rows = r; cols = c; } } }
  const float k = std::min(W / (float(cols) * wide), H / (float(rows) * up * (rot ? 1.06f : 1))), pitch = k * wide;
  const float x0 = 118 + W / 2 - pitch * float(cols - 1) / 2, y0 = 40;
  const float crank = rot ? 0 : float(e.metal.part.back().pose[0].y);  // height of the crank, below the deck
  auto to = [&](int unit) {
    const auto p = one ? SectionShape::Place{} : rot ? SectionShape::Place{unit / cols, unit % cols, false} : e.place[size_t(unit)];
    const float ox = x0 + float(p.col) * pitch;
    if (rot) { const float step = k * tall * 1.06f; return To{ox, y0 + (H - step * float(rows)) / 2 + step * (float(p.row) + 0.5f) + k * (e.top + e.bottom) / 2, k, 1}; }
    if (!two) return To{ox, y0 + (H - tall * k) / 2 + e.top * k, k, 1};
    const float mid = y0 + H / 2;  // both banks share the crank
    return p.flip ? To{ox, mid - crank * k, k, -1} : To{ox, mid + crank * k, k, 1};
  };

  const int N = fd ? fd->gas.frame[0].nx : e.nx, M = fd ? fd->gas.frame[0].ny : e.ny;
  bool coarse = false;
  std::vector<double> X, Y; std::vector<P2> pt; std::vector<P2> corner;
  // ---- gas of one chamber ----
  auto gas = [&](int c, const To& T) {
    const double deg = e.local_deg(c, s.deg), cycle = e.mesh->cycle_deg;
    const GasFrame* g = nullptr;
    if (fd) g = &fd->gas.frame[size_t(std::lround(deg / cycle * double(fd->gas.frame.size()))) % fd->gas.frame.size()];
    const int nx = N, ny = g ? g->ny : M, w = nx + 1;  // rows double when the chamber is tall
    X.resize(size_t(w * (ny + 1))); Y.resize(X.size()); pt.resize(X.size());
    e.mesh->nodes(deg, nx, ny, X.data(), Y.data());
    for (size_t i = 0; i < X.size(); i++) pt[i] = T(X[i], Y[i]);
    auto at = [&](int i, int j) { return pt[size_t(j * w + i)]; };
    // values of the cells
    std::vector<uint8_t> col(size_t(nx * ny), s.plot == Plot::Velocity && g ? 0 : kGrey);  // arrows stand on black
    if (s.plot == Plot::Stress || (s.plot == Plot::Velocity)) { /* no colour of its own */ }
    else if (g) for (size_t i = 0; i < col.size(); i++) col[i] = colour(s.plot == Plot::Temperature ? double(g->T[i]) : double(g->p[i]) * 1e-5);
    else if (z) {
      const auto a = z->get(c, deg / cycle);
      if (s.plot == Plot::Pressure) std::fill(col.begin(), col.end(), colour(a.p_bar));
      else if (a.burned <= 0.001f || a.burned >= 0.999f) std::fill(col.begin(), col.end(), colour(a.burned <= 0.001f ? a.T_u : a.T_b));
      else {  // the zone behind the flame: the cells nearest to a plug, until they hold its share of the volume
        std::vector<std::pair<float, int>> d(col.size()); std::vector<double> vol(col.size()); double all = 0;
        std::vector<Point> plug;
        if (rot) for (int q : {0, 1}) { if (q ? sp.trailing_plug : sp.leading_plug) plug.push_back(static_cast<const RotorMesh&>(*e.mesh).geometry().housing(RotorChamber::plug_angle(q))); }
        else plug.push_back({0, static_cast<const PistonMesh&>(*e.mesh).roof(0)});
        for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
          const size_t A = size_t(j * w + i), B = A + 1, C = A + size_t(w) + 1, D = A + size_t(w), q = size_t(j * nx + i);
          const double cx = 0.25 * (X[A] + X[B] + X[C] + X[D]), cy = 0.25 * (Y[A] + Y[B] + Y[C] + Y[D]);
          vol[q] = 0.5 * std::fabs((X[C] - X[A]) * (Y[D] - Y[B]) - (X[D] - X[B]) * (Y[C] - Y[A])) * e.mesh->depth(cx); all += vol[q];
          double r = 1e9; for (auto& p : plug) r = std::min(r, std::hypot(cx - p.x, cy - p.y));
          d[q] = {float(r), int(q)};
        }
        std::sort(d.begin(), d.end());
        double sum = 0; const uint8_t cb = colour(a.T_b), cu = colour(a.T_u);
        for (auto& [r, q] : d) { col[size_t(q)] = sum < a.burned * all ? cb : cu; sum += vol[size_t(q)]; }
      }
    }
    // mesh lines closer than 4 pixels would hide the colours: then only every second or fourth is drawn, and the picture says so
    const float cw = std::hypot(at(nx, 0).x - at(0, 0).x, at(nx, 0).y - at(0, 0).y) / float(nx), ch = std::hypot(at(nx / 2, ny).x - at(nx / 2, 0).x, at(nx / 2, ny).y - at(nx / 2, 0).y) / float(ny);
    int si = 1, sj = 1; while (cw * float(si) < 4.5f && si < nx / 4) si *= 2; while (ch * float(sj) < 4.5f && sj < ny) sj *= 2;
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; ) {  // neighbours of one colour in a row are one stretch
      const uint8_t q = col[size_t(j * nx + i)]; int m = i + 1; while (m < nx && col[size_t(j * nx + m)] == q) m++;
      for (int a = i; a < m; a++) f.quad(at(a, j), at(a + 1, j), at(a + 1, j + 1), at(a, j + 1), q);
      i = m;
    }
    if (s.mesh && !(s.plot == Plot::Velocity && g)) {
      if (si > 1 || sj > 1) coarse = true;
      auto edge = [&](int i, int j) { const uint8_t q = col[size_t(std::min(j, ny - 1) * nx + std::min(i, nx - 1))]; return q == kGrey ? kGreyEdge : uint8_t(kDark + q); };
      for (int j = 0; j <= ny; j += sj) for (int i = 0; i < nx; i++) f.line(at(i, j), at(i + 1, j), edge(i, j));
      for (int i = 0; i <= nx; i += si) for (int j = 0; j < ny; j++) f.line(at(i, j), at(i, j + 1), edge(i, j));
    }
    if (s.plot == Plot::Velocity && g) {
      const int ai = std::max(1, int(std::ceil(15 / cw))), aj = std::max(1, int(std::ceil(15 / std::max(ch, 0.5f)))); const float vt = float(n.level[9]);
      for (int j = std::min(aj, ny) / 2; j < ny; j += aj) for (int i = ai / 2; i < nx; i += ai) {
        const size_t q = size_t(j * nx + i); const float u = g->u[q], v = g->v[q] * T.flip, sp2 = std::hypot(u, v);
        const uint8_t c2 = colour(sp2);
        const P2 a = at(i, j), b = at(i + 1, j + 1), m{(a.x + b.x) / 2, (a.y + b.y) / 2}; const float len = 9 + 16 * std::min(1.f, sp2 / vt), ux = sp2 > 0 ? u / sp2 : 0, uy = sp2 > 0 ? -v / sp2 : 0;
        const P2 t{m.x + ux * len, m.y + uy * len}; const float h = 3 + 0.12f * len;
        const P2 l{t.x - h * (0.88f * ux - 0.48f * uy), t.y - h * (0.88f * uy + 0.48f * ux)}, r{t.x - h * (0.88f * ux + 0.48f * uy), t.y - h * (0.88f * uy - 0.48f * ux)};
        for (float d : {0.f, 1.f}) { const float dx = std::fabs(ux) > std::fabs(uy) ? 0 : d, dy = d - dx; f.line({m.x + dx, m.y + dy}, {t.x + dx, t.y + dy}, c2); f.line({t.x + dx, t.y + dy}, {l.x + dx, l.y + dy}, c2); f.line({t.x + dx, t.y + dy}, {r.x + dx, r.y + dy}, c2); }
      }
    }
    // the outline
    for (int i = 0; i < nx; i++) f.line(at(i, ny), at(i + 1, ny), 0);
  };
  // ---- one metal part. Its loads and temperatures belong to chamber c ----
  auto part = [&](size_t ip, int c, const To& T) {
    const MetalPart& p = e.metal.part[ip];
    const double deg = e.local_deg(c, s.deg); const auto& q = p.pose[size_t(deg) % p.pose.size()]; const auto& q2 = p.pose[(size_t(deg) + 1) % p.pose.size()];
    const double t = deg - std::floor(deg); double dt = q2.turn - q.turn; if (std::fabs(dt) > 1) dt = 0;
    const double px = q.x + t * (q2.x - q.x), py = q.y + t * (q2.y - q.y), turn = q.turn + t * dt, cs = std::cos(turn), sn = std::sin(turn);
    const MetalPart* sol = fd ? fd->metal.find(p.name) : nullptr;
    const std::vector<float>* mises = sol && s.plot == Plot::Stress ? &sol->mises[size_t(std::lround(deg / e.mesh->cycle_deg * double(sol->mises.size()))) % sol->mises.size()] : nullptr;
    double flat = NAN;
    const bool hot_cool = rot && p.name == "housing" && s.plot == Plot::Temperature && !sol && z;  // Solve knows its hot half, plugs to exhaust, and its cool half
    if (s.plot == Plot::Temperature && !sol && z) {  // walls of the zone model: head, piston, liner; of a rotary: rotor, hot and cool half of the housing
      const Walls& w = z->wall[size_t(c)];
      if (rot) flat = p.name == "rotor" ? w.K[1] : NAN; else flat = p.name == "head" ? w.K[0] : p.name == "piston" ? w.K[1] : p.name == "liner" ? w.K[2] : NAN;
    }
    corner.resize(p.fe.node.size());
    for (int m = 0; m < (p.fe.round ? 2 : 1); m++) {
      for (size_t i = 0; i < corner.size(); i++) { const double x = m ? -p.fe.node[i].x : p.fe.node[i].x, y = p.fe.node[i].y; corner[i] = T(px + cs * x - sn * y, py + sn * x + cs * y); }
      const auto& e0 = p.fe.elem[p.fe.elem.size() / 2]; const bool lines = s.mesh && std::hypot(corner[size_t(e0[0])].x - corner[size_t(e0[2])].x, corner[size_t(e0[0])].y - corner[size_t(e0[2])].y) > 4.5f;
      if (s.mesh && !lines) coarse = true;
      for (size_t i = 0; i < p.fe.elem.size(); i++) {
        const auto& el = p.fe.elem[i];
        const double v = mises ? double((*mises)[i]) * 1e-6 : s.plot != Plot::Temperature ? NAN : sol ? 0.25 * (sol->T[size_t(el[0])] + sol->T[size_t(el[1])] + sol->T[size_t(el[2])] + sol->T[size_t(el[3])]) : flat;
        const uint8_t c1 = colour(hot_cool ? (RotorChamber::hot_half(p.fe.node[size_t(el[0])]) ? z->wall[size_t(c)].K[0] : z->wall[size_t(c)].K[2]) : v);
        f.quad(corner[size_t(el[0])], corner[size_t(el[1])], corner[size_t(el[2])], corner[size_t(el[3])], c1, lines ? (c1 == kGrey ? kGreyEdge : kDark + c1) : -1);
      }
      for (auto& g : p.fe.edges) { if (p.fe.round && std::fabs(p.fe.node[size_t(g.a)].x) + std::fabs(p.fe.node[size_t(g.b)].x) < 1e-6) continue; f.line(corner[size_t(g.a)], corner[size_t(g.b)], lines ? kGreyEdge : 0); }
    }
  };
  for (int u = 0; u < e.units(); u++) {
    if (one && u != s.show - 1) continue;
    const To T = to(u);
    if (rot) {
      part(0, 3 * u, T);
      for (int c = 0; c < 3; c++) gas(3 * u + c, T);
      part(1, 3 * u, T); part(2, 3 * u, T);
    } else { part(1, u, T); part(0, u, T); gas(u, T); part(4, u, T); part(3, u, T); part(2, u, T); }
    if (e.units() > 1) { const P2 a = T(0, e.top); n.label.push_back({std::to_string(u + 1), a.x, a.y - 11 * T.flip}); }
  }
  if (hi >= lo) { n.min = lo; n.max = hi; n.has_range = true; }
  // ---- what the picture is ----
  char b[160];
  if (two && sp.layout == Layout::V) n.foot = "V banks unfolded. ";
  if (s.mesh && coarse) n.foot += "Mesh lines thinned out. ";
  if (fd) {
    const int of = sp.pipe_of(s.field_of) + 1;
    const bool phased = rot || (one ? s.show != of : e.units() > 1);
    snprintf(b, sizeof b, "%s %d solution%s, %.0f rpm, full throttle", rot ? (e.units() > 1 ? "Rotor" : "Chamber") : "Cylinder", of, phased ? ", phased" : "", s.field_rpm); n.foot += b;
  } else if (z) { if (s.zones_solved) { snprintf(b, sizeof b, "Zone averages at %.0f rpm. Fields follow.", z->rpm); n.foot += b; } else n.foot += "Zone averages. Press Solve for fields."; }
  else n.foot += "Press Solve for fields.";
}
}  // namespace rl
