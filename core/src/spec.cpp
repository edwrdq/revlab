#include "spec.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include "cylinder.hpp"

namespace rl {
static double rotor_swept(const EngineSpec& s) { return 3 * std::sqrt(3.0) * s.eccentricity_mm * s.radius_mm * s.width_mm * 1e-9; }  // m3, one chamber
double EngineSpec::swept_m3() const { return rotary() ? rotor_swept(*this) * cylinders : displacement_m3(); }
double EngineSpec::displacement_m3() const { return rotary() ? rotor_swept(*this) * rotors : kPi / 4 * bore_mm * bore_mm * stroke_mm * 1e-9 * cylinders; }

double TuneMap::at(double r, double l, double none) const {
  if (v.empty()) return none;
  auto find = [](const std::vector<double>& a, double x, size_t& i, double& f) {
    i = 0; f = 0;
    if (a.size() < 2 || x <= a.front()) return;
    while (i + 2 < a.size() && x > a[i + 1]) i++;
    f = std::min((x - a[i]) / (a[i + 1] - a[i]), 1.0);
  };
  size_t i, j; double f, g;
  find(rpm, r, i, f); find(load, l, j, g);
  const size_t n = rpm.size();
  auto get = [&](size_t a, size_t b) { return v[std::min(b, load.size() - 1) * n + std::min(a, n - 1)]; };
  return (1 - g) * ((1 - f) * get(i, j) + f * get(i + 1, j)) + g * ((1 - f) * get(i, j + 1) + f * get(i + 1, j + 1));
}

static double wrap(double x, double m) { x = std::fmod(x, m); if (x < 0) x += m; return x > m - 1e-9 ? 0 : x; }

std::vector<double> EngineSpec::firing_angles_deg() const {
  if (rotary()) {  // each chamber a turn after the last, each rotor 360/N behind the one before
    std::vector<double> at;
    for (int i = 0; i < cylinders; i++) at.push_back(360.0 * (i % 3) + 360.0 / rotors * (i / 3));
    return at;
  }
  // cylinder i is at top centre when crank angle + pin angle = bank direction
  std::vector<double> at(size_t(cylinders), 0);
  auto tdc = [&](int i) { return wrap(bank_deg[size_t(bank[size_t(i)])] - pin_deg[size_t(i)], 360); };
  if (int(firing_order.size()) != cylinders) throw std::runtime_error("firing order has the wrong length");
  double last = tdc(firing_order[0] - 1), first = last;
  at[size_t(firing_order[0] - 1)] = last;
  for (size_t k = 1; k < firing_order.size(); k++) {
    const int c = firing_order[k] - 1;
    if (c < 0 || c >= cylinders) throw std::runtime_error("firing order names a cylinder that isn't there");
    double t = tdc(c);
    while (t < last + 1e-6) t += 360;  // the next time this piston is at the top
    at[size_t(c)] = last = t;
  }
  if (last - first >= 720 - 1e-6) throw std::runtime_error("this crank cannot fire in that order");
  const double one = at[0];
  for (double& a : at) a = wrap(a - one, 720);
  return at;
}
std::vector<double> EngineSpec::firing_intervals_deg() const {
  const auto a = firing_angles_deg();
  std::vector<double> d;
  for (size_t k = 0; k < firing_order.size(); k++) {
    const double x = a[size_t(firing_order[k] - 1)], y = a[size_t(firing_order[(k + 1) % firing_order.size()] - 1)];
    d.push_back(cylinders == 1 ? 720 : wrap(y - x, cycle_deg()));
  }
  return d;
}
std::string EngineSpec::title() const {
  static const char* l[] = {"Inline-", "V", "Flat-"};
  char b[96];
  if (rotary()) { snprintf(b, sizeof b, "%.1f L %d-rotor, %.0f cc \u00d7 %d", displacement_m3() * 1000, rotors, rotor_swept(*this) * 1e6, rotors); return b; }
  snprintf(b, sizeof b, "%.1f L %s, %g \u00d7 %g mm", displacement_m3() * 1000, cylinders == 1 ? "single" : (l[int(layout)] + std::to_string(cylinders)).c_str(), bore_mm, stroke_mm);
  return b;
}

// Mufflers of this kind pass gas between chambers through several perforated tubes with more area in total than the
// inlet pipe: half as much again. Estimate.
static constexpr double kMufflerPassage = 1.22;

CamSet blend_cam(double pct, double di, double de) {
  // 0 is a mild street cam, 100 a race cam. See DECISIONS.md.
  const double t = std::clamp(pct, 0.0, 100.0) / 100;
  CamSet c;
  c.intake = {225 + 75 * t, di * (0.24 + 0.12 * t), 114 - 10 * t};
  c.exhaust = {225 + 72 * t, de * (0.25 + 0.12 * t), 116 - 10 * t};
  return c;
}

namespace {
// Firing orders in common use. Cylinders are numbered along the crank for inline engines, bank by bank for V
// engines, and in opposed pairs (1 and 2 face each other) for flat ones.
std::vector<int> inline_order(int n) {
  switch (n) {
    case 1: return {1};
    case 2: return {1, 2};
    case 3: return {1, 3, 2};
    case 4: return {1, 3, 4, 2};
    case 5: return {1, 2, 4, 5, 3};
    case 6: return {1, 5, 3, 6, 2, 4};
    case 8: return {1, 6, 2, 5, 8, 3, 7, 4};
    default: break;
  }
  // others: every second cylinder, then the rest; even ones mirror so that pairs move together
  std::vector<int> o;
  if (n % 2) { for (int i = 1; i <= n; i += 2) o.push_back(i); for (int i = 2; i <= n; i += 2) o.push_back(i); return o; }
  std::vector<int> half;
  for (int i = 1; i <= n / 2; i += 2) half.push_back(i);
  for (int i = n / 2 - (n / 2) % 2; i >= 2; i -= 2) half.push_back(i);
  o = half;
  for (int h : half) o.push_back(n + 1 - h);
  return o;
}
}  // namespace

// Shorter ones can't be built. With half the bank angle h, two pistons near their lowest points meet in the middle of the V
// unless the wrist pin is R / tan h plus the skirt above the crank; the same goes for the lower ends of the bores. In a boxer
// the opposite rod's big end, 0.345 of the bore round, comes up to r + 0.345 B, and the pin it passes is 0.128 B thick. No preset is near these limits.
double EngineSpec::shortest_rod_mm() const {
  const double B = bore_mm, S = stroke_mm;
  if (layout == Layout::Flat) return S + 0.47 * B + 2;
  if (layout != Layout::V) return 0;
  const double h = bank_angle_deg / 2 * kPi / 180, up = 1 / std::tan(h);
  return std::max(S / 2 * std::cos(h) + 0.06 * B + B / 2 * up + 2, S / 2 - 0.06 * B + (B / 2 + 3) * up);
}
EngineSpec EngineSpec::make(Layout l, int n, double bore, double stroke, double cam, double header) {
  if (n < 1 || n > 12) throw std::runtime_error("cylinders must be 1 to 12");
  if (l != Layout::Inline && n % 2) throw std::runtime_error("V and flat engines need an even number of cylinders");
  EngineSpec s;
  s.layout = l; s.cylinders = n; s.bore_mm = bore; s.stroke_mm = stroke; s.header_mm = header;
  s.bank.assign(size_t(n), 0); s.pin_deg.assign(size_t(n), 0);
  const double even = 720.0 / n;
  auto even_pins = [&] {  // the crank that fires this order at even intervals
    for (size_t k = 0; k < size_t(n); k++) { const size_t c = size_t(s.firing_order[k] - 1); s.pin_deg[c] = wrap(s.bank_deg[size_t(s.bank[c])] - even * double(k), 360); }
  };
  if (l == Layout::Inline) {
    s.bank_deg = {0};
    s.firing_order = inline_order(n);
    even_pins();
  } else if (l == Layout::Flat) {
    s.bank_angle_deg = 180; s.bank_deg = {-90, 90};
    for (int i = 0; i < n; i++) s.bank[size_t(i)] = i % 2;
    // half the engine fires in the first turn, changing sides, and each opposite piston one turn later
    const int h = n / 2;
    for (int k = 0; k < h; k++) { const int pair = h == 2 ? k : (k * (h % 2 ? 2 : 1)) % h; s.firing_order.push_back(2 * pair + 1 + (h > 2 && k % 2 ? 1 : 0)); }
    for (int k = 0; k < h; k++) { const int c = s.firing_order[size_t(k)]; s.firing_order.push_back(c % 2 ? c + 1 : c - 1); }
    even_pins();
  } else {
    s.bank_angle_deg = n == 6 || n == 12 ? 60 : n == 10 ? 72 : 90;
    s.bank_deg = {-s.bank_angle_deg / 2, s.bank_angle_deg / 2};
    for (int i = 0; i < n; i++) s.bank[size_t(i)] = i >= n / 2;
    auto shared = [&](std::vector<double> throws) { for (int i = 0; i < n; i++) s.pin_deg[size_t(i)] = wrap(throws[size_t(i % (n / 2))], 360); };
    switch (n) {
      case 2: s.firing_order = {2, 1}; shared({0}); break;                                   // 270 and 450 degrees, as in 90 degree twins
      case 4: s.firing_order = {1, 3, 2, 4}; shared({0, 0}); break;                           // both throws together: 90, 270, 90, 270
      case 6: s.firing_order = {1, 4, 2, 5, 3, 6}; even_pins(); break;                        // split pins, even 120
      case 8: s.firing_order = {1, 5, 4, 8, 6, 3, 7, 2}; even_pins(); break;            // cross-plane, as Ford's 5.0: four shared pins, 90 degrees apart
      case 10: s.firing_order = {1, 6, 5, 10, 2, 7, 3, 8, 4, 9}; even_pins(); break;          // comes out as five shared pins
      default: s.firing_order = {1, 7, 5, 11, 3, 9, 6, 12, 2, 8, 4, 10}; even_pins(); break;  // two sixes on six shared pins
    }
  }
  const double Vcyl_L = kPi / 4 * bore * bore * stroke * 1e-6, Vtot = Vcyl_L * n;
  s.rod_mm = std::max(1.62 * stroke, s.shortest_rod_mm());
  s.valve_angle_deg = 50;
  s.intake_valve_mm = 0.405 * bore; s.exhaust_valve_mm = 0.35 * bore;
  s.cam_percent = cam;
  s.low = s.high = blend_cam(cam, s.intake_valve_mm, s.exhaust_valve_mm);
  s.phasing = {{0, 0}};
  // Pipes sized for gas speed: port area against valve head area, header and collector against that.
  const double ai = std::sqrt(2.0) * s.intake_valve_mm, ae = std::sqrt(2.0) * s.exhaust_valve_mm;  // one round pipe of two valve heads
  s.runner_mm = 330; s.runner_d0_mm = 0.98 * ai; s.runner_d1_mm = 0.88 * ai;
  s.plenum_L = std::max(1.5 * Vtot, 0.8);
  s.throttle_mm = 44 * std::sqrt(std::max(Vtot, 0.4)); s.duct_mm = 450; s.duct_d_mm = 1.15 * s.throttle_mm;
  s.header_d0_mm = 0.92 * ae; s.header_d1_mm = 0.98 * ae;
  s.exhausts = l != Layout::Inline && n >= 6 ? 2 : 1;
  const double Vsys = Vtot / s.exhausts;
  s.collector_L = 0.12 * Vsys + 0.05;
  s.pipe_mm = 1500; s.pipe_d_mm = 42 * std::sqrt(std::max(Vsys, 0.4)); s.muffler_L = 6 * std::max(Vsys, 0.5); s.muffler_pipe_mm = 250; s.tail_mm = 500; s.tail_d_mm = s.pipe_d_mm;
  s.recip_kg = 0.62 * std::pow(bore / 86, 2.6);
  s.inertia_kg_m2 = 0.06 + 0.045 * Vtot;
  s.muffler_pipe_d_mm = kMufflerPassage * s.pipe_d_mm;
  s.name = s.title();
  return s;
}

// A rotary from its rotor. Pipe sizes are estimates that follow from the port areas, set before any run.
EngineSpec EngineSpec::make_rotary(int n, double e, double R, double b) {
  if (n < 1 || n > 4) throw std::runtime_error("rotors must be 1 to 4");
  if (R < 6 * e) throw std::runtime_error("the generating radius must be at least six eccentricities, or the seals lean more than 30 degrees");
  EngineSpec s;
  s.layout = Layout::Rotary; s.rotors = n; s.cylinders = 3 * n; s.eccentricity_mm = e; s.radius_mm = R; s.width_mm = b; s.compression = 10;
  s.bank.assign(size_t(3 * n), 0); s.pin_deg.assign(size_t(3 * n), 0); s.bank_deg = {0};
  const double scale = e * R * b / (15.0 * 105 * 80);
  s.intake_ports = {{10.1 * scale, 3, 335, 0, false}, {7.8 * scale, 12, 306, 0, false}};
  s.exhaust_port = {19 * scale, 760, 1077, 0, false};
  s.size_rotary_pipes();
  s.exhausts = 1;
  s.redline_rpm = 9000; s.limit_rpm = 9300; s.idle_rpm = 850;
  const auto at = s.firing_angles_deg();
  for (int i = 0; i < 3 * n; i++) s.firing_order.push_back(i + 1);
  std::stable_sort(s.firing_order.begin(), s.firing_order.end(), [&](int p, int q) { return at[size_t(p - 1)] < at[size_t(q - 1)]; });
  s.recip_kg = 0;
  s.name = s.title();
  return s;
}
void EngineSpec::size_rotary_pipes() {
  double in = 0;
  for (auto& p : intake_ports) in += p.area_cm2;
  auto round_mm = [](double cm2) { return 2 * std::sqrt(cm2 / kPi) * 10; };
  const double Vtot = displacement_m3() * 1e3;
  // Every intake port has its own runner. These are the widths of one pipe for all of them, which runner_share() divides. It is
  // narrower at the port, where the wall bends the flow into the side plate.
  runner_mm = 420; runner_d1_mm = round_mm(0.95 * in); runner_d0_mm = round_mm(1.1 * in);
  plenum_L = std::max(2.0 * Vtot, 1.0);
  throttle_mm = 58 * std::sqrt(std::max(Vtot, 0.4)); duct_mm = 450; duct_d_mm = 1.15 * throttle_mm;  // a chamber breathes every turn: 1.3 times the plate of a piston engine of this name
  header_mm = 450; header_d0_mm = round_mm(exhaust_port.area_cm2 > 0 ? 0.9 * exhaust_port.area_cm2 : 12); header_d1_mm = header_d0_mm;
  collector_L = 0.25 * Vtot + 0.05;
  pipe_mm = 1500; pipe_d_mm = 52 * std::sqrt(std::max(Vtot, 0.4)); muffler_L = 9 * std::max(Vtot, 0.5); muffler_pipe_mm = 250; tail_mm = 500; tail_d_mm = pipe_d_mm;
  muffler_pipe_d_mm = kMufflerPassage * pipe_d_mm;
  inertia_kg_m2 = 0.06 + 0.045 * Vtot;
}

static RotorPort rotor_port(const Json& j, bool intake) {
  RotorPort p;
  p.area_cm2 = j.at("area_cm2").num; p.from_rpm = j.get("from_rpm", 0.0); p.peripheral = std::string(j.get("kind", "side")) == "peripheral";
  if (intake) { p.open_deg = j.at("opens_atdc").num; p.close_deg = 270 + j.at("closes_abdc").num; }
  if (const Json* b = j.find("bridge")) { p.bridge_cm2 = b->at("area_cm2").num; p.bridge_open_deg = b->at("opens_atdc").num; p.bridge_close_deg = 270 + b->at("closes_abdc").num; }
  if (!intake) { p.open_deg = 810 - j.at("opens_bbdc").num; p.close_deg = 1080 + j.at("closes_atdc").num; }
  return p;
}
static Lobe lobe(const Json& j) { return {j.at("duration_deg").num, j.at("lift_mm").num, j.at("centre_deg").num}; }

static void numbers(EngineSpec& s, const Json& j) {
  struct { const char* k; double* v; } f[] = {
    {"header_mm", &s.header_mm}, {"split_deg", &s.split_deg}, {"rod_mm", &s.rod_mm}, {"pin_offset_mm", &s.pin_offset_mm}, {"compression", &s.compression}, {"valve_angle_deg", &s.valve_angle_deg},
    {"intake_valve_mm", &s.intake_valve_mm}, {"exhaust_valve_mm", &s.exhaust_valve_mm}, {"crossover_rpm", &s.crossover_rpm},
    {"runner_mm", &s.runner_mm}, {"runner_d0_mm", &s.runner_d0_mm}, {"runner_d1_mm", &s.runner_d1_mm}, {"plenum_L", &s.plenum_L}, {"throttle_mm", &s.throttle_mm},
    {"duct_mm", &s.duct_mm}, {"duct_d_mm", &s.duct_d_mm}, {"duct_loss", &s.duct_loss}, {"header_d0_mm", &s.header_d0_mm}, {"header_d1_mm", &s.header_d1_mm},
    {"collector_L", &s.collector_L}, {"secondary_mm", &s.secondary_mm}, {"secondary_d_mm", &s.secondary_d_mm}, {"pipe_mm", &s.pipe_mm}, {"pipe_d_mm", &s.pipe_d_mm}, {"pipe_loss", &s.pipe_loss},
    {"muffler_L", &s.muffler_L}, {"muffler_pipe_mm", &s.muffler_pipe_mm}, {"muffler_pipe_d_mm", &s.muffler_pipe_d_mm}, {"tail_mm", &s.tail_mm}, {"tail_d_mm", &s.tail_d_mm},
    {"octane", &s.octane}, {"afr", &s.afr}, {"idle_rpm", &s.idle_rpm}, {"redline_rpm", &s.redline_rpm}, {"limit_rpm", &s.limit_rpm}, {"inertia_kg_m2", &s.inertia_kg_m2}, {"recip_kg", &s.recip_kg},
    {"ignition_deg", &s.ignition_deg}, {"boost_bar", &s.boost_bar}, {"turbo_inertia", &s.turbo_inertia}, {"compressor_mm", &s.compressor_mm}, {"turbine_cm2", &s.turbine_cm2}, {"intercooler", &s.intercooler}};
  for (auto& x : f) *x.v = j.get(x.k, *x.v);
  auto map = [&](const char* k, TuneMap& m) {
    const Json* q = j.find(k);
    if (!q) return;
    m.rpm = q->at("rpm").numbers(); m.load = q->at("load_bar").numbers(); m.v.clear();
    for (auto& row : q->at("rows").arr) for (double x : row.numbers()) m.v.push_back(x);
    if (m.rpm.empty() || m.load.empty() || m.v.size() != m.rpm.size() * m.load.size()) throw std::runtime_error(std::string(k) + " needs a row for each load and a value for each speed");
    for (auto* a : {&m.rpm, &m.load}) for (size_t i = 1; i < a->size(); i++) if ((*a)[i] <= (*a)[i - 1]) throw std::runtime_error(std::string(k) + ": speeds and loads must rise");
  };
  map("ignition_map", s.ignition_map); map("fuel_map", s.fuel_map);
  if (!j.find("muffler_pipe_d_mm")) s.muffler_pipe_d_mm = kMufflerPassage * s.pipe_d_mm;
}

EngineSpec EngineSpec::from_json(const Json& j) {
  const std::string lay = j.get("layout", "inline");
  if (lay == "rotary") {
    EngineSpec s = make_rotary(int(j.at("rotors").num), j.get("eccentricity_mm", 15.0), j.get("radius_mm", 105.0), j.get("width_mm", 80.0));
    const std::string set = j.get("port", "side");
    if (set == "bridge" || set == "peripheral") {  // the sets of the bridge and peripheral presets, scaled with the size of the rotor
      const double k = s.eccentricity_mm * s.radius_mm * s.width_mm / (15.0 * 105 * 80);
      if (set == "bridge") { s.intake_ports = {{6.09 * k, 45, 320, 0, false}, {9.29 * k, 32, 320, 0, false, 3.5 * k, -90, 290}}; s.exhaust_port = {9.5 * k, 735, 1128, 0, true}; s.idle_rpm = 1200; }
      else { s.intake_ports = {{16 * k, -86, 345, 0, true}}; s.exhaust_port = {13 * k, 737, 1145, 0, true}; s.idle_rpm = 1500; s.runner_throttles = true; }
    } else if (set != "side") throw std::runtime_error("port must be side, bridge or peripheral");
    if (auto* p = j.find("intake_ports")) { s.intake_ports.clear(); for (auto& x : p->arr) s.intake_ports.push_back(rotor_port(x, true)); }
    if (auto* p = j.find("exhaust_port")) s.exhaust_port = rotor_port(*p, false);
    s.size_rotary_pipes();
    s.id = j.get("id", ""); s.name = j.get("name", s.name.c_str());
    numbers(s, j);
    if (j.find("throttles")) s.runner_throttles = std::string(j.get("throttles", "one")) == "runners";
    return s;
  }
  const Layout l = lay == "v" ? Layout::V : lay == "flat" ? Layout::Flat : Layout::Inline;
  if (lay != "v" && lay != "flat" && lay != "inline") throw std::runtime_error("layout must be inline, v, flat or rotary");
  EngineSpec s = make(l, int(j.at("cylinders").num), j.at("bore_mm").num, j.at("stroke_mm").num, j.get("cam_percent", 58.0), j.get("header_mm", 620.0));
  if (std::string(j.get("crank", "")) == "flat-plane") {
    if (l != Layout::V || s.cylinders != 8) throw std::runtime_error("a flat-plane crank is a choice for the V8 only");
    s.firing_order = {1, 5, 3, 7, 4, 8, 2, 6}; s.pin_deg = {315, 135, 135, 315, 315, 135, 135, 315};
  }
  s.id = j.get("id", "");
  s.name = j.get("name", s.name.c_str());
  numbers(s, j);
  s.intake_valves = int(j.get("intake_valves", double(s.intake_valves))); s.exhaust_valves = int(j.get("exhaust_valves", double(s.exhaust_valves)));
  s.exhausts = int(j.get("exhausts", double(s.exhausts)));
  const std::string who = j.get("measured", "f20b");
  if (who != "f20c" && who != "f20b" && who != "none") throw std::runtime_error("measured must be f20c, f20b or none");
  s.measured = who == "f20c" ? Measured::F20C : who == "none" ? Measured::None : Measured::F20B;
  if (auto* c = j.find("crank_pins_deg")) s.pin_deg = c->numbers();
  if (auto* c = j.find("firing_order")) { s.firing_order.clear(); for (double v : c->numbers()) s.firing_order.push_back(int(v)); }
  if (auto* c = j.find("bank")) { s.bank.clear(); for (double v : c->numbers()) s.bank.push_back(int(v)); }
  if (auto* c = j.find("bank_angle_deg")) { s.bank_angle_deg = c->num; s.bank_deg = {-c->num / 2, c->num / 2}; }
  if (!j.find("rod_mm")) s.rod_mm = std::max(1.62 * s.stroke_mm, s.shortest_rod_mm());
  if (int(s.pin_deg.size()) != s.cylinders || int(s.bank.size()) != s.cylinders) throw std::runtime_error("crank_pins_deg and bank need one entry per cylinder");
  if (auto* c = j.find("cams")) {
    const Json& lo = c->at("low");
    s.low = {lobe(lo.at("intake")), lobe(lo.at("exhaust"))};
    const Json& hi = c->find("high") ? c->at("high") : lo;
    s.high = {lobe(hi.at("intake")), lobe(hi.at("exhaust"))};
  }
  if (auto* c = j.find("phasing_rpm_deg")) { s.phasing.clear(); for (auto& p : c->arr) s.phasing.emplace_back(p.arr.at(0).num, p.arr.at(1).num); }
  if (auto* c = j.find("header_pairs")) for (auto& g : c->arr) { s.header_pairs.emplace_back(); for (double v : g.numbers()) s.header_pairs.back().push_back(int(v)); }
  s.firing_angles_deg();  // throws when the crank and the order disagree
  return s;
}
EngineSpec EngineSpec::load(const std::string& path) {
  try { return from_json(Json::parse(read_file(path))); }
  catch (const std::exception& e) { throw std::runtime_error(path + ": " + e.what()); }
}
}  // namespace rl
