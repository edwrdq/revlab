#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include "rotor.hpp"

namespace rl {
namespace {
constexpr int kCodeVersion = 2, kFileVersion = 1;
using S = EngineSpec;
void drop(Json& j, const char* k) { j.obj.erase(std::remove_if(j.obj.begin(), j.obj.end(), [&](auto& p) { return p.first == k; }), j.obj.end()); }
double number(const std::string& t, double bad = NAN) { char* e = nullptr; const double v = std::strtod(t.c_str(), &e); return e == t.c_str() || *e || !std::isfinite(v) ? bad : v; }
std::string upper(std::string s) { for (char& c : s) c = char(toupper(c)); return s; }
std::string lower(std::string s) { for (char& c : s) c = char(tolower(c)); return s; }

Json lobe(const Lobe& l) { return Json::object().set("duration_deg", l.duration_deg).set("lift_mm", l.lift_mm).set("centre_deg", l.centre_deg); }
Json cams(const CamSet& lo, const CamSet& hi) {
  auto set = [](const CamSet& c) { return Json::object().set("intake", lobe(c.intake)).set("exhaust", lobe(c.exhaust)); };
  return Json::object().set("low", set(lo)).set("high", set(hi));
}
Json port(const RotorPort& p, bool in) {
  Json j = Json::object(); j.set("area_cm2", p.area_cm2);
  if (in) j.set("opens_atdc", p.open_deg).set("closes_abdc", p.close_deg - 270); else j.set("opens_bbdc", 810 - p.open_deg).set("closes_atdc", p.close_deg - 1080);
  if (p.peripheral) j.set("kind", "peripheral");
  if (p.from_rpm > 0) j.set("from_rpm", p.from_rpm);
  if (p.bridge_cm2 > 0) j.set("bridge", Json::object().set("area_cm2", p.bridge_cm2).set("opens_atdc", p.bridge_open_deg).set("closes_abdc", p.bridge_close_deg - 270));
  return j;
}
void put_ports(Json& f, const S& s) {
  Json a = Json::array(); for (auto& p : s.intake_ports) a.arr.push_back(port(p, true));
  f.set("intake_ports", a).set("exhaust_port", port(s.exhaust_port, false)).set("throttles", s.runner_throttles ? "runners" : "one");
}
// A field of the spec that has a plain number in the file
Param field(const char* cmd, const char* label, const char* part, int kind, double lo, double hi, double step, double def, const char* unit, bool more, double S::*m, const char* key) {
  return {cmd, label, part, kind, lo, hi, step, def, unit, more, [m](const S& s) { return s.*m; }, [key](Json& f, const S&, double v) { f.set(key, v); }};
}
Param cam(const char* cmd, const char* label, bool high, bool exhaust, double Lobe::*m, double lo, double hi, double step, const char* unit) {
  auto pick = [=](auto& s) -> auto& { auto& c = high ? s.high : s.low; return exhaust ? c.exhaust : c.intake; };
  return {cmd, label, "Cams", Param::Piston, lo, hi, step, 0, unit, true, [=](const S& s) { return pick(s).*m; },
          [=](Json& f, const S& now, double v) { S s = now; const bool same = !(now.crossover_rpm > 0) && !high; pick(s).*m = v; f.set("cams", cams(s.low, same ? s.low : s.high)); }};
}
Param rotor_port(const char* cmd, const char* label, int k, double RotorPort::*m, double lo, double hi, double step, const char* unit, double off) {
  auto pick = [=](auto& s) -> auto& { return k < 0 ? s.exhaust_port : s.intake_ports[size_t(k)]; };
  return {cmd, label, "Ports", Param::Rotary, lo, hi, step, 0, unit, true, [=](const S& s) { return k < int(s.intake_ports.size()) ? pick(s).*m * (off == 810 ? -1 : 1) + (off == 810 ? 810 : -off) : NAN; },
          [=](Json& f, const S& now, double v) { S s = now; pick(s).*m = off == 810 ? 810 - v : v + off; put_ports(f, s); }};
}
}  // namespace

const std::vector<Param>& params() {
  constexpr int P = Param::Piston, R = Param::Rotary, B = Param::Both;
  static const std::vector<Param> list = {
    {"CYL", "Cylinders", "Block", P, 1, 12, 1, 4, "", false, [](const S& s) { return double(s.cylinders); }, [](Json& f, const S&, double v) { f.set("cylinders", v); }},
    field("BORE", "Bore", "Block", P, 60, 110, 1, 86, "mm", false, &S::bore_mm, "bore_mm"),
    field("STROKE", "Stroke", "Block", P, 55, 110, 1, 86, "mm", false, &S::stroke_mm, "stroke_mm"),
    field("ROD", "Rod length", "Block", P, 90, 240, 1, 0, "mm", true, &S::rod_mm, "rod_mm"),
    field("BANK", "Bank angle", "Block", P, 45, 120, 1, 0, "deg", true, &S::bank_angle_deg, "bank_angle_deg"),
    {"ROTORS", "Rotors", "Block", R, 1, 4, 1, 2, "", false, [](const S& s) { return double(s.rotors); }, [](Json& f, const S&, double v) { f.set("rotors", v); }},
    field("ECC", "Eccentricity", "Rotor", R, 11, 17, 0.5, 15, "mm", false, &S::eccentricity_mm, "eccentricity_mm"),
    field("RAD", "Generating radius", "Rotor", R, 85, 120, 1, 105, "mm", false, &S::radius_mm, "radius_mm"),
    field("WIDTH", "Rotor width", "Rotor", R, 50, 90, 1, 80, "mm", false, &S::width_mm, "width_mm"),
    field("CR", "Compression", "Piston", B, 8, 14, 0.1, 11, ":1", false, &S::compression, "compression"),
    {"CAM", "Cam profile", "Cams", P, 0, 100, 1, 58, "%", false, [](const S& s) { return s.cam_percent; },
     [](Json& f, const S&, double v) { f.set("cam_percent", v); drop(f, "cams"); drop(f, "crossover_rpm"); drop(f, "phasing_rpm_deg"); }},
    field("IVALVE", "Intake valve", "Cams", P, 18, 50, 0.5, 0, "mm", true, &S::intake_valve_mm, "intake_valve_mm"),
    field("EVALVE", "Exhaust valve", "Cams", P, 16, 45, 0.5, 0, "mm", true, &S::exhaust_valve_mm, "exhaust_valve_mm"),
    field("XOVER", "High cams from", "Cams", P, 0, 10000, 100, 0, "rpm", true, &S::crossover_rpm, "crossover_rpm"),
    cam("LID", "Low intake, duration", false, false, &Lobe::duration_deg, 180, 320, 1, "deg"), cam("LIL", "Low intake, lift", false, false, &Lobe::lift_mm, 4, 16, 0.1, "mm"), cam("LIC", "Low intake, centre", false, false, &Lobe::centre_deg, 90, 140, 1, "deg"),
    cam("LED", "Low exhaust, duration", false, true, &Lobe::duration_deg, 180, 320, 1, "deg"), cam("LEL", "Low exhaust, lift", false, true, &Lobe::lift_mm, 4, 16, 0.1, "mm"), cam("LEC", "Low exhaust, centre", false, true, &Lobe::centre_deg, 90, 140, 1, "deg"),
    cam("HID", "High intake, duration", true, false, &Lobe::duration_deg, 180, 320, 1, "deg"), cam("HIL", "High intake, lift", true, false, &Lobe::lift_mm, 4, 16, 0.1, "mm"), cam("HIC", "High intake, centre", true, false, &Lobe::centre_deg, 90, 140, 1, "deg"),
    cam("HED", "High exhaust, duration", true, true, &Lobe::duration_deg, 180, 320, 1, "deg"), cam("HEL", "High exhaust, lift", true, true, &Lobe::lift_mm, 4, 16, 0.1, "mm"), cam("HEC", "High exhaust, centre", true, true, &Lobe::centre_deg, 90, 140, 1, "deg"),
    rotor_port("IN1OPEN", "Port 1 opens, after top", 0, &RotorPort::open_deg, -100, 80, 1, "deg", 0), rotor_port("IN1CLOSE", "Port 1 closes, after bottom", 0, &RotorPort::close_deg, 20, 90, 1, "deg", 270), rotor_port("IN1FROM", "Port 1 works from", 0, &RotorPort::from_rpm, 0, 9000, 100, "rpm", 0),
    rotor_port("IN2OPEN", "Port 2 opens, after top", 1, &RotorPort::open_deg, -100, 80, 1, "deg", 0), rotor_port("IN2CLOSE", "Port 2 closes, after bottom", 1, &RotorPort::close_deg, 20, 90, 1, "deg", 270), rotor_port("IN2FROM", "Port 2 works from", 1, &RotorPort::from_rpm, 0, 9000, 100, "rpm", 0),
    rotor_port("IN3OPEN", "Port 3 opens, after top", 2, &RotorPort::open_deg, -100, 80, 1, "deg", 0), rotor_port("IN3CLOSE", "Port 3 closes, after bottom", 2, &RotorPort::close_deg, 20, 90, 1, "deg", 270), rotor_port("IN3FROM", "Port 3 works from", 2, &RotorPort::from_rpm, 0, 9000, 100, "rpm", 0),
    rotor_port("EXOPEN", "Exhaust opens, before bottom", -1, &RotorPort::open_deg, 20, 90, 1, "deg", 810), rotor_port("EXCLOSE", "Exhaust closes, after top", -1, &RotorPort::close_deg, -10, 80, 1, "deg", 1080),
    // What part 1 found: the torque peak moves the wrong way with this length. BLOCKED.md
    field("HDR", "Header length, unvalidated", "Headers", B, 350, 1000, 10, 620, "mm", false, &S::header_mm, "header_mm"),
    field("RUNNER", "Intake runner length", "Headers", B, 100, 700, 10, 0, "mm", true, &S::runner_mm, "runner_mm"),
    field("BOOST", "Boost", "Turbo", B, 0, 1.5, 0.05, 0, "bar", false, &S::boost_bar, "boost_bar"),
    field("COMP", "Compressor wheel, 0 fits one", "Turbo", B, 0, 120, 1, 0, "mm", true, &S::compressor_mm, "compressor_mm"),
    field("TURB", "Turbine throat, 0 fits one", "Turbo", B, 0, 40, 0.5, 0, "cm\u00b2", true, &S::turbine_cm2, "turbine_cm2"),
    field("IGN", "Ignition advance", "Engine computer", B, -10, 12, 1, 1, "deg", false, &S::ignition_deg, "ignition_deg"),
    field("SPLIT", "Trailing split", "Engine computer", R, 0, 20, 1, 10, "deg", false, &S::split_deg, "split_deg"),
    field("AFR", "Air to fuel", "Engine computer", B, 10.5, 15, 0.1, 12.8, "", false, &S::afr, "afr"),
    {"LIM", "Rev limit", "Engine computer", B, 5000, 11000, 100, 8400, "rpm", false, [](const S& s) { return s.limit_rpm; }, [](Json& f, const S&, double v) { f.set("limit_rpm", v).set("redline_rpm", v - 300); }},
    field("OCTANE", "Fuel octane", "Engine computer", B, 80, 110, 1, 95, "RON", true, &S::octane, "octane"),
  };
  return list;
}
static const Param* find_param(const std::string& cmd) { for (auto& p : params()) if (cmd == p.cmd) return &p; return nullptr; }
std::string Model::short_number(double v) { char b[32]; snprintf(b, sizeof b, "%.6g", v == 0 ? 0.0 : v); return b; }

Model::Model() {
  file_ = Json::object();
  file_.set("layout", "inline").set("cylinders", 4).set("bore_mm", 86).set("stroke_mm", 86).set("compression", 11).set("cam_percent", 58).set("header_mm", 620)
       .set("ignition_deg", 1).set("afr", 12.8).set("boost_bar", 0).set("redline_rpm", 8100).set("limit_rpm", 8400);
  base_ = file_; spec_ = EngineSpec::from_json(file_);
}
Model Model::example(const std::string& id, const Loader& load) {
  Model m; m.file_ = load(id); m.spec_ = EngineSpec::from_json(m.file_); m.base_ = m.file_; m.base_id_ = id;
  return m;
}
Json Model::plain(const EngineSpec& s, const Json& from) {
  Json j = Json::object();
  if (s.rotary()) j.set("layout", "rotary").set("rotors", s.rotors).set("eccentricity_mm", s.eccentricity_mm).set("radius_mm", s.radius_mm).set("width_mm", s.width_mm).set("split_deg", s.split_deg);
  else { static const char* l[] = {"inline", "v", "flat"}; j.set("layout", l[int(s.layout)]).set("cylinders", s.cylinders).set("bore_mm", s.bore_mm).set("stroke_mm", s.stroke_mm).set("cam_percent", s.cam_percent); if (s.measured != Measured::F20B) j.set("measured", s.measured == Measured::F20C ? "f20c" : "none"); }
  j.set("compression", s.compression).set("header_mm", s.header_mm).set("ignition_deg", s.ignition_deg).set("afr", s.afr).set("boost_bar", s.boost_bar).set("redline_rpm", s.redline_rpm).set("limit_rpm", s.limit_rpm).set("octane", s.octane);
  for (const char* k : {"ignition_map", "fuel_map"}) if (const Json* m = from.find(k)) j.set(k, *m);
  return j;
}
bool Model::accept(Json next, std::vector<Line>& out) {
  try { EngineSpec s = EngineSpec::from_json(next); if (s.rotary() && !next.find("name")) s.name = s.title(); spec_ = s; file_ = std::move(next); return true; }
  catch (const std::exception& e) { out.push_back({std::string("  Not possible: ") + e.what() + ".", true}); return false; }
}

void Model::set_param(const Param& p, const std::string& text, std::vector<Line>& out) {
  const bool rotary = spec_.rotary();
  if (!(p.kind & (rotary ? Param::Rotary : Param::Piston))) {
    out.push_back({std::string("  ") + p.cmd + (rotary ? " doesn't apply to a rotary." : " is for rotaries. LAYOUT,ROTARY selects one."), true}); return;
  }
  const std::string cmd = p.cmd;
  double v = number(text), lo = p.lo, hi = p.hi, step = p.step; std::string why;
  if (std::isnan(v)) { out.push_back({std::string("  ") + p.label + " needs a number, " + short_number(lo) + " to " + short_number(hi) + ".", true}); return; }
  if (std::isnan(p.get(spec_))) { out.push_back({std::string("  This engine has no ") + (cmd[2] == '3' ? "third" : "second") + " intake port.", true}); return; }
  const bool pairs = cmd == "CYL" && spec_.layout != Layout::Inline;
  if (pairs) { lo = 2; step = 2; }
  if (cmd == "BANK" && spec_.layout != Layout::V) { out.push_back({"  Only V engines have a bank angle.", true}); return; }
  if (rotary && cmd == "CR") {
    lo = 7.5; hi = 11;
    RotorGeometry g; g.e_m = spec_.eccentricity_mm * 1e-3; g.R_m = spec_.radius_mm * 1e-3; g.b_m = spec_.width_mm * 1e-3;
    const double most = std::floor(10 * g.largest_compression()) / 10;
    if (most < hi) { hi = most; why = "The flank of this rotor allows no more."; }
  }
  if (cmd == "ECC" && spec_.radius_mm / 6 < hi) { hi = std::floor(2 * spec_.radius_mm / 6) / 2; why = "More would lean the apex seals past 30 degrees: the radius must be six times this."; }
  if (cmd == "RAD" && 6 * spec_.eccentricity_mm > lo) { lo = std::ceil(6 * spec_.eccentricity_mm); why = "Less would lean the apex seals past 30 degrees: it must be six times the eccentricity."; }
  if (cmd == "ROD" && std::max(1.3 * spec_.stroke_mm, spec_.shortest_rod_mm()) > lo) { lo = std::ceil(std::max(1.3 * spec_.stroke_mm, spec_.shortest_rod_mm())); why = "A shorter rod would hit the piston skirt or the bore."; }
  double q = exact_ ? std::clamp(v, lo, hi) : std::round(std::clamp(v, lo, hi) / step) * step;
  if (!exact_ && q > hi + 1e-9) q -= step;
  if (!exact_ && q < lo - 1e-9) q += step;
  q = std::round(q * 1000) / 1000;
  const bool out_of_range = v < lo - 1e-9 || v > hi + 1e-9;
  Json next = file_;
  const bool same = std::fabs(q - p.get(spec_)) < 1e-9 && !(cmd == "CAM" && own_cams());
  if (!same) {
    if (cmd == "CYL") {
      if (base_id_.empty()) { next.set("cylinders", q); for (const char* k : {"crank", "firing_order", "crank_pins_deg"}) drop(next, k); }
      else { S s = spec_; s.cylinders = int(q); next = plain(s, file_); if (own_cams()) next.set("cam_percent", 58); out.push_back({"  Valves, cams and pipes of the example no longer fit. They now follow from bore, stroke and layout."}); }
    }
    else p.put(next, spec_, q);
    if (cmd == "CAM" && own_cams()) out.push_back({"  The example's own cams are replaced by the profile."});
    if (rotary && (cmd == "ECC" || cmd == "RAD" || cmd == "WIDTH" || cmd == "ROTORS") && own_ports()) { drop(next, "intake_ports"); drop(next, "exhaust_port"); drop(next, "throttles"); drop(next, "idle_rpm"); next.set("port", "side"); out.push_back({"  The example's own ports are replaced by side ports for this rotor. PORT chooses others."}); }
    if (rotary && (cmd == "ECC" || cmd == "RAD" || cmd == "WIDTH")) {  // keep the compression possible
      RotorGeometry g; g.e_m = (cmd == "ECC" ? q : spec_.eccentricity_mm) * 1e-3; g.R_m = (cmd == "RAD" ? q : spec_.radius_mm) * 1e-3; g.b_m = (cmd == "WIDTH" ? q : spec_.width_mm) * 1e-3;
      const double most = std::floor(10 * g.largest_compression()) / 10;
      if (spec_.compression > most) { next.set("compression", most); out.push_back({"  Compression is now " + short_number(most) + ": the flank of this rotor allows no more.", true}); }
    }
    std::vector<Line> notes; notes.swap(out);
    if (cmd == "CYL") base_id_.clear();
    if (!accept(next, out)) return;
    out.push_back({"> " + cmd + "," + short_number(q)}); out.insert(out.end(), notes.begin(), notes.end());
  }
  if (out_of_range) { if (same) out.push_back({"> " + cmd + "," + short_number(q)}); out.push_back({std::string("  ") + p.label + " runs from " + short_number(lo) + " to " + short_number(hi) + ". Used " + short_number(q) + "." + (why.empty() ? "" : " " + why), true}); }
}

// Tables over speed, and speed and load
static const std::vector<double>& map_rpm() { static const std::vector<double> r{1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000}; return r; }
static const std::vector<double>& map_load() { static const std::vector<double> l{0.5, 1, 1.5, 2}; return l; }
static TuneMap open_map(const TuneMap& m, double none) { if (!m.empty()) return m; TuneMap n; n.rpm = map_rpm(); n.load = map_load(); n.v.assign(n.rpm.size() * n.load.size(), none); return n; }
static Json map_json(const TuneMap& m) {
  Json rows = Json::array(); for (size_t j = 0; j < m.load.size(); j++) rows.arr.push_back(Json::list(std::vector<double>(m.v.begin() + long(j * m.rpm.size()), m.v.begin() + long((j + 1) * m.rpm.size()))));
  return Json::object().set("rpm", Json::list(m.rpm)).set("load_bar", Json::list(m.load)).set("rows", rows);
}
static size_t nearest(const std::vector<double>& a, double x) { size_t k = 0; for (size_t i = 0; i < a.size(); i++) if (std::fabs(a[i] - x) < std::fabs(a[k] - x)) k = i; return k; }
static double phase_at(const EngineSpec& s, double rpm) {
  const auto& p = s.phasing; if (p.empty()) return 0;
  if (rpm <= p.front().first) return p.front().second;
  for (size_t i = 1; i < p.size(); i++) if (rpm <= p[i].first) return p[i - 1].second + (rpm - p[i - 1].first) / (p[i].first - p[i - 1].first) * (p[i].second - p[i - 1].second);
  return p.back().second;
}

bool Model::run(const std::vector<std::string>& w, std::vector<Line>& out) {
  const std::string c = w[0], a = w.size() > 1 ? upper(w[1]) : "";
  if (const Param* p = find_param(c)) { set_param(*p, w.size() > 1 ? w[1] : "", out); return true; }
  if (c == "LAYOUT") {
    static const std::map<std::string, int> l{{"I", 0}, {"INLINE", 0}, {"V", 1}, {"F", 2}, {"FLAT", 2}, {"R", 3}, {"ROTARY", 3}};
    const auto k = l.find(a);
    if (k == l.end()) { out.push_back({"  LAYOUT needs INLINE, V, FLAT or ROTARY.", true}); return true; }
    if (k->second == int(spec_.layout)) return true;
    Json next;
    if (k->second == 3) { next = Json::object(); next.set("layout", "rotary").set("rotors", 2).set("eccentricity_mm", 15).set("radius_mm", 105).set("width_mm", 80).set("compression", 10).set("split_deg", 10).set("header_mm", 450).set("ignition_deg", 0).set("afr", 12.8).set("boost_bar", spec_.boost_bar).set("redline_rpm", 9000).set("limit_rpm", 9300); }
    else {
      EngineSpec s = spec_.rotary() ? Model().spec_ : spec_; const double boost = spec_.boost_bar;
      s.layout = Layout(k->second); s.boost_bar = boost; if (k->second) s.cylinders = std::max(2, s.cylinders + s.cylinders % 2);
      if (!spec_.rotary() && base_id_.empty()) { next = file_; next.set("cylinders", s.cylinders).set("layout", k->second == 0 ? "inline" : k->second == 1 ? "v" : "flat"); for (const char* q : {"crank", "firing_order", "crank_pins_deg", "bank_angle_deg"}) drop(next, q); }
      else { next = plain(s, spec_.rotary() ? Json::object() : file_); if (own_cams()) next.set("cam_percent", 58); }
    }
    if (!accept(next, out)) return true;
    base_id_.clear();
    static const char* n[] = {"INLINE", "V", "FLAT", "ROTARY"}; out.push_back({std::string("> LAYOUT,") + n[k->second]}); return true;
  }
  if (c == "PORT") {
    if (!spec_.rotary()) { out.push_back({"  PORT is for rotaries. LAYOUT,ROTARY selects one.", true}); return true; }
    if (a != "SIDE" && a != "BRIDGE" && a != "PERIPHERAL") { out.push_back({"  PORT needs SIDE, BRIDGE or PERIPHERAL.", true}); return true; }
    if (!own_ports() && file_.get("port", "side") == lower(a)) return true;
    Json next = file_; for (const char* k : {"intake_ports", "exhaust_port", "throttles", "idle_rpm"}) drop(next, k);
    next.set("port", lower(a)); if (accept(next, out)) out.push_back({"> PORT," + a});
    return true;
  }
  if (c == "CRANK") {
    if (spec_.layout != Layout::V || spec_.cylinders != 8) { out.push_back({"  A flat or cross-plane crank is a choice for the V8 only.", true}); return true; }
    if (a != "FLAT" && a != "CROSS") { out.push_back({"  CRANK needs FLAT or CROSS.", true}); return true; }
    Json next = file_; drop(next, "crank"); drop(next, "crank_pins_deg"); drop(next, "firing_order"); if (a == "FLAT") next.set("crank", "flat-plane");
    if (accept(next, out)) out.push_back({"> CRANK," + a});
    return true;
  }
  if (c == "PHASE") {
    if (spec_.rotary()) { out.push_back({"  PHASE doesn't apply to a rotary.", true}); return true; }
    const double r = w.size() > 1 ? number(w[1]) : NAN, d = w.size() > 2 ? number(w[2]) : NAN;
    if (std::isnan(r) || std::isnan(d)) { out.push_back({"  PHASE needs a speed and an advance, like PHASE,3000,20.", true}); return true; }
    const size_t k = nearest(map_rpm(), r); const double q = std::clamp(std::round(d), -10.0, 50.0);
    Json rows = Json::array(); for (size_t i = 0; i < map_rpm().size(); i++) rows.arr.push_back(Json::list(std::vector<double>{map_rpm()[i], i == k ? q : phase_at(spec_, map_rpm()[i])}));
    Json next = file_; next.set("phasing_rpm_deg", rows);
    if (accept(next, out)) out.push_back({"> PHASE," + short_number(map_rpm()[k]) + "," + short_number(q)});
    if (q != std::round(d)) out.push_back({"  Cam advance runs from -10 to 50. Used " + short_number(q) + ".", true});
    return true;
  }
  if (c == "IGNMAP" || c == "FUELMAP") {
    const bool ign = c == "IGNMAP"; const char* key = ign ? "ignition_map" : "fuel_map";
    if (a == "OFF") { Json next = file_; drop(next, key); if (accept(next, out)) { out.push_back({"> " + c + ",OFF"}); } return true; }
    const double r = w.size() > 1 ? number(w[1]) : NAN, l = w.size() > 2 ? number(w[2]) : NAN, v = w.size() > 3 ? number(w[3]) : NAN;
    if (std::isnan(r) || std::isnan(l) || std::isnan(v)) { out.push_back({"  " + c + (ign ? " needs speed, manifold pressure and degrees, like IGNMAP,4000,1,-2." : " needs speed, manifold pressure and air to fuel, like FUELMAP,4000,1,12.5."), true}); return true; }
    TuneMap m = open_map(ign ? spec_.ignition_map : spec_.fuel_map, ign ? 0 : spec_.afr);
    const size_t i = nearest(m.rpm, r), j = nearest(m.load, l); const double lo = ign ? -15 : 10.5, hi = ign ? 15 : 15, q = std::round(std::clamp(v, lo, hi) * 10) / 10;
    m.v[j * m.rpm.size() + i] = q;
    Json next = file_; next.set(key, map_json(m));
    if (accept(next, out)) out.push_back({"> " + c + "," + short_number(m.rpm[i]) + "," + short_number(m.load[j]) + "," + short_number(q)});
    if (v < lo || v > hi) out.push_back({"  The table runs from " + short_number(lo) + " to " + short_number(hi) + ". Used " + short_number(q) + ".", true});
    return true;
  }
  return false;
}

// ---- share codes ----
// V12_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400, then the version, then the example it started from and what else was changed:
// name:value, in any order. A reader skips nothing: it says what it doesn't know. Version 1 is the prototype's and ends after r.
std::string Model::code() const {
  const EngineSpec& s = spec_; auto n = [](double v) { return short_number(v); };
  std::string c;
  if (s.rotary()) c = "R" + std::to_string(s.rotors) + "_e" + n(s.eccentricity_mm) + "_R" + n(s.radius_mm) + "_w" + n(s.width_mm) + "_cr" + n(s.compression) + "_" + port_set() + "_s" + n(s.split_deg) + "_h" + n(s.header_mm);
  else c = std::string(1, "IVF"[int(s.layout)]) + std::to_string(s.cylinders) + "_" + n(s.bore_mm) + "x" + n(s.stroke_mm) + "_cr" + n(s.compression) + "_cam" + (base_cams() ? "own" : n(s.cam_percent)) + "_h" + n(s.header_mm);
  c += "_i" + n(s.ignition_deg) + "_f" + n(s.afr) + "_b" + n(s.boost_bar) + "_r" + n(s.limit_rpm) + "_v" + std::to_string(kCodeVersion);
  if (!base_id_.empty()) { std::string id = base_id_; for (char& q : id) if (q == '_') q = '-'; c += "_p:" + id; }
  // everything else, against the same engine without it
  Model m; try { m.base_id_ = base_id_; m.file_ = base_id_.empty() ? plain(s, Json::object()) : base_; if (base_id_.empty()) drop(m.file_, "octane"); if (s.rotary() && port_set() != "own") { for (const char* k : {"intake_ports", "exhaust_port", "throttles"}) drop(m.file_, k); m.file_.set("port", port_set()); }
    if (!base_cams()) for (const char* k : {"cams", "crossover_rpm", "phasing_rpm_deg"}) drop(m.file_, k);
    m.spec_ = EngineSpec::from_json(m.file_); } catch (const std::exception&) { return c; }
  { Json f = m.file_; for (auto& p : params()) if (!p.more && (p.kind & (s.rotary() ? Param::Rotary : Param::Piston)) && std::string(p.cmd) != "CAM" && std::string(p.cmd) != "LIM") p.put(f, m.spec_, p.get(s)); f.set("limit_rpm", s.limit_rpm).set("cam_percent", s.cam_percent); m.spec_ = EngineSpec::from_json(f); }
  for (auto& p : params()) if (p.more && (p.kind & (s.rotary() ? Param::Rotary : Param::Piston))) {
    const double a = p.get(s), b = p.get(m.spec_);
    if (!std::isnan(a) && std::fabs(a - b) > 1e-6 && !(std::string(p.cmd) == "BANK" && s.layout != Layout::V)) c += "_" + lower(p.cmd) + ":" + n(a);
  }
  if (file_.get("crank", "") == "flat-plane" && m.file_.get("crank", "") != "flat-plane") c += "_crank:flat";
  for (int k = 0; k < 2; k++) { const TuneMap& t = k ? s.fuel_map : s.ignition_map; const TuneMap& o = k ? m.spec_.fuel_map : m.spec_.ignition_map; if (t.empty() || t.v == o.v) continue; c += k ? "_fuelmap:" : "_ignmap:"; for (size_t i = 0; i < t.v.size(); i++) c += (i ? "/" : "") + n(t.v[i]); }
  if (!s.rotary() && s.phasing != m.spec_.phasing) { c += "_phase:"; for (size_t i = 0; i < map_rpm().size(); i++) c += (i ? "/" : "") + n(phase_at(s, map_rpm()[i])); }
  return c;
}
static std::vector<std::string> split(const std::string& s, char by) { std::vector<std::string> o(1); for (char c : s) if (c == by) o.emplace_back(); else o.back() += c; return o; }

Model Model::from_code(const std::string& text, const Loader& load) {
  auto bad = [&](const std::string& what) { throw std::runtime_error("this share code isn't complete: " + what); };
  const auto t = split(text, '_');
  if (t[0].size() < 2 || !strchr("IVFR", t[0][0]) || std::isnan(number(t[0].substr(1)))) bad("it should start like V12, I4, F4 or R2");
  std::map<std::string, std::string> more; int version = 1;
  for (auto& x : t) { const size_t c = x.find(':'); if (c != std::string::npos) more[x.substr(0, c)] = x.substr(c + 1); else if (x.size() > 1 && x[0] == 'v' && isdigit(x[1])) version = atoi(x.c_str() + 1); }
  if (version > kCodeVersion) throw std::runtime_error("this share code is from a newer revlab");
  std::vector<Line> out;
  if (more.count("p")) for (char& q : more["p"]) if (q == '-') q = '_';
  Model m = more.count("p") ? example(more["p"], load) : Model();
  m.exact_ = true;
  auto set = [&](const std::string& cmd, const std::string& v, const std::string& v2 = "") { std::vector<std::string> w{cmd, v}; if (!v2.empty()) w.push_back(v2); if (!m.run(w, out)) bad("nobody knows " + cmd); };
  const char kind = t[0][0];
  if (!more.count("p")) { set("LAYOUT", std::string(1, kind)); set(kind == 'R' ? "ROTORS" : "CYL", t[0].substr(1)); }
  int seen = 0;
  for (size_t i = 1; i < t.size(); i++) {
    const std::string& x = t[i];
    if (x.empty() || x.find(':') != std::string::npos || (x[0] == 'v' && x.size() > 1 && isdigit(x[1]))) continue;
    if (kind != 'R' && isdigit(x[0]) && x.find('x') != std::string::npos) { const auto d = split(x, 'x'); if (std::fabs(number(d[0], -1) - m.spec_.bore_mm) > 1e-6) set("BORE", d[0]); if (std::fabs(number(d[1], -1) - m.spec_.stroke_mm) > 1e-6) set("STROKE", d[1]); seen++; continue; }
    if (kind == 'R' && (x == "side" || x == "bridge" || x == "peripheral")) { set("PORT", x); continue; }
    if (x == "own" || x == "camown") continue;
    static const std::vector<std::pair<std::string, std::string>> key{{"cr", "CR"}, {"cam", "CAM"}, {"h", "HDR"}, {"i", "IGN"}, {"f", "AFR"}, {"b", "BOOST"}, {"r", "LIM"}, {"e", "ECC"}, {"R", "RAD"}, {"w", "WIDTH"}, {"s", "SPLIT"}};
    bool known = false;
    for (auto& [k, cmd] : key) if (x.compare(0, k.size(), k) == 0 && !std::isnan(number(x.substr(k.size())))) {
      known = true; seen++;
      // An example may have a value outside the range of the buttons. It stays if the code doesn't change it.
      if (std::fabs(number(x.substr(k.size())) - find_param(cmd)->get(m.spec_)) > 1e-6 || (cmd == "CAM" && m.own_cams())) set(cmd, x.substr(k.size()));
      break;
    }
    if (!known) bad("nobody knows \"" + x + "\"");
  }
  if (seen < 7) bad("some of its values are missing");
  if (more.count("crank")) set("CRANK", more["crank"]);
  for (auto& [k, v] : more) {
    if (k == "p" || k == "crank") continue;
    if (k == "phase") { const auto a = split(v, '/'); for (size_t i = 0; i < a.size() && i < map_rpm().size(); i++) set("PHASE", short_number(map_rpm()[i]), a[i]); continue; }
    if (k == "ignmap" || k == "fuelmap") {
      TuneMap q = open_map(k == "ignmap" ? m.spec_.ignition_map : m.spec_.fuel_map, 0); const auto a = split(v, '/'); if (a.size() != q.v.size()) bad("its " + k + " has the wrong size");
      for (size_t i = 0; i < a.size(); i++) { q.v[i] = number(a[i]); if (std::isnan(q.v[i])) bad("its " + k + " holds something that isn't a number"); }
      Json next = m.file_; next.set(k == "ignmap" ? "ignition_map" : "fuel_map", map_json(q)); if (!m.accept(next, out)) bad(out.back().text); continue;
    }
    if (!find_param(upper(k))) bad("nobody knows \"" + k + "\"");
    set(upper(k), v);
  }
  for (auto& l : out) if (l.text.compare(0, 14, "  Not possible") == 0) throw std::runtime_error(l.text.substr(2));
  m.exact_ = false;
  if (!more.count("p")) { m.base_ = m.file_; m.base_id_.clear(); }
  return m;
}
std::string Model::to_file() const { return Json::object().set("revlab", kFileVersion).set("title", spec_.title()).set("from", base_id_).set("engine", file_).dump() + "\n"; }
Model Model::from_file(const std::string& text, const Loader& load) {
  const Json j = Json::parse(text);
  if (j.type != Json::Obj) throw std::runtime_error("this is not a revlab file");
  Model m;
  if (const Json* e = j.find("engine")) {
    if (j.get("revlab", 0.0) > kFileVersion) throw std::runtime_error("this file is from a newer revlab");
    m.file_ = *e; m.base_id_ = j.get("from", "");
  } else if (j.find("layout")) m.file_ = j;  // a bare engine file, as in data/engines
  else throw std::runtime_error("this is not a revlab file");
  m.spec_ = EngineSpec::from_json(m.file_);
  if (!m.base_id_.empty()) { try { m.base_ = load(m.base_id_); } catch (const std::exception&) { m.base_id_.clear(); } }
  if (m.base_id_.empty()) m.base_ = m.file_;
  return m;
}

// ---- for the page ----
Json Model::form() const {
  const EngineSpec& s = spec_; const bool rot = s.rotary(); auto n = [](double v) { return short_number(v); };
  Json j = Json::object(), parts = Json::array(), fields = Json::array(), choices = Json::array(), tables = Json::array();
  static const char* lay[] = {"INLINE", "V", "FLAT", "ROTARY"};
  j.set("layout", lay[int(s.layout)]).set("title", s.title()).set("name", s.name).set("example", base_id_);
  auto part = [&](const char* name, const std::string& v, const char* note) { parts.arr.push_back(Json::object().set("name", name).set("value", v).set("note", note)); };
  const std::string t = s.title(), engine = rot ? n(s.rotors) + "-rotor" : s.cylinders == 1 ? "Single" : std::string(s.layout == Layout::Inline ? "Inline-" : s.layout == Layout::V ? "V" : "Flat-") + n(s.cylinders);
  part("Block", engine, rot ? "Every rotor adds three chambers that share its ports." : "Bigger bore or stroke moves more air.");
  if (rot) {
    part("Rotor", n(s.compression) + ":1", "More eccentricity or width moves more air. The seals lean more as the radius shrinks.");
    part("Ports", own_ports() ? "own" : port_set(), "Side ports idle best. Peripheral ports breathe best at speed, and share exhaust with the intake.");
  } else {
    part("Piston", n(s.compression) + ":1", "Squeezing harder makes more power, until it knocks.");
    part("Cams", own_cams() ? "own" : n(s.cam_percent) + "%", own_cams() ? "This engine has its own cams, under More. The profile replaces them." : "0 is a street cam and 100 is a race cam.");
  }
  part("Headers", n(s.header_mm) + " mm", "Unvalidated: in our test the torque peak moves the wrong way with length. Don't trust it to tune by.");
  part("Turbo", s.boost_bar > 0 ? n(s.boost_bar) + " bar" : "none", "Needs revs to wake up, and less timing.");
  part("Engine computer", n(s.limit_rpm) + " rpm", "Advance is on top of the solver's own best. About 12.8 fuel is best.");
  for (auto& p : params()) {
    if (!(p.kind & (rot ? Param::Rotary : Param::Piston))) continue;
    const double v = p.get(s); if (std::isnan(v)) continue;
    const std::string c = p.cmd; double lo = p.lo, hi = p.hi, step = p.step;
    if (c == "BANK" && s.layout != Layout::V) continue;
    if (c == "CYL" && s.layout != Layout::Inline) lo = step = 2;
    if (c == "CR" && rot) { lo = 7.5; hi = 11; }
    if (c == "ROD") lo = std::max(lo, std::ceil(std::max(1.3 * s.stroke_mm, s.shortest_rod_mm())));
    Json f = Json::object();
    f.set("cmd", c).set("label", p.label).set("part", c == "CR" && rot ? "Rotor" : p.part).set("lo", lo).set("hi", hi).set("step", step).set("unit", p.unit).set("more", p.more);
    if (c == "CAM" && own_cams()) f.set("value", Json()).set("start", 58); else f.set("value", std::round(v * 100) / 100);
    fields.arr.push_back(f);
  }
  auto choice = [&](const char* cmd, const char* label, const char* pt, bool more, std::vector<std::pair<const char*, const char*>> o, const std::string& on) {
    Json a = Json::array(); for (auto& [v, l] : o) a.arr.push_back(Json::object().set("value", v).set("label", l).set("on", on == v));
    choices.arr.push_back(Json::object().set("cmd", cmd).set("label", label).set("part", pt).set("more", more).set("options", a));
  };
  choice("LAYOUT", "Layout", "Block", false, {{"INLINE", "Inline"}, {"V", "V"}, {"FLAT", "Flat"}, {"ROTARY", "Rotary"}}, lay[int(s.layout)]);
  if (rot) choice("PORT", "Ports", "Ports", false, {{"SIDE", "Side"}, {"BRIDGE", "Bridge"}, {"PERIPHERAL", "Peripheral"}}, own_ports() ? "" : upper(port_set()));
  if (s.layout == Layout::V && s.cylinders == 8) choice("CRANK", "Crank", "Block", true, {{"CROSS", "Cross-plane"}, {"FLAT", "Flat"}}, file_.get("crank", "") == "flat-plane" ? "FLAT" : "CROSS");
  auto table = [&](const char* cmd, const char* label, const char* pt, const std::vector<double>& rpm, const std::vector<double>& load, const std::vector<double>& v, bool set) {
    tables.arr.push_back(Json::object().set("cmd", cmd).set("label", label).set("part", pt).set("rpm", Json::list(rpm)).set("load", Json::list(load)).set("v", Json::list(v)).set("set", set));
  };
  if (!rot) { std::vector<double> v; for (double r : map_rpm()) v.push_back(std::round(10 * phase_at(s, r)) / 10); table("PHASE", "Intake cam advance, deg", "Cams", map_rpm(), {}, v, s.phasing.size() > 1); }
  const TuneMap a = open_map(s.ignition_map, 0), f = open_map(s.fuel_map, s.afr);
  table("IGNMAP", "Extra advance, deg, by rpm and manifold bar", "Engine computer", a.rpm, a.load, a.v, !s.ignition_map.empty());
  table("FUELMAP", "Air to fuel, by rpm and manifold bar", "Engine computer", f.rpm, f.load, f.v, !s.fuel_map.empty());
  return j.set("parts", parts).set("fields", fields).set("choices", choices).set("tables", tables);
}
std::string Model::help() {
  std::string a = "  ", b = "  ";
  for (auto& p : params()) { std::string& s = p.more ? b : a; s += std::string(p.cmd) + " "; }
  return a + " each take a value, like BORE,90\n  LAYOUT,INLINE V FLAT or ROTARY   PORT,SIDE BRIDGE or PERIPHERAL   CRANK,FLAT or CROSS\n"
    "  PLOT,TEMP PRES VEL STRESS or SOLID   SHOW,ALL or a number   MESH,ON or OFF\n  INSIDE,ON or OFF   EXPLODE,50   EDGES,ON or OFF   FINISH,CAST POLISHED or PAINTED   PAINT,#A01818   ZOOM,150   SHADED   RESETVIEW   RENDER\n  SOLVE   STOP   SHARE   LOAD,<code>   EXAMPLE,<name>   SOUND,ON or OFF   VOLUME,40   REPAIR   CLEAR\n  THROTTLE,30   HOLD,4000   PULL   BRAKE,50   START,COLD or WARM   AIR,35   RADIATOR,60   FAN,ON OFF or AUTO   THERMOSTAT,78   WARMUP,10\n  Under More:" + b.substr(1) +
    "\n  PHASE,rpm,deg   IGNMAP,rpm,bar,deg   FUELMAP,rpm,bar,ratio   IGNMAP,OFF   FUELMAP,OFF";
}
}  // namespace rl
