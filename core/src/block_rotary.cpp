// The rotary engine as solid bodies: a stack of side plates and rotor housings on one shaft, held by long bolts. Housing bore,
// flanks, ports, plugs and every position come from the solver. The solver lays the housing's long axis along its x and turns
// anticlockwise; here the axis stands and everything turns clockwise seen from the front, so its (x, y) is drawn at (y, x).
// Proportions that the model does not give are estimates read off pictures of a 13B, and give way where there is less room.
#include <algorithm>
#include <cmath>
#include "block.hpp"
#include "field_gas.hpp"
#include "rotary.hpp"
#include "turbo.hpp"

namespace rl {
namespace {
constexpr int kFixedTeeth = 34, kRotorTeeth = 51;  // of the 13B. Any pair at 2 to 3 gives the rotor a third of the shaft's speed
// Trapezoid teeth. The tips lie at `tip`, the feet at `foot`; `phase` is the middle of one tooth, clockwise from up.
Loop toothed(int teeth, double tip, double foot, double phase) {
  Loop o; const double pitch = 2 * kPi / teeth;
  for (int k = 0; k < teeth; k++) for (auto [x, r] : {std::pair{-0.31, foot}, {-0.12, tip}, {0.12, tip}, {0.31, foot}}) { const double a = phase + (k + x) * pitch; o.push_back({r * std::sin(a), r * std::cos(a)}); }
  return o;
}
bool inside(const Loop& l, Xy p) { bool in = false; for (size_t i = 0, j = l.size() - 1; i < l.size(); j = i++) if ((l[i].y > p.y) != (l[j].y > p.y) && p.x < (l[j].x - l[i].x) * (p.y - l[i].y) / (l[j].y - l[i].y) + l[i].x) in = !in; return in; }
double apart(const Loop& a, const Loop& b) {     // mm between two outlines, 0 if they overlap
  if (inside(a, b[0]) || inside(b, a[0])) return 0;
  double least = 1e9; auto near = [&](const Loop& l, const Loop& q) { for (size_t i = 0, j = l.size() - 1; i < l.size(); j = i++) { const double dx = l[i].x - l[j].x, dy = l[i].y - l[j].y, n = dx * dx + dy * dy; for (auto& p : q) { const double t = n > 0 ? std::clamp(((p.x - l[j].x) * dx + (p.y - l[j].y) * dy) / n, 0.0, 1.0) : 0; least = std::min(least, std::hypot(p.x - l[j].x - t * dx, p.y - l[j].y - t * dy)); } } };
  near(a, b); near(b, a); return least;
}
}  // namespace

void Block::rotary_engine() {
  const EngineSpec& s = shape_->spec; const RotorGeometry& g = static_cast<const RotorMesh&>(*shape_->mesh).geometry();
  const double e = s.eccentricity_mm, R = s.radius_mm, w = s.width_mm, pitch = s.port_pitch_mm(), tp = pitch - w; const int n = s.rotors;
  auto zc = [&](int k) { return -k * pitch; };   // middle of rotor k
  const double zf = w / 2 + tp, zr = zc(n - 1) - w / 2 - tp;
  spacing_mm = pitch; deck_mm = R + e;
  phase_deg_ = 90 + shape_->local_deg(0, 0) - 540;
  auto add = [&](const char* name, const std::string& with, int tree, Mat mat, Solid solid, V3 off, int cut = -1) -> Body& { Body b; b.name = name; b.with = with; b.tree = tree; b.mat = mat; b.solid = std::move(solid); b.cut = cut; b.apart = off; body.push_back(std::move(b)); return body.back(); };
  auto seen = [](Point p) { return Xy{1e3 * p.y, 1e3 * p.x}; };
  auto bore = [&](double a) { return seen(g.housing(a)); };  // clockwise from the top
  auto normal = [&](double a) { const Xy p = bore(a - 1e-4), q = bore(a + 1e-4); const double l = std::hypot(q.x - p.x, q.y - p.y); return Xy{-(q.y - p.y) / l, (q.x - p.x) / l}; };
  auto off = [&](double a, double d) { const Xy p = bore(a), m = normal(a); return Xy{p.x + d * m.x, p.y + d * m.y}; };

  // ---- the outline of the stack, its bolts and its coolant passages ----
  Loop outer; for (int i = 0; i < 180; i++) outer.push_back(off(2 * kPi * i / 180, 26)); outer = hull(outer);
  auto wall = [&](double a) {                    // from the bore straight out to the outline
    const Xy p = bore(a), m = normal(a); double t = 1e9;
    for (size_t i = 0; i < outer.size(); i++) { const Xy A = outer[i], B = outer[(i + 1) % outer.size()]; const double nx = B.y - A.y, ny = A.x - B.x, den = nx * m.x + ny * m.y; if (den > 1e-9) t = std::min(t, (nx * (A.x - p.x) + ny * (A.y - p.y)) / den); }
    return t;
  };
  const FieldPorts at = rotor_field_ports(s, g); const double full = 2 * kPi;
  auto turn_of = [&](double a) { a = std::fmod(a, full); return a < 0 ? a + full : a; };
  struct Slot { double a, half, wide; }; std::vector<Slot> slot;  // passages of peripheral ports: as long as the timing says, as wide as the area says
  auto peripheral = [&](double a, double half, double cm2) { const Xy p = bore(a - half), q = bore(a + half); slot.push_back({turn_of(a), half, std::min(0.84 * w, 100 * cm2 / std::hypot(p.x - q.x, p.y - q.y))}); };
  if (s.exhaust_port.peripheral) peripheral(at.round_ex, at.round_ex_half, s.exhaust_port.area_cm2);
  for (auto& p : s.intake_ports) if (p.peripheral) { peripheral(at.round_in, at.round_in_half, p.area_cm2); break; }
  std::vector<double> grid; for (int i = 0; i < 180; i++) grid.push_back(full * i / 180);  // round bore and outline, with the ends of the passages
  for (auto& q : slot) for (int d : {-1, 1}) grid.push_back(turn_of(q.a + d * q.half));
  std::sort(grid.begin(), grid.end()); Loop skin, hollow; for (double a : grid) { skin.push_back(off(a, wall(a))); hollow.push_back(bore(a)); }
  auto clear = [&](double a, double room) { for (auto& q : slot) if (std::fabs(std::remainder(a - q.a, full)) < q.half + room) return false; return true; };
  const double plug_a[2] = {RotorChamber::plug_angle(1), RotorChamber::plug_angle(0)};  // trailing, leading: the leading one lies further round
  std::vector<double> bolt_a{plug_a[0] - 13 * kDeg, 0.5 * (plug_a[0] + plug_a[1])}; const double from = plug_a[1] + 13 * kDeg, to = plug_a[0] - 13 * kDeg + full;
  for (int i = 0; i < 15; i++) bolt_a.push_back(from + (to - from) * i / 15);
  std::vector<Xy> bolt; struct Hole { double a; Loop l; }; std::vector<Hole> hole;
  for (double a : bolt_a) if (clear(a, 5.5 * kDeg)) { bolt.push_back(off(a, std::max(15.0, wall(a) - 11.5))); hole.push_back({turn_of(a), circle(6.2, 12, bolt.back().x, bolt.back().y)}); }
  for (size_t i = 2; i < bolt_a.size(); i++) {   // coolant between the bolts, but not at the plugs
    const double a0 = bolt_a[i] + 5.6 * kDeg, a1 = (i + 1 < bolt_a.size() ? bolt_a[i + 1] : to) - 5.6 * kDeg; if (!clear(0.5 * (a0 + a1), 0.5 * (a1 - a0) + 2.5 * kDeg)) continue;
    Loop l; for (int j = 0; j <= 5; j++) l.push_back(off(a0 + (a1 - a0) * j / 5, 7)); for (int j = 5; j >= 0; j--) { const double a = a0 + (a1 - a0) * j / 5; l.push_back(off(a, std::max(13.0, wall(a) - 8))); } hole.push_back({turn_of(0.5 * (a0 + a1)), l});
  }
  auto seams = [](Solid& q, double z, auto keep) { std::erase_if(q.edge, [&](auto& k) { const V3 A = q.p[size_t(k[0])], B = q.p[size_t(k[1])]; return std::fabs(A.z - z) < 1e-6 && std::fabs(B.z - z) < 1e-6 && !keep((A + B) * 0.5); }); };  // no line where two slabs of one casting meet

  // ---- order along the shaft when taken apart ----
  int place = 0; const double gap = 1.15 * w; auto next = [&] { return V3{0, 0, (n + 1 - place++) * gap}; };
  const V3 drive_off = next() + V3{0, 0, 0.6 * w}, cover_off = next(); std::vector<V3> plate_off, house_off, rotor_off;
  for (int k = 0; k <= n; k++) { plate_off.push_back(next()); if (k < n) { rotor_off.push_back(next()); house_off.push_back(next()); } }

  // ---- shaft and gears ----
  const double m = 4 * e / kFixedTeeth, bearing = 0.355 * R, journal = std::min({0.205 * R, 2 * e - m - 4, bearing - e - 0.4}),  // inside the gear and within the lobes
                h = w / 2 - 0.3, deep = 0.22 * w;
  const double ring = std::max(3 * e + m + 4, bearing + 2.5);  // hole that takes the rotor's gear
  auto faces_front = [&](int k) { return n == 1 || k < n - 1; };  // the last rotor's gear is on its rear side, held by the end plate
  // ---- side plates ----
  auto outline_of = [&](const std::vector<Point>& where, double cm2) {  // the points that the solver opens, as a smooth hole of the stated area
    Loop o; if (where.empty()) return o; Xy c; for (auto& p : where) { const Xy q = seen(p); c.x += q.x; c.y += q.y; } c.x /= double(where.size()); c.y /= double(where.size());
    const int k = 28; std::vector<double> far(size_t(k), 0.0);
    for (auto& p : where) { const Xy q = seen(p); const double r = std::hypot(q.x - c.x, q.y - c.y) + 1, a = std::atan2(q.y - c.y, q.x - c.x); for (int i = 0; i < k; i++) if (std::fabs(std::remainder(a - full * i / k, full)) < 0.75 * full / k) far[size_t(i)] = std::max(far[size_t(i)], r); }
    for (int i = 0; i < k; i++) { const double r = far[size_t(i)] > 0 ? far[size_t(i)] : 1; o.push_back({c.x + r * std::cos(full * i / k), c.y + r * std::sin(full * i / k)}); }
    const double grow = std::min(1.0, std::sqrt(100 * cm2 / std::fabs(area(o)))); for (auto& p : o) { p.x = c.x + grow * (p.x - c.x); p.y = c.y + grow * (p.y - c.y); } return o;
  };
  std::vector<std::vector<Loop>> front_of(size_t(n + 1)), rear_of(size_t(n + 1));  // ports in the two faces of every plate
  auto open = [&](std::vector<Loop>& face, Loop l) {
    if (l.empty()) return;
    Xy c; for (auto& p : l) { c.x += p.x / double(l.size()); c.y += p.y / double(l.size()); }
    for (int i = 0; i < 30; i++) {
      double least = 1e9; for (auto& q : face) least = std::min(least, apart(q, l)); for (auto& p : l) least = std::min(least, std::hypot(p.x, p.y) - journal - 8);
      if (least > 2.5) { face.push_back(l); return; }
      for (auto& p : l) { p.x = c.x + 0.94 * (p.x - c.x); p.y = c.y + 0.94 * (p.y - c.y); }
    }
  };
  for (int k = 0; k < n; k++) {
    std::vector<Loop>*in = &front_of[size_t(k + 1)], *out = &rear_of[size_t(k)]; if (n > 1 && k == n - 1) std::swap(in, out);  // the first port is on the side of the next rotor, the others on the far side
    if (!s.exhaust_port.peripheral) for (auto* f : {in, out}) open(*f, outline_of(at.side_ex, 0.5 * s.exhaust_port.area_cm2));
    for (size_t j = 0; j < s.intake_ports.size(); j++) { const auto& p = s.intake_ports[j]; if (p.peripheral) continue; auto& f = j ? *out : *in; open(f, outline_of(at.side_in[j], p.area_cm2));
      if (p.bridge_cm2 > 0) { std::vector<Point> b; RotorPorts::side(g, p.bridge_open_deg, p.bridge_close_deg, &b); open(f, outline_of(b, p.bridge_cm2)); } }
  }
  for (int k = 0; k <= n; k++) {
    const double z1 = k ? zc(k - 1) - w / 2 : zf, z0 = z1 - tp, a = z0 + 0.32 * tp, b = z1 - 0.32 * tp; Solid q; std::vector<Loop> base{circle(journal + 1, 32)}; for (auto& x : hole) base.push_back(x.l);
    auto with = [&](const std::vector<Loop>& more) { auto l = base; l.insert(l.end(), more.begin(), more.end()); return l; };
    q.add(prism({}, outer, with(rear_of[size_t(k)]), z0, a, 40)); q.add(prism({}, outer, base, a, b, 40)); q.add(prism({}, outer, with(front_of[size_t(k)]), b, z1, 40));
    seams(q, a, [&](V3 p) { return std::hypot(p.x, p.y) < R + 2 && inside(outer, {p.x * 1.05, p.y * 1.05}) && std::none_of(hole.begin(), hole.end(), [&](auto& x) { return apart(x.l, {{p.x, p.y}, {p.x, p.y}}) < 0.1; }) && std::hypot(p.x, p.y) > journal + 3; });
    seams(q, b, [&](V3 p) { return std::hypot(p.x, p.y) < R + 2 && inside(outer, {p.x * 1.05, p.y * 1.05}) && std::none_of(hole.begin(), hole.end(), [&](auto& x) { return apart(x.l, {{p.x, p.y}, {p.x, p.y}}) < 0.1; }) && std::hypot(p.x, p.y) > journal + 3; });
    Body& x = add("side plate", "stack", 0, Mat::Iron, std::move(q), plate_off[size_t(k)]); x.away = k == 0;
  }
  // ---- rotor housings, their plugs, and bosses for the pipes ----
  const double a_ex = slot.size() && s.exhaust_port.peripheral ? slot[0].a : 226 * kDeg, a_in = s.intake_ports[0].peripheral ? slot.back().a : 306 * kDeg;
  const int ports = int(s.intake_ports.size()); const double step = ports > 1 ? w / ports : w, De = s.header_d0_mm + 3;
  std::vector<double> run_r, run_z; for (int j = 0; j < ports; j++) { const double ro = 0.5 * s.runner_d1_mm * s.runner_share(j) + 2, half = std::min(ro, 0.5 * step - 2.5); run_z.push_back(half); run_r.push_back(ro * ro / half); }  // flat enough to stand side by side, with the area of the round pipe
  auto boss = [&](double a, double z, double r_up, double r_z, bool square = false) { const Xy o = off(a, wall(a)), d = normal(a); Frame3 f; f.o = {o.x, o.y, z}; f.c = {d.x, d.y, 0}; f.b = {0, 0, 1}; f.a = cross(f.b, f.c); Loop l; for (int i = 0; i < 24; i++) l.push_back({r_up * std::cos(full * i / 24), r_z * std::sin(full * i / 24)}); if (square) l = rounded_box(-r_up, -std::min(r_z, 0.5 * w - 1), r_up, std::min(r_z, 0.5 * w - 1), 10); return prism(f, l, {}, -9, 7); };
  auto boss_at = [&](double a) { const Xy o = off(a, wall(a)), d = normal(a); return std::pair{V3{o.x + 7.2 * d.x, o.y + 7.2 * d.y, 0}, V3{d.x, d.y, 0}}; };
  for (int k = 0; k < n; k++) {
    Solid q; const double z = zc(k); std::vector<Loop> all; all.push_back(hollow); for (auto& x : hole) all.push_back(x.l);
    std::vector<double> level{-w / 2, w / 2}; for (auto& x : slot) for (int d : {-1, 1}) level.push_back(d * x.wide / 2);
    std::sort(level.begin(), level.end()); level.erase(std::unique(level.begin(), level.end(), [](double x, double y) { return std::fabs(x - y) < 0.01; }), level.end());
    for (size_t i = 0; i + 1 < level.size(); i++) {
      const double mid = 0.5 * (level[i] + level[i + 1]); std::vector<Slot> gone; for (auto& x : slot) if (std::fabs(mid) < x.wide / 2) gone.push_back(x);
      if (gone.empty()) { q.add(prism({}, skin, all, z + level[i], z + level[i + 1], 40)); continue; }
      std::sort(gone.begin(), gone.end(), [](auto& x, auto& y) { return x.a < y.a; });
      for (size_t j = 0; j < gone.size(); j++) { // the pieces between the passages
        const double a0 = gone[j].a + gone[j].half, a1 = (j + 1 < gone.size() ? gone[j + 1].a - gone[j + 1].half : gone[0].a - gone[0].half + full); Loop piece; std::vector<Loop> mine; std::vector<double> on; for (int turn : {0, 1}) for (double a : grid) if (a + turn * full > a0 - 1e-9 && a + turn * full < a1 + 1e-9) on.push_back(a);
        for (double a : on) piece.push_back(bore(a));
        for (size_t t = on.size(); t-- > 0;) piece.push_back(off(on[t], wall(on[t])));
        for (auto& x : hole) { double a = x.a; if (a < a0) a += full; if (a < a1) mine.push_back(x.l); }
        q.add(prism({}, piece, mine, z + level[i], z + level[i + 1], 40));
      }
    }
    for (double l : level) if (std::fabs(l) < w / 2 - 0.01) seams(q, z + l, [&](V3 p) { for (auto& x : slot) if (std::fabs(std::fabs(l) - x.wide / 2) < 0.01) for (int t = 0; t <= 40; t++) { const Xy o = bore(x.a + x.half * (t / 20.0 - 1)); if (std::hypot(p.x - o.x, p.y - o.y) < 2) return true; } return false; });
    for (auto& x : slot) q.add(boss(x.a, z, std::max(0.5 * De, x.half * (R + 26) * 1.05) + 6, std::max(0.5 * De, 0.5 * x.wide) + 5, true));
    if (!s.exhaust_port.peripheral) q.add(boss(a_ex, z, 0.5 * De + 6, std::min(0.5 * De + 6, 0.5 * w)));
    if (!s.intake_ports[0].peripheral) for (int j = 0; j < ports; j++) q.add(boss(a_in, z + (j - 0.5 * (ports - 1)) * step, run_r[size_t(j)] + 5, run_z[size_t(j)] + 2.3));
    add("rotor housing", "stack", 0, Mat::Aluminium, std::move(q), house_off[size_t(k)], k ? -1 : 0);
    Solid plugs, caps; for (int j : {0, 1}) if (j ? s.leading_plug : s.trailing_plug) {
      const Xy o = off(plug_a[j], 1), d = normal(plug_a[j]); const double t = wall(plug_a[j]); const Frame3 f = Frame3::along({o.x, o.y, z}, {d.x, d.y, 0});
      plugs.add(lathe(f, {{0, 0}, {5, 0}, {5, t - 1}, {10, t - 1}, {10, t + 9}, {5.5, t + 11}, {5.5, t + 26}, {0, t + 26}}, 14)); caps.add(lathe(f, {{0, t + 26}, {8, t + 26}, {8, t + 44}, {6, t + 48}, {0, t + 48}}, 14));
    }
    if (!plugs.p.empty()) { add("spark plugs", "stack", 5, Mat::Steel, std::move(plugs), house_off[size_t(k)] + V3{0.9 * R, 0, 0}); add("plug leads", "stack", 5, Mat::Rubber, std::move(caps), house_off[size_t(k)] + V3{1.3 * R, 0, 0}); }
  }
  // ---- rotors ----
  Solid rotor, gear, seals; {
    constexpr int kFlank = 40; constexpr double kWide = 0.6;  // the solver spreads the recess over the whole width; it is drawn as a pocket over 0.6 of it, deeper by as much
    std::vector<double> dir, r0, r1; const auto solved = g.rotor_shape(kFlank); double flat = 0;
    for (int k = 0; k < 3; k++) for (int i = 0; i < kFlank; i++) {
      const double psi = 2 * kPi / 3 * i / kFlank, r = 1e3 * (g.flank_radius(psi) - g.clearance_m) - (i ? 0 : 1.2); const Point& q = solved[size_t(k * kFlank + i)];
      const double pocket = i ? std::max(0.0, r - 1e3 * std::hypot(q.x, q.y)) : 0; flat = std::max(flat, pocket); dir.push_back(k * 2 * kPi / 3 + psi); r0.push_back(r); r1.push_back(r - pocket / kWide);
    }
    auto row = [&](auto rad, double z) { std::vector<V3> o; for (size_t i = 0; i < dir.size(); i++) { const double r = rad(i); o.push_back({r * std::sin(dir[i]), r * std::cos(dir[i]), z}); } return o; };
    const double br = bearing / std::cos(kPi / double(dir.size())) + 0.3, soft = std::min(6.0, 0.6 + flat); auto circ = [&](double r) { return [r](size_t) { return r; }; }; auto whole = [&](size_t i) { return r0[i]; }; auto pocket = [&](size_t i) { return r1[i]; };
    const double zp = 0.5 * kWide * w;
    std::vector<std::vector<V3>> rows{row(circ(br), -h), row(whole, -h), row(whole, -zp - soft / 2), row(pocket, -zp + soft / 2), row(pocket, zp - soft / 2), row(whole, zp + soft / 2), row(whole, h), row(circ(ring), h), row(circ(ring), h - deep), row(circ(br), h - deep), row(circ(br), -h)};
    rotor = revolve(rows); if (rotor.volume() < 0) { for (auto& o : rows) std::reverse(o.begin(), o.end()); rotor = revolve(rows); }
    gear = prism({}, circle(ring - 0.2, 72), {toothed(kRotorTeeth, 3 * e - 0.7 * m, 3 * e + m, kPi)}, h - deep + 0.2, h - 0.6, 20);
    // seals: a blade in every apex, a pin in the side faces behind it, and strips along the flanks
    for (int k = 0; k < 3; k++) {
      const double a = k * 2 * kPi / 3; auto turned = [&](double x, double y) { return Xy{x * std::cos(a) + y * std::sin(a), y * std::cos(a) - x * std::sin(a)}; };  // y outward at the apex
      seals.add(prism({}, {turned(0, R - 0.1), turned(-1.2, R - 0.95), turned(-1.2, R - 8), turned(1.2, R - 8), turned(1.2, R - 0.95)}, {}, -w / 2 + 0.06, w / 2 - 0.06));
      const Xy c = turned(0, R - 9);
      for (int side : {-1, 1}) {
        const double za = side < 0 ? -w / 2 + 0.06 : h - 1, zb = side < 0 ? -h + 1 : w / 2 - 0.06; seals.add(prism({}, circle(5, 14, c.x, c.y), {}, za, zb)); Loop strip; const size_t b = size_t(k * kFlank);
        for (int i = 4; i <= kFlank - 4; i++) { const size_t q = (b + size_t(i)) % dir.size(); strip.push_back({(r0[q] - 4) * std::sin(dir[q]), (r0[q] - 4) * std::cos(dir[q])}); } for (int i = kFlank - 4; i >= 4; i--) { const size_t q = (b + size_t(i)) % dir.size(); strip.push_back({(r0[q] - 6) * std::sin(dir[q]), (r0[q] - 6) * std::cos(dir[q])}); }
        seals.add(prism({}, strip, {}, za, zb));
      }
    }
    double least = 1e9; for (double r : r0) least = std::min(least, r); const double oil = std::min(0.5 * (ring + least - 6), ring + 7);  // ring that keeps the oil in the middle
    if (oil > ring + 2) for (int side : {-1, 1}) seals.add(prism({}, circle(oil + 1, 60), {circle(oil - 1, 60)}, side < 0 ? -w / 2 + 0.06 : h - 1, side < 0 ? -h + 1 : w / 2 - 0.06));
  }
  Solid shaft; const double nose = zf + 62; shaft.add(prism({}, circle(journal, 32), {}, zr - 6, zf + 26)); shaft.add(prism({}, circle(0.7 * journal, 24), {}, zf + 26, nose));
  for (int k = 0; k < n; k++) {
    const bool front = faces_front(k); const std::string with = "rotor " + std::to_string(k);
    auto put = [&](const char* name, Mat mat, const Solid& from_, int tree) {
      Solid q = from_; if (!front) { for (auto& p : q.p) p.z = -p.z; for (auto& p : q.n) p.z = -p.z; for (auto& x : q.tri) std::swap(x[1], x[2]); }
      Body& b = add(name, with, tree, mat, std::move(q), rotor_off[size_t(k)]); b.motion = Body::Rotor; b.unit = k; b.rest.o = {0, 0, zc(k)};
    };
    put("rotor", Mat::Piston, rotor, 1); put("rotor gear", Mat::Steel, gear, 1); put("seals", Mat::Steel, seals, 1);
    const double a = (shape_->local_deg(3 * k, 0) - shape_->local_deg(0, 0)) * kDeg, z0 = front ? -h + 1 : -h + deep + 1, z1 = front ? h - deep - 1 : h - 1; shaft.add(prism({}, circle(bearing, 48, e * std::sin(a), e * std::cos(a)), {}, zc(k) + z0, zc(k) + z1));
    Solid q; const double lo = h - deep + 1.4, hi = w / 2; Frame3 f; f.o = {0, 0, zc(k) + (front ? 0 : -(lo + hi))};  // the fixed gear, on the plate that the rotor's own gear faces
    q.add(prism(f, toothed(kFixedTeeth, 2 * e + 0.7 * m, 2 * e - m, kPi + kPi / kFixedTeeth), {circle(journal + 0.8, 32)}, lo, hi, 20)); add("fixed gear", "stack", 1, Mat::Steel, std::move(q), plate_off[size_t(front ? k : k + 1)]);
  }
  { Body& b = add("eccentric shaft", "shaft", 0, Mat::Steel, std::move(shaft), {0, -2.6 * R, 0}); b.motion = Body::Crank; }
  { Body& b = add("flywheel", "shaft", 0, Mat::Steel, flywheel(1.12 * R + 6, journal, zr - 6), {0, 0, plate_off.back().z - gap}); b.motion = Body::Crank; }

  // ---- bolts through the whole stack ----
  { Solid q; for (auto& p : bolt) { q.add(prism({}, circle(5, 10, p.x, p.y), {}, zr - 3, zf + 0.1)); q.add(hex({{p.x, p.y, zf + 0.1}}, 15, 8)); q.add(hex({{p.x, p.y, zr - 3}}, 14, 2.95)); } Body& b = add("through bolts", "stack", 0, Mat::Steel, std::move(q), {0, 2.7 * R, 0}, 0); (void)b; }
  // ---- front cover, belt and what it drives ----
  {
    const double zp = zf + 34, z0 = zp + 4, Rk = 62; const Xy al{-0.35 * R, std::max(R + e + 14, Rk + 96)}, wp{0.6 * (Rk + 46), 0.78 * (Rk + 46)}; Loop o; for (auto& p : outer) o.push_back({0.74 * p.x, 0.74 * p.y}); for (auto& p : circle(24, 16, al.x, al.y)) o.push_back(p);
    Solid q; q.add(prism({}, hull(o), {circle(journal + 2, 28)}, zf + 9, zp, 40)); q.add(prism({}, clip(hull(o), 0, 1, 0.70 * (R + e)), {circle(journal + 2, 28)}, zf + 0.05, zf + 9, 40));
    Body& c = add("front cover", "stack", 0, Mat::Aluminium, std::move(q), cover_off); c.away = true;
    Solid k = lathe({}, pulley_profile(Rk, z0), 32); for (int i = 0; i < 4; i++) k.add(hex(Frame3::along({0.5 * Rk * std::cos(i * kPi / 2), 0.5 * Rk * std::sin(i * kPi / 2), z0 + 13}, {0, 0, 1}), 10, 5)); Body& p = add("shaft pulley", "shaft", 0, Mat::Steel, std::move(k), drive_off); p.motion = Body::Crank; p.away = true;
    Frame3 f; f.o = {al.x, al.y, 0}; Solid a = lathe(f, pulley_profile(28, z0), 24); a.add(lathe(f, {{0, zp + 27.5}, {28, zp + 27.5}, {34, zp + 33}, {34, zp + 78}, {26, zp + 84}, {0, zp + 84}}, 24)); a.add(prism(f, circle(8, 12), {}, zp + 0.1, z0 + 1)); add("alternator", "front", 5, Mat::Aluminium, std::move(a), drive_off).away = true;
    f.o = {wp.x, wp.y, 0}; Solid v = lathe(f, pulley_profile(30, z0), 24); v.add(prism(f, circle(9, 12), {}, zp + 0.05, z0 + 1)); add("water pump", "front", 0, Mat::Steel, std::move(v), drive_off).away = true;
    Loop in, out; for (auto [x, rr] : {std::pair{Xy{0, 0}, Rk}, {al, 28.0}, {wp, 30.0}}) { for (auto& t : circle(rr + 0.5, 48, x.x, x.y)) in.push_back(t); for (auto& t : circle(rr + 4.5, 48, x.x, x.y)) out.push_back(t); }
    add("belt", "belt", 0, Mat::Rubber, prism({}, hull(out), {hull(in)}, z0 + 4.5, z0 + 17.5), drive_off).away = true;
  }
  // ---- oil pan ----
  {
    double low = 1e9; for (auto& p : outer) low = std::min(low, p.y); const double x1 = 0.72 * R, y0 = low + 6, y1 = low - 0.5 * R; Frame3 up{{0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}}; Solid q;
    q.add(prism(up, rounded_box(zr, -x1 - 5, zf, x1 + 5, 6), {}, low - 4, low)); q.add(prism(up, rounded_box(zr + 3, -x1, zf - 3, x1, 12), {}, y1, low - 4)); q.add(hex(Frame3::along({x1, y1 + 14, 0.5 * (zf + zr)}, {1, 0, 0}), 17, 9));
    for (int d : {-1, 1}) q.add(prism(up, {{zr, d * x1}, {zf, d * x1}, {zf, d * 0.6 * x1}, {zr, d * 0.6 * x1}}, {}, low, y0));
    add("oil pan", "stack", 0, Mat::Aluminium, std::move(q), {0, -1.3 * R, 0});
  }
  // ---- header and collector ----
  header_mm.assign(size_t(n), 0); const V3 aside{-2.0 * R, -0.7 * R, 0};
  {
    Solid pipes; std::vector<Fan> fans; int next_ = 0; const auto [p0, d0] = boss_at(a_ex);
    while (next_ < n) {
      FanTask t; t.out = d0; t.bulge = {-1, 0, 0};  t.d = De; t.length = s.header_mm; t.first = 0.75 * De; t.far = 1.6 * R; t.way = n > 2 || s.header_mm < 300 ? std::vector<V3>{{-1, -0.6, 0}, {-0.6, -1, 0}, {-0.2, -1, 0}, {-1, 0, 0}, {-0.15, -0.6, -1}, {0, -1, -0.62}, {-1, -0.3, -0.5}} : std::vector<V3>{{-0.15, -0.6, -1}, {0, -1, -0.62}, {-0.3, -1, -0.35}, {0, -1, -1}, {-0.4, -0.5, -1}, {-0.4, -1, 0}, {-1, -0.4, 0}, {-1, -0.3, -0.5}}; Fan fan; bool ok = false;
      for (int c = n - next_; c >= 1 && !ok; c--) { t.port.clear(); t.middle = c > 2 || s.header_mm < 300; for (int j = 0; j < c; j++) t.port.push_back({p0.x, p0.y, zc(next_ + j)}); t.far = 1.6 * R; ok = solve_fan(t, fan); if (!ok && c == 1) { t.far = 2000; ok = solve_fan(t, fan); } }
      const int c = int(fan.pipe.size()); if (!c) break;
      for (int j = 0; j < c; j++) { header_mm[size_t(next_ + j)] = path_length(fan.pipe[size_t(j)]); pipes.add(tube(fan.pipe[size_t(j)], [&](double x) { return 0.5 * (s.header_d0_mm + (s.header_d1_mm - s.header_d0_mm) * x) + 1.5; }, 14)); }
      next_ += c; fans.push_back(fan);
    }
    V3 end, dir{0, -1, 0}; for (auto& fan : fans) { add_collector(pipes, fan, s.header_d1_mm + 1, std::max(s.pipe_d_mm * (fans.size() > 1 ? 0.75 : 1.0), 0.9 * De) + 3, s.boost_bar > 0 ? 0 : 0.8 * R); end = fan.at + fan.dir * std::max(1.6 * (s.header_d1_mm + 1), 0.9 * fan.gap * double(fan.pipe.size())); dir = fan.dir; }
    add("headers", "exhaust", 3, Mat::Header, std::move(pipes), aside);
    if (s.boost_bar > 0 && !fans.empty()) { const TurboSize z = TurboSize::fit(s, s.exhausts); add_turbo(body, end, dir, 1e3 * z.wheel_m, 1e4 * z.turbine_m2, aside); for (auto& b : body) if (b.tree == 4) b.away = false; }
  }
  // ---- intake: a runner of the model's length from every port to a plenum of its volume ----
  {
    Solid pipes; std::vector<V3> path; const auto [p0, o] = boss_at(a_in); const V3 d = unit({-0.42, 1, 0}); double wide = 0; runner_mm.clear();
    for (int k = 0; k < n; k++) for (int j = 0; j < ports; j++) {
      const V3 p{p0.x, p0.y, zc(k) + (j - 0.5 * (ports - 1)) * step}, q = p + o * (0.24 * s.runner_mm); const double grown = s.runner_d0_mm / s.runner_d1_mm; double a = 0, c = 1500, bend = 1.2 * s.runner_d1_mm;
      for (int i = 0; i < 50; i++) { const double x = 0.5 * (a + c); (path_length(bent_path({p, q, q + d * x}, bend)) < s.runner_mm ? a : c) = x; }
      path = bent_path({p, q, q + d * a}, bend); runner_mm.push_back(path_length(path)); wide = std::max(wide, run_r[size_t(j)] * grown);
      pipes.add(oval_tube(path, [&](double x) { return std::pair{run_r[size_t(j)] * (1 + (grown - 1) * x), std::min(run_z[size_t(j)] * (1 + (grown - 1) * x), 0.5 * step - 1)}; }, 16));
      if (s.runner_throttles) { const V3 u = unit(path.back() - path[path.size() - 2]), at_ = path.back() - u * 34; const double r = run_r[size_t(j)] * grown + 6; pipes.add(lathe(Frame3::along(at_, u), {{0, 0}, {r, 0}, {r, 20}, {0, 20}}, 20)); pipes.add(lathe(Frame3::along(at_ + u * 10 + V3{0, 0, r - 1}, {0, 0, 1}), {{0, 0}, {5, 0}, {5, 7}, {9, 7}, {9, 11}, {0, 11}}, 10)); }  // a butterfly in every mouth
    }
    const double z0 = zr + 8, z1 = zf - 8, len = z1 - z0, sec = s.plenum_L * 1e6 / len, half = 1.2 * wide + 8, tall = std::max(sec / (2 * half), 0.9 * s.runner_d1_mm); const V3 en = path.back(); Frame3 f; f.o = {en.x, en.y, 0}; f.b = d; f.a = cross(d, f.c);
    Solid box = prism(f, rounded_box(-half, 0, half, tall, 0.24 * std::min(tall, 2 * half)), {}, z0, z1); const V3 end = f.at(0, tall / 2, z1); const double rt = std::min(0.5 * s.throttle_mm, 0.5 * std::min(tall, 2 * half) - 9); Frame3 t; t.o = end;
    box.add(lathe(t, {{0, 0}, {rt + 9, 0}, {rt + 9, 6}, {rt + 3, 8}, {rt + 3, 34}, {rt + 8, 36}, {rt + 8, 42}, {rt, 42}, {rt, 20}, {0, 20}}, 24)); box.add(lathe(Frame3::along(end + V3{rt + 3, 0, 20}, {1, 0, 0}), {{0, 0}, {7, 0}, {7, 10}, {12, 10}, {12, 14}, {0, 14}}, 12));
    pipes.add(box); add("intake", "intake", 2, Mat::Aluminium, std::move(pipes), {-2.0 * R, 0.9 * R, 0});
  }
  plane = {{{0, 0, 1}, w / 2 - 6}};              // the cut view looks into the first housing
}
}  // namespace rl
