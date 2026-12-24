#include "rotary.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace rl {
static constexpr int kRows = 540, kS = RotorChamber::kSlices;
static constexpr double kRowStep = 6 * kPi / kRows, kSpan = 2 * kPi / 3;
// Plugs sit in the housing near its waist, the leading one past it in the sense of rotation and the trailing one before it.
// About 16 and 28 mm from the waist along the housing of a 13B. Estimate, written before any run.
static constexpr double kPlugAngle[2] = {100 * kDeg, 72 * kDeg};
// Hot part of the housing: from the trailing plug over expansion and exhaust to the lower waist. Estimate.
static constexpr double kHotFrom = 65 * kDeg, kHotTo = 270 * kDeg;
double RotorChamber::plug_angle(int k) { return kPlugAngle[k]; }
bool RotorChamber::hot_half(const Point& p) { double a = std::atan2(p.y, p.x); if (a < 0) a += 2 * kPi; return a > kHotFrom && a < kHotTo; }

RotorChamber::RotorChamber(const RotorGeometry& g, double split, double slot, bool lead, bool trail) : g_(g), split_(split), slot_(slot), plug_{lead, trail}, rows_(size_t(kRows) + 1) {
  if (g.recess_volume() < 0) throw std::runtime_error("this flank does not allow that compression");
  chord_ = std::sqrt(3.0) * g.R_m; seal_m_ = g.seal_speed(60);
  const int sub = 6, n = kS * sub;
  std::vector<double> r_f(size_t(n) + 1);
  const double half_step = kSpan / n;
  {
    // recess() searches for its depth: ask once and scale the shape
    const double mid = g.recess(kSpan / 2) - g.clearance_m;
    for (int i = 0; i <= n; i++) { const double psi = half_step * i, x = std::clamp((psi - 20 * kDeg) / (80 * kDeg), 0.0, 1.0), t = std::sin(kPi * x); r_f[size_t(i)] = g.flank_radius(psi) - g.clearance_m - mid * t * t; }
  }
  std::vector<std::vector<double>> cum(size_t(kRows) + 1);
  std::vector<std::vector<double>> mid_len(size_t(kRows) + 1);
  for (int k = 0; k <= kRows; k++) {
    Row& row = rows_[size_t(k)];
    const double th = k * kRowStep - 3 * kPi, dir = g.rotor_angle(th);
    const Point c = g.centre(th);
    double A = 0, W[3] = {0, 0, 0};
    cum[size_t(k)].push_back(0); row.share[0] = 0; for (auto& w : row.wall) w[0] = 0;
    Point ph{}, pf{};
    for (int j = 0; j < kS; j++) {
      double dA = 0, len = 0;
      for (int i = j * sub; i <= (j + 1) * sub; i++) {
        const double psi = half_step * i, rh = g.housing_radius(psi, th), rf = r_f[size_t(i)], a = dir + psi;
        const Point h{c.x + rh * std::cos(a), c.y + rh * std::sin(a)}, f{rf * std::cos(psi), rf * std::sin(psi)};
        if (i > j * sub) {
          const double rm = 0.5 * (rh + std::hypot(ph.x - c.x, ph.y - c.y)), fm = 0.5 * (rf + std::hypot(pf.x, pf.y)), dS = 0.5 * std::max(rm * rm - fm * fm, 0.0) * half_step;
          const double lh = std::hypot(h.x - ph.x, h.y - ph.y), lf = std::hypot(f.x - pf.x, f.y - pf.y);
          const int side = hot_half(h) ? 0 : 2;
          dA += dS; len += 0.5 * (lh + lf);
          W[side] += lh * g.b_m + 2 * dS; W[1] += lf * g.b_m;
        }
        ph = h; pf = f;
      }
      A += dA;
      cum[size_t(k)].push_back(A); mid_len[size_t(k)].push_back(len);
      row.height[j] = float(dA / len);
      for (int w = 0; w < 3; w++) row.wall[w][j + 1] = float(W[w]);
    }
    for (int j = 0; j <= kS; j++) row.share[j] = float(cum[size_t(k)][size_t(j)] / A);
  }
  // Mean flow along the slot, as energy per kg over the square of the shaft speed, halfway between what the rotor and what the
  // housing see of it. The speed against the rotor follows from the slices changing their share of the gas; the rotor adds its own.
  for (int k = 0; k <= kRows; k++) {
    Row& row = rows_[size_t(k)];
    const int k0 = (k + kRows - 1) % kRows, k1 = (k + 1) % kRows;
    const double A = cum[size_t(k)].back(), th = k * kRowStep - 3 * kPi, dir = g.rotor_angle(th);
    double S = 0;
    for (int j = 0; j < kS; j++) {
      auto q = [&](int i) { return -A * (cum[size_t(k1)][size_t(i)] / cum[size_t(k1)].back() - cum[size_t(k0)][size_t(i)] / cum[size_t(k0)].back()) / (2 * kRowStep); };  // m2 per rad
      const double h = row.height[j], len = mid_len[size_t(k)][size_t(j)], v = 0.5 * (q(j) + q(j + 1)) / std::max(h, 1e-4), psi = kSpan * (j + 0.5) / kS, r = g.flank_radius(psi);
      // rotor surface along the slot, taken at right angles to the radius: a third of the shaft speed, and the centre's own
      const double tx = -std::sin(dir + psi), ty = std::cos(dir + psi), surface = r / 3 + g.e_m * (-std::sin(kPi / 2 + th) * tx + std::cos(kPi / 2 + th) * ty);
      S += h * len / A * 0.25 * (v * v + (v + surface) * (v + surface));
    }
    row.flow = float(S);
  }
}
RotorChamber::At RotorChamber::at(double a) const {
  a = std::fmod(a, 6 * kPi); if (a < 0) a += 6 * kPi;
  const double x = a / kRowStep; const int i = std::min(int(x), kRows - 1);
  return {&rows_[size_t(i)], &rows_[size_t(i) + 1], x - i};
}
static double mix(float a, float b, double w) { return a + w * (double(b) - a); }
double RotorChamber::wall(int k, double a) const { const At r = at(a); return mix(r.a->wall[k][kS], r.b->wall[k][kS], r.w); }
// Metal between gas and coolant. Housing: 8 mm of aluminium with a chromed iron face, water at 365 K. Rotor: hollow iron,
// cooled by oil at 380 K. Estimates.
WorkingChamber::Cooling RotorChamber::cooling(int k) const {
  double A = 0;
  for (int i = 0; i < kRows; i += 10) A += rows_[size_t(i)].wall[k][kS] / (kRows / 10);
  return k == 1 ? Cooling{380, 3.0e-4, A} : Cooling{365, 1.8e-4, A};
}
double RotorChamber::driven_flow(double a, double omega) const { const At r = at(a); return slot_ * omega * omega * mix(r.a->flow, r.b->flow, r.w); }
double RotorChamber::height(double s, double a) const { return area_of(at(a), s, 1); }
double RotorChamber::area_of(const At& r, double s, double b) {
  const double x = std::clamp(s - 0.5, 0.0, kS - 1.0); const int j = std::min(int(x), kS - 2);
  const double lo = mix(r.a->height[j], r.b->height[j], r.w), hi = mix(r.a->height[j + 1], r.b->height[j + 1], r.w);
  double h = lo + (x - j) * (hi - lo);
  if (s < 0.5) h *= std::max(2 * s, 0.0); else if (s > kS - 0.5) h *= std::max(2 * (kS - s), 0.0);  // to nothing at the seal
  return h * b;
}
double RotorChamber::share(double s, double a) const {
  const At r = at(a); const double x = std::clamp(s, 0.0, double(kS)); const int j = std::min(int(x), kS - 1);
  const double lo = mix(r.a->share[j], r.b->share[j], r.w), hi = mix(r.a->share[j + 1], r.b->share[j + 1], r.w);
  return lo + (x - j) * (hi - lo);
}
double RotorChamber::gas_speed(double s, double a, double omega) const {
  const double d = 0.5 * kDeg;
  return -(share(s, a + d) - share(s, a - d)) / (2 * d) * omega * g_.volume(a - 3 * kPi) / (std::max(height(s, a), 1e-5) * g_.b_m);
}
double RotorChamber::find(const At& r, double want) const {
  int lo = 0, hi = kS;
  while (hi - lo > 1) { const int m = (lo + hi) / 2; if (mix(r.a->share[m], r.b->share[m], r.w) <= want) lo = m; else hi = m; }
  const double a = mix(r.a->share[lo], r.b->share[lo], r.w), b = mix(r.a->share[lo + 1], r.b->share[lo + 1], r.w);
  return lo + (b > a ? std::clamp((want - a) / (b - a), 0.0, 1.0) : 0.5);
}
double RotorChamber::plug_slice(int plug, double a) const {
  const double th = a - 3 * kPi;
  const Point h = g_.housing(kPlugAngle[plug]), c = g_.centre(th);
  double psi = std::remainder(std::atan2(h.y - c.y, h.x - c.x) - g_.rotor_angle(th) - kSpan / 2, 2 * kPi) + kSpan / 2;
  return psi / kSpan * kS;
}

