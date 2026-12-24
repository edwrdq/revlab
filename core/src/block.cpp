#include "block.hpp"
#include <algorithm>
#include <cmath>
#include "rotary.hpp"

namespace rl {
Block::Block(std::shared_ptr<const SectionShape> shape) : shape_(std::move(shape)) {
  valves_ = make_openings(shape_->spec); valves_->set_speed(shape_->spec.redline_rpm);
  if (shape_->spec.rotary()) rotary_engine(); else piston_engine();
}
bool Block::runs_in(const Body& a, const Body& b) {
  if (!a.with.empty() && a.with == b.with) return true;
  auto pair = [&](const char* p, const char* q) { return (a.name == p && b.name == q) || (a.name == q && b.name == p); };
  return pair("valves", "head") || pair("camshaft", "head");
}
Frame3 Block::place(const Body& b, double deg, double explode) const {
  Frame3 f = b.rest; const V3 off = b.apart * explode;
  auto turned = [](const Frame3& r, double clockwise) { const double c = std::cos(clockwise), q = std::sin(clockwise); Frame3 t; t.a = {c, -q, 0}; t.b = {q, c, 0}; return r.then(t); };
  auto pose = [&](const char* part, int chamber) {
    const auto& p = shape_->metal.find(part)->pose; const double at = shape_->local_deg(chamber, deg) * double(p.size()) / shape_->mesh->cycle_deg;
    const size_t i = size_t(at) % p.size(), j = (i + 1) % p.size(); const double t = at - std::floor(at);
    double turn = p[j].turn - p[i].turn; turn = std::remainder(turn, 2 * kPi);
    return MetalPart::Pose{1e3 * (p[i].x + t * (p[j].x - p[i].x)), 1e3 * (p[i].y + t * (p[j].y - p[i].y)), p[i].turn + t * turn};
  };
  switch (b.motion) {
    case Body::Still: break;
    case Body::Crank: f = turned(f, (deg + phase_deg_) * kDeg); break;
    case Body::Piston: { const auto p = pose("piston", b.unit); Frame3 t; t.o = {p.x, p.y, 0}; f = f.then(t); break; }
    case Body::Rod: { const auto p = pose("rod", b.unit); Frame3 t; t.o = {p.x, p.y, 0}; f = turned(f.then(t), -p.turn); break; }
    case Body::Valve: { const double th = shape_->local_deg(b.unit, deg) * kDeg; f.o = f.o - f.c * (12.0 * (b.side ? valves_->exhaust_lift(th) : valves_->intake_lift(th))); break; }  // the solver's lift is in units of 12 mm
    case Body::Cam: f = turned(f, deg / 2 * kDeg); break;
    case Body::Rotor: { const auto p = pose("rotor", 3 * b.unit); Frame3 t; t.o = {p.y, p.x, 0}; f = turned(f.then(t), p.turn); break; }  // the solver lays the housing's long axis along its x, here it stands
  }
  f.o = f.o + off; return f;
}

Solid hex(const Frame3& f, double across, double h) { return prism(f, circle(across / std::sqrt(3.0), 6), {}, 0, h); }

std::vector<Xy> pulley_profile(double rr, double z0) { return {{0, z0}, {rr + 3, z0}, {rr + 3, z0 + 2}, {rr, z0 + 3}, {rr, z0 + 19}, {rr + 3, z0 + 20}, {rr + 3, z0 + 22}, {0.72 * rr, z0 + 22}, {0.66 * rr, z0 + 13}, {0.36 * rr, z0 + 13}, {0.34 * rr, z0 + 24}, {0, z0 + 24}}; }
Solid flywheel(double Rf, double rm, double z) {
  const int teeth = 96; Loop gear; Solid q;
  for (int k = 0; k < teeth; k++) for (auto [x, rr] : {std::pair{0.0, Rf}, {0.25, Rf + 4.5}, {0.5, Rf + 4.5}, {0.75, Rf}}) { const double a = 2 * kPi * (k + x) / teeth; gear.push_back({rr * std::cos(a), rr * std::sin(a)}); }
  q.add(prism({}, gear, {circle(0.96 * Rf, 48)}, z - 13, z - 3, 80)); std::erase_if(q.edge, [&](auto& e) { return std::hypot(q.p[size_t(e[0])].x, q.p[size_t(e[0])].y) > 0.99 * Rf; });
  q.add(lathe({}, {{0, z - 24}, {0.5 * rm, z - 24}, {0.5 * rm, z - 18}, {0.62 * Rf, z - 18}, {0.66 * Rf, z - 24}, {0.96 * Rf, z - 24}, {0.96 * Rf, z}, {0, z}}, 48));
  for (int k = 0; k < 8; k++) q.add(hex(Frame3::along({0.36 * Rf * std::cos(k * kPi / 4), 0.36 * Rf * std::sin(k * kPi / 4), z - 18}, {0, 0, -1}), 11, 7));
  return q;
}

// ---- pipes ----
bool solve_fan(const FanTask& t, Fan& best) {
  const int m = int(t.port.size()); const double lead = 1.3 * t.d, bend = 1.35 * t.d; best.clearance = -1;
  const V3 o0 = unit(t.out); const bool turn = length(t.bulge) > 0; const V3 o = turn ? unit(t.bulge) : o0, off = turn ? o0 * (0.8 * t.d) : V3{};
  for (int middle : {1, 0}) for (const V3& way : t.way) for (int stagger : {1, 0}) for (int flip : {0, 1}) {
    if (middle && !t.middle) continue;           // the collector in front of the middle of the ports, or past the last one
    const V3 d = unit(way), row = middle ? t.port[size_t(m - 1)] - t.port[0] : o; if (length(cross(unit(row), d)) < 0.2) continue;
    const V3 w = unit(row - d * dot(row, d)), q = cross(d, w);
    Fan f; f.dir = d; f.across = w; f.up = q; f.gap = stagger && m > 2 ? 0.66 * t.d : 1.1 * t.d; f.stagger = stagger && m > 2 ? 0.48 * t.d : 0;
    const V3 last = middle ? (t.port[0] + t.port[size_t(m - 1)]) * 0.5 - w * (0.5 * (m - 1) * f.gap) : t.port[size_t(m - 1)];
    auto inlet = [&](int j, double dist) { return last + off + o * t.first + d * dist + w * (f.gap * j) + q * (f.stagger * ((j % 2) != flip ? 1 : -1)); };
    auto pipe = [&](int j, double s, double dist) { const V3 e = inlet(j, dist), p = t.port[size_t(j)]; return turn ? bent_path({p, p + off, p + off + o * s, e - d * lead, e}, bend) : bent_path({p, p + o * s, e - d * lead, e}, bend); };
    auto root = [&](auto g, double lo, double hi) { for (int i = 0; i < 50; i++) { const double x = 0.5 * (lo + hi); (g(x) < t.length ? lo : hi) = x; } return 0.5 * (lo + hi); };
    double dist = t.far; const double near = 2.6 * t.d;
    if (path_length(pipe(0, t.first, near)) > t.length) continue;
    if (path_length(pipe(0, t.first, t.far)) > t.length) dist = root([&](double x) { return path_length(pipe(0, t.first, x)); }, near, t.far);
    bool ok = true;
    for (int j = 0; ok && j < m; j++) {
      const double s = root([&](double x) { return path_length(pipe(j, x, dist)); }, t.first, t.first + 1500);
      f.pipe.push_back(pipe(j, s, dist)); ok = std::fabs(path_length(f.pipe.back()) - t.length) < 0.002 * t.length;
    }
    if (!ok) continue;
    double least = 1e9;
    for (int a = 0; a < m; a++) for (int b = a + 1; b < m; b++) {
      const auto &A = f.pipe[size_t(a)], &B = f.pipe[size_t(b)];
      for (size_t i = 1; i < A.size(); i++) for (size_t k = 1; k < B.size(); k++) for (double x : {0.25, 0.75}) for (double y : {0.0, 0.25, 0.5, 0.75, 1.0}) least = std::min(least, length(A[i - 1] + (A[i] - A[i - 1]) * x - B[k - 1] - (B[k] - B[k - 1]) * y));
    }
    f.clearance = least - t.d; f.at = last + off + o * t.first + d * dist + w * (f.gap * (m - 1) / 2.0);
    if (f.clearance > best.clearance) best = f;
    if (best.clearance > 1.5) return true;
  }
  return best.clearance > 0.8;
}
void add_collector(Solid& s, const Fan& f, double d, double pipe_d, double stub) {
  const int m = int(f.pipe.size()), n = 24; std::vector<std::vector<V3>> ring;
  Loop round; for (int j = 0; j < m; j++) { const V3 e = f.pipe[size_t(j)].back() - f.at; for (auto& v : circle(d / 2 + 2, 24, dot(e, f.across), dot(e, f.up))) round.push_back(v); }
  round = hull(round); Loop mouth;                // the same number of points as the round end, by direction
  for (int i = 0; i < n; i++) {
    const double a = 2 * kPi * i / n, c = std::cos(a), q = std::sin(a); double r = 1e9;
    for (size_t k = 0; k < round.size(); k++) { const Xy A = round[k], B = round[(k + 1) % round.size()]; const double nx = B.y - A.y, ny = A.x - B.x, den = nx * c + ny * q; if (den > 1e-9) r = std::min(r, (nx * A.x + ny * A.y) / den); }
    mouth.push_back({r * c, r * q});
  }
  const double cone = std::max(1.6 * d, 0.9 * f.gap * m);
  for (int k = 0; k <= 5; k++) { const double t = k / 5.0, u = t * t * (3 - 2 * t); std::vector<V3> r; for (int i = 0; i < n; i++) { const double a = 2 * kPi * i / n, x = (1 - u) * mouth[size_t(i)].x + u * pipe_d / 2 * std::cos(a), y = (1 - u) * mouth[size_t(i)].y + u * pipe_d / 2 * std::sin(a); r.push_back(f.at + f.dir * (cone * t) + f.across * x + f.up * y); } ring.push_back(std::move(r)); }
  if (cross(f.across, f.up).x * f.dir.x + cross(f.across, f.up).y * f.dir.y + cross(f.across, f.up).z * f.dir.z < 0) for (auto& r : ring) std::reverse(r.begin(), r.end());
  s.add(loft(ring));
  const V3 end = f.at + f.dir * cone;
  if (stub > 0) { s.add(tube({end, end + f.dir * stub}, [&](double) { return pipe_d / 2; }, n)); s.add(lathe(Frame3::along(end + f.dir * (stub - 8), f.dir), {{0, 0}, {0.8 * pipe_d, 0}, {0.8 * pipe_d, 8}, {0, 8}}, n)); }
}
// Two spiral housings on one shaft, with the bearing housing between them. The wheel sizes are the solver's.
std::pair<V3, V3> add_join(Solid& s, const std::vector<std::pair<V3, V3>>& from, double d, double pipe_d) {
  V3 mid{}, dir{}; for (auto& [at, way] : from) { mid = mid + at * (1.0 / double(from.size())); dir = dir + way; }
  dir = unit(dir); if (std::fabs(dir.z) > 0.8) dir = unit(V3{dir.x, dir.y - 0.7, dir.z});
  double span = 0, ahead = -1e9; for (auto& [at, way] : from) { const V3 q = at - mid; ahead = std::max(ahead, dot(q, dir)); span = std::max(span, length(q - dir * dot(q, dir))); }
  const V3 to = mid + dir * (ahead + std::max(2.2 * d, 0.6 * span));
  for (auto& [at, way] : from) s.add(tube(bent_path({at, at + way * (0.9 * d), to}, 0.9 * d), [&](double) { return d / 2; }, 20));
  const V3 start = to - dir * (0.45 * pipe_d), end = to + dir * (0.8 * pipe_d); s.add(tube({start, end}, [&](double) { return pipe_d / 2; }, 24));
  return {end, dir};
}
void add_turbo(std::vector<Body>& out, V3 at, V3 dir, double wheel, double throat_cm2, V3 apart) {
  const double gas_r = 5 * std::sqrt(throat_cm2 / kPi) * 1.5 + 4, r0 = 0.62 * wheel, mid = 0.55 * wheel;
  // the gas comes in along `dir` into the turbine's spiral; the shaft lies across it, along the engine
  V3 c = V3{0, 0, 1} - dir * dir.z; c = unit(c); const V3 b = cross(c, dir);
  auto spiral = [&](double z, double big, double hand) {
    std::vector<V3> p; const V3 centre = at + dir * (0.35 * wheel + big) + b * (r0 + big) + c * z; const int n = 22;
    p.push_back(centre - b * (r0 + big) - dir * (0.35 * wheel + big));
    for (int i = 0; i <= n; i++) { const double a = 1.86 * kPi * i / n, r = r0 + big * (1 - 0.55 * i / n); p.push_back(centre - b * (r * std::cos(a)) + dir * (r * std::sin(a))); }
    Solid s = tube(p, [=](double t) { return big * (1 - 0.62 * std::max(0.0, t - 0.08) / 0.92); }, 14);
    s.add(lathe(Frame3::along(centre - c * (0.5 * big), c), {{0, 0}, {r0 + 0.3 * big, 0}, {r0 + 0.3 * big, big}, {0, big}}, 24));
    s.add(lathe(Frame3::along(centre + c * (hand * 0.4 * big), c * hand), {{0, 0}, {0.44 * wheel, 0}, {0.44 * wheel, 0.55 * wheel}, {0.52 * wheel, 0.55 * wheel}, {0.52 * wheel, 0.65 * wheel}, {0, 0.65 * wheel}}, 24));
    return std::pair{s, centre};
  };
  auto [hot, centre] = spiral(0, gas_r, -1); Body t; t.name = "turbine housing"; t.with = "exhaust"; t.tree = 4; t.mat = Mat::Iron; t.away = true; t.apart = apart; t.solid = std::move(hot); out.push_back(t);
  const double cold_r = 0.22 * wheel + 3; auto [cold, cc] = spiral(mid + gas_r + cold_r, cold_r, 1); t.name = "compressor housing"; t.mat = Mat::Aluminium; t.solid = std::move(cold); out.push_back(t);
  t.name = "bearing housing"; t.mat = Mat::Iron; t.solid = lathe(Frame3::along(centre + c * (0.5 * gas_r), c), {{0, 0}, {0.5 * r0, 0}, {0.42 * r0, 0.3 * mid}, {0.42 * r0, 0.7 * mid}, {0.7 * r0, mid + 0.5 * gas_r}, {0, mid + 0.5 * gas_r}}, 20); out.push_back(t);
}
}  // namespace rl
