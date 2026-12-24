// The rendered block: closed bodies, nothing running through anything else over a whole cycle, sizes that follow the model,
// moving parts where the solver has them, speed of the picture, and the ray tracer behind the Render button.
#include "test.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include "app.hpp"
#include "field_gas.hpp"
#include "meet.hpp"
#include "presets.hpp"
#include "trace.hpp"
using namespace rl;
namespace {
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void wait(double s) { std::this_thread::sleep_for(std::chrono::duration<double>(s)); }
Json load(const std::string& id) { std::ifstream f(root_path("data/engines/" + id + ".json")); if (!f) throw std::runtime_error("no example"); std::stringstream s; s << f.rdbuf(); return Json::parse(s.str()); }
std::shared_ptr<const Block> block(const EngineSpec& s) { return std::make_shared<const Block>(std::make_shared<const SectionShape>(s)); }
struct Case { std::string name; Json j; double step; std::shared_ptr<EngineSpec> spec = nullptr; };
const Body& find(const Block& b, const char* name, int unit = 0) { for (auto& x : b.body) if (x.name == name && x.unit == unit) return x; throw std::runtime_error(std::string("no ") + name); }

// Every engine as it is and at the corners of what the window allows, each through a whole cycle.
void geometry(bool full) {
  std::vector<Case> all;
  for (const std::string& id : preset_ids()) {
    const Json base = load(id); all.push_back({id, base, full ? 5.0 : 20.0});
    const bool rot = EngineSpec::from_json(base).rotary();
    for (int k = 0; k < 8; k++) {
      Json j = base; char n[80];
      if (rot) { const double e = k & 1 ? 17 : 11, R = k & 2 ? 120 : k & 1 ? 102 : 85, w = k & 4 ? 90 : 50; j.set("eccentricity_mm", e).set("radius_mm", R).set("width_mm", w); snprintf(n, sizeof n, "%s, e %g R %g width %g", id.c_str(), e, R, w); }
      else { const double B = k & 1 ? 110 : 60, S = k & 2 ? 110 : 55, c = k & 4 ? 14 : 8; j.set("bore_mm", B).set("stroke_mm", S).set("compression", c); snprintf(n, sizeof n, "%s, bore %g stroke %g compression %g", id.c_str(), B, S, c); }
      all.push_back({n, j, full ? 10.0 : 45.0});
    }
  }
  // With a turbocharger, which the piston presets lack, and in the layouts no preset has.
  for (auto [id, boost] : {std::pair{"k20a2", 0.8}, {"single", 0.8}, {"inline6", 0.8}, {"flat4", 0.8}, {"v8", 0.8}, {"v12", 0.8}, {"rotor1", 0.8}, {"rotor3", 0.8}, {"rotor4", 0.8}}) all.push_back({std::string(id) + " with boost", load(id).set("boost_bar", boost), full ? 10.0 : 45.0});
  for (Layout l : {Layout::Inline, Layout::V, Layout::Flat}) for (int n = 2; n <= 12; n++) for (double boost : {0.0, 0.8}) {
    if (l != Layout::Inline && n % 2) continue;
    auto s = std::make_shared<EngineSpec>(EngineSpec::make(l, n, 86, 86, 50, 600)); s->boost_bar = boost; char t[60]; snprintf(t, sizeof t, "%s, boost %g", s->title().c_str(), boost); all.push_back({t, Json(), 90.0, s});
  }
  std::mutex m; std::atomic<size_t> next{0}; int open = 0, hits = 0, cases = 0; double header = 0, runner = 0, spacing = 0, deck = 0; std::vector<std::string> said;
  auto work = [&] {
    for (size_t i; (i = next++) < all.size();) {
      std::vector<std::string> bad; int o = 0; double h = 0, r = 0, sp = 0, dk = 0; std::vector<meet::Hit> hit;
      try {
        const EngineSpec s = all[i].spec ? *all[i].spec : EngineSpec::from_json(all[i].j); const auto b = block(s);
        for (auto& x : b->body) if (x.solid.open_edges() > 0 || x.solid.volume() <= 0) { o++; bad.push_back(x.name + " is not closed"); }
        hit = meet::through_cycle(*b, all[i].step); for (auto& x : hit) { char t[160]; snprintf(t, sizeof t, "%s at %.0f degrees, x %.0f y %.0f z %.0f", x.what.c_str(), x.deg, x.at.x, x.at.y, x.at.z); bad.push_back(t); }
        if (b->header_mm.size() != size_t(s.pipes_in())) h = 1;
        for (double x : b->header_mm) h = std::max(h, std::fabs(x / s.header_mm - 1)); for (double x : b->runner_mm) r = std::max(r, std::fabs(x / s.runner_mm - 1));
        // spacing as built, from where the pistons or rotors stand, against the rule
        std::vector<double> z; for (auto& x : b->body) if (x.name == (s.rotary() ? "rotor" : "piston")) z.push_back(b->place(x, 0).o.z); std::sort(z.begin(), z.end());
        const double want = s.rotary() ? s.port_pitch_mm() : s.bore_mm + std::max(0.09 * s.bore_mm, 7.0); const size_t step = s.layout == Layout::V || s.layout == Layout::Flat ? 2 : 1;
        for (size_t k = step; k < z.size(); k += step) sp = std::max(sp, std::fabs(z[k] - z[k - step] - want));
        if (!s.rotary()) { const auto& mesh = static_cast<const PistonMesh&>(*b->shape().mesh); dk = std::fabs(b->deck_mm - (s.stroke_mm / 2 + s.rod_mm + 0.36 * s.bore_mm + std::max(0.0, 1e3 * (mesh.crown(s.bore_mm / 2e3, 0) - mesh.crown(0, 0))) - 1e3 * mesh.crown(s.bore_mm / 2e3, 0))); }
        // compression height: 0.36 bore to the crown's edge, more under a dish. Estimate. The edge stops short of the deck by the gap that the solver's compression leaves
      } catch (const std::exception& e) { bad.push_back(e.what()); o++; }
      std::lock_guard<std::mutex> l(m); cases++; open += o; hits += int(hit.size()); header = std::max(header, h); runner = std::max(runner, r); spacing = std::max(spacing, sp); deck = std::max(deck, dk); for (auto& t : bad) said.push_back(all[i].name + ": " + t);
    }
  };
  std::vector<std::thread> t; for (int k = 0; k < 4; k++) t.emplace_back(work); for (auto& x : t) x.join();
  for (size_t i = 0; i < said.size() && i < 20; i++) note("%s", said[i].c_str());
  check_min("engines looked at: every preset, as it is and at 8 corners of bore, stroke, compression or e, R, width, every layout, turbochargers", cases, double(9 * preset_ids().size() + 9 + 2 * (11 + 6 + 6)));
  check_max("bodies that are not closed or are inside out", open, 0);
  check_max("pairs of parts that run into each other in a full cycle, by more than 0.05 mm", hits, 0);
  check_max("centreline of any header against the header length", 100 * header, 0.3, " %"); check_max("centreline of any runner against the runner length", 100 * runner, 0.3, " %");
  check_max("spacing of cylinders and rotors against the rule", spacing, 0.01, " mm"); check_max("deck height against stroke/2 + rod + compression height + the gap above the piston", deck, 0.01, " mm");
}

// Pistons, crank, valves and rotors against the solver's own chamber volumes and lifts.
void motion() {
  double piston = 0, pin = 0, valve = 0, rotor = 0, lobe = 0, apex = 0;
  for (const std::string& id : preset_ids()) {
    const EngineSpec s = EngineSpec::from_json(load(id)); const auto b = block(s); const SectionShape& sh = b->shape();
    for (double d = 0; d < s.cycle_deg(); d += 7.5) for (int i = 0; i < s.pipes_in(); i++) {
      if (!s.rotary()) {
        const double A = kPi / 4 * s.bore_mm * s.bore_mm, a = sh.local_deg(i, d) * kDeg, low = 1e9 * (sh.chamber->chamber(a) - sh.chamber->chamber(0)) / A;  // mm below top centre, as the gas sees it
        const Frame3 p = b->place(find(*b, "piston", i), d), p0 = b->place(find(*b, "piston", i), std::fmod(sh.fire_deg[size_t(i)] + 720, 720)), r = b->place(find(*b, "rod", i), d);
        piston = std::max(piston, std::fabs(length(p.o - p0.o) - low));
        pin = std::max(pin, std::fabs(std::hypot(r.o.x, r.o.y) - s.stroke_mm / 2));  // the big end on the crank's circle
        const Frame3 c = b->place(find(*b, "crankshaft"), d); const double ang = s.pin_deg[size_t(i)] * kDeg; const V3 q = c.at(s.stroke_mm / 2 * std::sin(ang), s.stroke_mm / 2 * std::cos(ang), r.o.z); pin = std::max(pin, length(q - r.o));  // and on its own pin
        auto o = make_openings(s); o->set_speed(s.redline_rpm);
        for (auto& x : b->body) if (x.name == "valves" && x.unit == i) valve = std::max(valve, std::fabs(length(b->place(x, d).o - x.rest.o) - 12 * (x.side ? o->exhaust_lift(a) : o->intake_lift(a))));
      } else {
        const Frame3 p = b->place(find(*b, "rotor", i), d), f = b->place(find(*b, "eccentric shaft"), d); const double e = s.eccentricity_mm; rotor = std::max(rotor, std::fabs(std::hypot(p.o.x, p.o.y) - e));
        const double at = (sh.local_deg(3 * i, 0) - sh.local_deg(0, 0)) * kDeg; lobe = std::max(lobe, std::hypot(f.at(e * std::sin(at), e * std::cos(at), 0).x - p.o.x, f.at(e * std::sin(at), e * std::cos(at), 0).y - p.o.y));
        const auto& g = static_cast<const RotorMesh&>(*sh.mesh).geometry();
        for (int k = 0; k < 3; k++) { const V3 t = p.at(s.radius_mm * std::sin(k * 2 * kPi / 3), s.radius_mm * std::cos(k * 2 * kPi / 3), 0); double least = 1e9; for (int q = 0; q < 3600; q++) { const Point h = g.housing(2 * kPi * q / 3600); least = std::min(least, std::hypot(1e3 * h.y - t.x, 1e3 * h.x - t.y)); } apex = std::max(apex, least); }
      }
    }
  }
  check_max("pistons against the solver's volume", piston, 0.02, " mm"); check_max("rods' big ends against their crank pins", pin, 0.02, " mm"); check_max("valves against the solver's lift", valve, 0.001, " mm");
  check_max("rotors' centres against the eccentricity", rotor, 0.01, " mm"); check_max("lobes against the rotors they carry", lobe, 0.05, " mm"); check_max("apexes to the housing's bore", apex, 0.12, " mm");
}

void picture() {
  const auto b = block(EngineSpec::from_json(load("v12"))); check_max("triangles of the V12", double(b->triangles()), 100000);
  SolidView v; Frame f; f.resize(720, 540); SolidScene s; s.block = b; double worst = 0;
  for (int k = 0; k < 4; k++) {
    s.inside = k == 1; s.explode = k == 2 ? 1 : 0; s.finish = k == 3 ? Finish::Polished : Finish::Cast; v.draw(f, s, 2); const double t = now();
    for (int i = 0; i < 40; i++) { s.deg = 18 * i; s.yaw = 9 * i; v.draw(f, s, 2); } worst = std::max(worst, (now() - t) / 40);
  }
  check_min("frames a second of the V12, 720 x 540 on 2 threads, slowest of four views", 1 / worst, 30);
  // nothing of the engine outside the frame when it is fitted, from any side
  int off = 0, empty = 0;
  for (const std::string& id : preset_ids()) {
    SolidScene q; q.block = block(EngineSpec::from_json(load(id)));
    for (int k = 0; k < 24; k++) { q.yaw = 15 * k; q.pitch = k % 3 ? 22 : 5; q.explode = k % 4 == 3; q.inside = k % 4 == 2; v.draw(f, q, 2); int n = 0; for (int y = 0; y < 540; y++) for (int x = 0; x < 720; x++) if (v.pick(x, y) >= 0) n++;
      for (int i = 0; i < 720; i++) if (v.pick(i, 0) >= 0 || v.pick(i, 539) >= 0 || v.pick(0, i * 3 / 4) >= 0 || v.pick(719, i * 3 / 4) >= 0) { off++; note("%s, view %d runs off", id.c_str(), k); break; }
      if (n < 15000) { empty++; note("%s, view %d: %d pixels", id.c_str(), k, n); } }
  }
  check_max("views of any preset that run off the frame", off, 0); check_max("views that fill less than 4% of it", empty, 0);
}

void render() {
  SolidScene s; s.block = block(EngineSpec::from_json(load("v12"))); SolidView v; Frame f; f.resize(720, 540); v.draw(f, s, 2); std::vector<uint8_t> first; for (uint8_t c : f.px) first.insert(first.end(), f.palette + 3 * c, f.palette + 3 * c + 3);
  Tracer t; const double t0 = now(); t.start(s, f); check_max("time to start, on the caller's thread", 1e3 * (now() - t0), 100, " ms");
  while (t.share() < 0.4 && now() - t0 < 60) wait(0.01);
  const size_t w = 720 * 3; bool above = false, below = true; for (size_t i = 100 * w; i < 200 * w; i++) above |= t.pixels()[i] != first[i]; for (size_t i = 420 * w; i < 540 * w; i++) below &= t.pixels()[i] == first[i];
  check_true("it fills in line by line from the top", above && below);
  const double t1 = now(); t.cancel(); check_max("time to cancel", 1e3 * (now() - t1), 50, " ms"); check_true("nothing is left after that", !t.active());
  t.start(s, f); const double t2 = now(); while (!t.finished() && now() - t2 < 120) wait(0.02); check_max("V12 rendered", now() - t2, 60, " s");
  const std::string p = root_path("build/stage12.png"); check_true("saved as PNG", t.save_png(p)); std::ifstream in(p, std::ios::binary); std::stringstream d; d << in.rdbuf(); const std::string q = d.str(); check_true("with the right header and end", q.size() > 720 * 540 * 3 && q.compare(1, 3, "PNG") == 0 && q.compare(q.size() - 8, 4, "IEND") == 0);
  std::vector<uint8_t> shade; int shadows = 0, tiles[2] = {0, 0}; for (size_t i = 0; i < t.pixels().size(); i += 3) { const int g = t.pixels()[i]; shadows += g < 60; if (i > 480 * w) (g > 130 ? tiles[0] : tiles[1])++; } check_true("a floor in two greys, and shadows", shadows > 5000 && std::min(tiles[0], tiles[1]) > 2000);
}

void window() {
  App a(root_path("data")); auto view = [&] { return a.state().at("view"); }; auto fresh = [&] { const Json v = view(); return v.find("solid") && v.at("solid").at("fresh").b; };
  auto until = [&](auto g, double s) { const double t = now(); while (now() - t < s) { if (g()) return true; wait(0.01); } return false; };
  a.command("run EXAMPLE,v8"); a.command("run PLOT,SOLID"); check_true("the block is there soon after PLOT,SOLID", until(fresh, 5));
  double slow = 0; for (const char* c : {"BORE,90", "HEADER,700", "LAYOUT,FLAT", "CYL,6", "LAYOUT,ROTARY", "ROTORS,3"}) { const double t = now(); a.command(std::string("run ") + c); if (!until(fresh, 5)) note("%s: no block", c); slow = std::max(slow, now() - t); }
  check_max("longest wait for the new block after a change, no Solve", slow, 1.5, " s");
  { std::lock_guard<std::mutex> l(a.frame_mutex); a.frame(720, 540); } const int p = int(a.command("pick 360 300").at("part").num); check_true("a click finds a part of the tree", p >= 0 && p < 6); check_true("and nothing beside the engine", a.command("pick 2 2").at("part").num < 0);
  a.command("solid orbit 0 500"); check_max("pitch stops before it flips", view().at("solid").at("pitch").num, 80, " degrees"); a.command("run RESETVIEW"); check_max("Reset", std::fabs(view().at("solid").at("pitch").num - 22), 0);
  auto state = [&] { return std::string(view().at("solid").at("render").str); }; auto frame = [&] { std::lock_guard<std::mutex> l(a.frame_mutex); a.frame(720, 540); };
  int left = 0; for (const char* c : {"do INSIDE,ON", "do EXPLODE,40", "do EDGES,OFF", "do FINISH,POLISHED", "do PAINT,#00A018", "do SHADED", "solid orbit 5 0", "solid zoom 1.2", "solid select 1", "run WIDTH,70"}) {
    a.command("run RENDER"); until([&] { frame(); return state() == "drawing" && view().at("solid").at("share").num > 0; }, 5); const bool on = state() == "drawing"; a.command(c); if (!on || state() != "") { left++; note("still there after: %s", c); } until(fresh, 5);
  }
  check_max("changes that do not cancel a render", left, 0);
  a.command("run RENDER"); until([&] { frame(); return state() == "done"; }, 60); check_true("a render finishes", state() == "done"); check_true("sound and throttle leave it alone", (a.command("throttle 0.2"), a.command("throttle 0"), frame(), state() == "done"));
}
}  // namespace
TEST(12, "geometry") { geometry(false); }
TEST(12, "motion") { motion(); }
TEST(12, "picture") { picture(); }
TEST(12, "render") { render(); }
TEST(12, "window") { window(); }
TEST_LONG(12, "geometry in small steps") { geometry(true); }