// ---- flame ----
// The charge the flame has not reached lies in up to three stretches of the slot, and each keeps its mass until a front takes
// it. Where a front stands then follows from how much room that mass needs among the slices, so it is carried along by the
// gas, squeezed or drawn out as the slices change, and on top moves into the fresh gas at the flame's own speed.
void RotorChamber::ignite(Flame& f, double a, double V, double v_u, double unburned, double kernel) const {
  f.spark = a;
  const int first = plug_[0] ? 0 : 1;
  const double s = plug_slice(first, a);
  const double back = std::clamp(share(s, a), 0.0, 1.0);
  f.left[0] = unburned * back; f.left[1] = 0; f.left[2] = unburned * (1 - back);
  f.lit[first] = true; f.from[first] = kernel;
  (void)V; (void)v_u;
}
void RotorChamber::places(const Flame& f, const At& r, double V, double V_e, double second, double s[4]) const {
  const double rest = f.left[0] + f.left[1] + f.left[2], room = std::max(V - V_e, 0.0), per = rest > 0 ? room / rest / V : 0;  // share of volume per kg
  const double x0 = f.left[0] * per, x3 = 1 - f.left[2] * per, burned = V_e / V;
  s[0] = find(r, x0); s[3] = find(r, x3);
  if (f.lit[0] && f.lit[1]) { const double x1 = x0 + burned * second; s[1] = find(r, x1); s[2] = find(r, x1 + f.left[1] * per); }
  else s[1] = s[2] = s[0];
}
double RotorChamber::front_place(const Flame& f, int k, double V, double a, double v_u) const { double s[4]; places(f, at(a), V, V - (f.left[0] + f.left[1] + f.left[2]) * v_u, second(f), s); return s[k]; }
double RotorChamber::front(Flame& f, double V_e, double V, double a, double v_u, double grown) const {
  const At r = at(a);
  double s[4];
  const double part = second(f), own[2] = {V_e * (1 - part), V_e * part}, held = f.from[0] + f.from[1];
  const double sum = f.front[0] + f.front[1] + f.front[2] + f.front[3];
  // How far a flame gets in this step, times how much room its gas takes over what it took when fresh
  const double run = grown > 0 && sum > 0 && held > 0 ? 2 * grown / sum * std::max(V_e / (held * v_u), 1.0) : 0;
  places(f, r, V, V_e + grown, part, s);
  // A young flame is half a ball on the housing wall, then a disc between the walls, and only then two fronts across the slot.
  // One just lit doubles its size in a live step. The radius of a ball or disc grows evenly, so its mean area is known exactly.
  auto young = [&](int plug, double h) {
    const double v = std::max(own[plug], 1e-12), ball = 2 * kPi * std::pow(1.5 * v / kPi, 2.0 / 3), disc = 2 * std::sqrt(kPi * h * v), q = ball * run / (3 * v);
    const double ball_mean = ball * (1 + q + q * q / 3), disc_mean = disc * (1 + disc * run / (4 * v));
    return 0.5 * (v < 2 * kPi / 3 * h * h * h ? ball_mean : std::min(ball_mean, disc_mean));  // one half goes each way
  };
  for (double& x : f.front) x = 0;
  auto across = [&](double at_s) { return area_of(r, at_s, g_.b_m); };
  const double full0 = across(s[0]), full3 = across(s[3]);
  const int low = f.lit[1] ? 1 : 0, high = f.lit[0] ? 0 : 1;  // the trailing plug's flame lies on the trailing side
  if (f.left[0] > 0) f.front[0] = std::min(full0, young(low, full0 / g_.b_m));
  if (f.left[2] > 0) f.front[3] = std::min(full3, young(high, full3 / g_.b_m));
  if (f.left[1] > 0) { const double a1 = across(s[1]), a2 = across(s[2]); f.front[1] = std::min(a1, young(1, a1 / g_.b_m)); f.front[2] = std::min(a2, young(0, a2 / g_.b_m)); }
  if (grown > 0 && sum > 0) {  // no front takes more in this step than is left before it: two flames meet somewhere within a step
    const double most = v_u * sum / (2 * grown), mid = f.front[1] + f.front[2];  // m2 per kg
    f.front[0] = std::min(f.front[0], f.left[0] * most); f.front[3] = std::min(f.front[3], f.left[2] * most);
    if (mid > f.left[1] * most) { const double q = f.left[1] * most / mid; f.front[1] *= q; f.front[2] *= q; }
  }
  return f.front[0] + f.front[1] + f.front[2] + f.front[3];
}
void RotorChamber::advance(Flame& f, double gained, double unreached, double V, double a, double v_u) const {
  const double sum = f.front[0] + f.front[1] + f.front[2] + f.front[3];
  if (sum > 0 && gained > 0) {
    const double g = gained / sum;
    const int low = f.lit[1] ? 1 : 0, high = f.lit[0] ? 0 : 1;
    f.from[low] += g * f.front[0]; f.from[high] += g * f.front[3]; f.from[1] += g * f.front[1]; f.from[0] += g * f.front[2];
    f.left[0] = std::max(0.0, f.left[0] - g * f.front[0]); f.left[2] = std::max(0.0, f.left[2] - g * f.front[3]); f.left[1] = std::max(0.0, f.left[1] - g * (f.front[1] + f.front[2]));
  }
  double rest = f.left[0] + f.left[1] + f.left[2];
  if (unreached <= 0) { f.left[0] = f.left[1] = f.left[2] = 0; return; }
  if (rest > 0) for (double& x : f.left) x *= unreached / rest;  // seals and crevices take some too
  // the trailing plug, if the flame has not passed it yet
  if (plug_[0] && plug_[1] && !f.lit[1] && a >= f.spark + split_) {
    f.lit[1] = true;
    const double s = plug_slice(1, a), room = share(s, a) * V / v_u;  // kg of fresh gas between the trailing seal and the plug
    if (s > 0 && room < f.left[0]) {
      const double kernel = std::min(V / v_u * 4.0 / 3 * kPi * 1e-9 / V, 0.01 * f.left[0]), between = f.left[0] - room;
      f.left[0] = room; f.left[1] = between; f.from[1] = kernel;
    } else { f.lit[1] = false; f.spark = 1e9; }
  }
}
void RotorChamber::burned_walls(const Flame& f, double V_b, double V, double a, double wall[3]) const {
  const At r = at(a);
  const double rest = f.left[0] + f.left[1] + f.left[2];
  double s[4];
  places(f, r, V, rest > 0 ? std::min(V_b, V) : V, second(f), s);
  auto upto = [&](int k, double x) { const int j = std::min(int(x), kS - 1); const double lo = mix(r.a->wall[k][j], r.b->wall[k][j], r.w), hi = mix(r.a->wall[k][j + 1], r.b->wall[k][j + 1], r.w); return lo + (x - j) * (hi - lo); };
  for (int k = 0; k < 3; k++) wall[k] = std::max(0.0, upto(k, s[3]) - upto(k, s[2]) + upto(k, s[1]) - upto(k, s[0]));
}

// ---- ports ----
// Flow coefficient of a port with a sharp far edge. Heywood ch. 6.6 gives 0.6 to 0.8 for ports. Estimate, written before any run.
static constexpr double kPortFlow = 0.72;
RotorPorts::RotorPorts(const RotorGeometry& g, const EngineSpec& s) {
  auto shape = [&](const RotorPort& p) { auto t = p.peripheral ? peripheral(p.open_deg, p.close_deg) : side(g, p.open_deg, p.close_deg); for (double& v : t) v *= p.area_cm2 * 1e-4 * kPortFlow;
    if (p.bridge_cm2 > 0) { const auto b = side(g, p.bridge_open_deg, p.bridge_close_deg); for (size_t i = 0; i < t.size(); i++) t[i] += b[i] * p.bridge_cm2 * 1e-4 * kPortFlow; }
    return t; };
  for (auto& p : s.intake_ports) { stage_.push_back(shape(p)); from_rpm_.push_back(p.from_rpm); close_deg_.push_back(std::max(p.close_deg, p.bridge_close_deg)); }
  ex_ = shape(s.exhaust_port);
  opens_ = s.exhaust_port.open_deg * kDeg;
  full_ex_ = *std::max_element(ex_.begin(), ex_.end());
  set_speed(0);
}
void RotorPorts::set_speed(double rpm) {
  in_.assign(1081, 0.0); closes_ = 0; rpm_ = rpm;
  for (size_t k = 0; k < stage_.size(); k++) if (rpm >= from_rpm_[k]) { for (size_t i = 0; i < in_.size(); i++) in_[i] += stage_[k][i]; closes_ = std::max(closes_, close_deg_[k] * kDeg); }
  full_in_ = std::max(1e-9, *std::max_element(in_.begin(), in_.end()));
}
double RotorPorts::read(const std::vector<double>& t, double a) {
  double x = std::fmod(a / kDeg, 1080.0); if (x < 0) x += 1080;
  const int i = std::min(int(x), 1079);
  return t[size_t(i)] + (x - i) * (t[size_t(i) + 1] - t[size_t(i)]);
}
std::vector<double> RotorPorts::peripheral(double open, double close) {
  // in shaft degrees the leading seal crosses the hole from `open` on, the trailing seal leaves it at `close`, 360 later
  const double w = close - open - 360;
  if (w <= 0) throw std::runtime_error("a peripheral port stays open for more than 360 degrees: its own width comes on top");
  auto part = [&](double x) { x = std::clamp(x / w, 0.0, 1.0); const double c = 1 - 2 * x; return (std::acos(c) - c * std::sqrt(std::max(1 - c * c, 0.0))) / kPi; };
  std::vector<double> t(1081, 0.0);
  for (int i = 0; i <= 1080; i++) for (int turn = -1; turn <= 1; turn++) { const double x = i + 1080 * turn - open; t[size_t(i)] += part(x) - part(x - 360); }
  return t;
}
std::vector<double> RotorPorts::side(const RotorGeometry& g, double open, double close, std::vector<Point>* where) {
  // Which points of the side plate does this chamber uncover, and when? Looked at every 2 degrees on a 2 mm grid; the ends of
  // each point's window are then found to a small part of a degree.
  constexpr int kFlank = 480, kPolar = 1440;
  std::vector<double> flank(kFlank + 1), house(kPolar + 1);
  for (int i = 0; i <= kFlank; i++) flank[size_t(i)] = g.flank_radius(kSpan * i / kFlank);
  for (int i = 0; i <= kPolar; i++) { double lo = 2 * kPi * i / kPolar - 0.6, hi = lo + 1.2; const double want = 2 * kPi * i / kPolar; for (int k = 0; k < 40; k++) { const double a = 0.5 * (lo + hi); const Point h = g.housing(a); if (std::remainder(std::atan2(h.y, h.x) - want, 2 * kPi) < 0) lo = a; else hi = a; } const Point h = g.housing(lo); house[size_t(i)] = std::hypot(h.x, h.y); }
  auto open_to = [&](double x, double y, double a_deg) {
    const double th = a_deg * kDeg - 3 * kPi; const Point c = g.centre(th);
    double psi = std::atan2(y - c.y, x - c.x) - g.rotor_angle(th); psi -= 2 * kPi * std::floor(psi / (2 * kPi));
    if (psi >= kSpan) return false;
    const double q = psi / kSpan * kFlank; const int i = std::min(int(q), kFlank - 1);
    return std::hypot(x - c.x, y - c.y) > flank[size_t(i)] + (q - i) * (flank[size_t(i) + 1] - flank[size_t(i)]);
  };
  std::vector<double> t(1081, 0.0);
  const double step = 2e-3;
  struct Window { double from, to; };
  std::vector<double> add(1082, 0.0);
  double full = 0;
  auto window = [&](double lo, double hi, double x, double y, bool opening) { for (int k = 0; k < 12; k++) { const double m = 0.5 * (lo + hi); if (open_to(x, y, m) == opening) hi = m; else lo = m; } return 0.5 * (lo + hi); };
  std::vector<Window> w;
  std::vector<std::vector<Window>> chosen;
  for (double x = -(g.R_m + g.e_m) + step / 2; x < g.R_m + g.e_m; x += step) for (double y = -g.R_m + step / 2; y < g.R_m; y += step) {
    double pol = std::atan2(y, x); if (pol < 0) pol += 2 * kPi;
    const double q = pol / (2 * kPi) * kPolar; const int i = std::min(int(q), kPolar - 1);
    if (std::hypot(x, y) >= house[size_t(i)] + (q - i) * (house[size_t(i) + 1] - house[size_t(i)])) continue;
    // the chamber's whole cycle, from the middle of the time the port must be shut
    const double from = 0.5 * (open + close) - 540;
    bool was = open_to(x, y, from), ok = !was;
    w.clear();
    for (double a = from + 2; ok && a <= from + 1080; a += 2) {
      const bool now = open_to(x, y, a);
      if (now != was) { const double at = window(a - 2, a, x, y, now); if (at < open || at > close) ok = false; else if (now) w.push_back({at, close}); else if (!w.empty()) w.back().to = at; }
      was = now;
    }
    if (ok && !w.empty()) { chosen.push_back(w); if (where) where->push_back({x, y}); }
  }
  if (chosen.empty()) throw std::runtime_error("no place on the side plate is open to a chamber only between those angles");
  for (int i = 0; i <= 1080; i++) for (int turn = -1; turn <= 1; turn++) { const double a = i + 1080 * turn; if (a < open || a > close) continue; for (auto& c : chosen) for (auto& k : c) if (a >= k.from && a <= k.to) { t[size_t(i)] += 1; break; } }
  for (double v : t) full = std::max(full, v);
  for (double& v : t) v /= full;
  return t;
}
}  // namespace rl
