// The model behind the window: commands, limits, share codes, files, and Solve as the window runs it.
#include "test.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <thread>
#include "app.hpp"
#include "presets.hpp"
using namespace rl;
namespace {
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void wait(double s) { std::this_thread::sleep_for(std::chrono::duration<double>(s)); }
Json load(const std::string& id) { std::ifstream f(root_path("data/engines/" + id + ".json")); if (!f) throw std::runtime_error("no example"); std::stringstream s; s << f.rdbuf(); return Json::parse(s.str()); }
int differ(const EngineSpec& a, const EngineSpec& b) {
  int n = 0;
  for (auto& p : params()) { const double x = p.get(a), y = p.get(b); n += std::isnan(x) != std::isnan(y) || std::fabs(x - y) > 1e-9; }
  return n + (a.layout != b.layout) + (a.firing_angles_deg() != b.firing_angles_deg()) + (a.ignition_map.v != b.ignition_map.v) + (a.fuel_map.v != b.fuel_map.v) + (a.idle_rpm != b.idle_rpm) + (a.runner_throttles != b.runner_throttles) + (std::fabs(a.tail_d_mm - b.tail_d_mm) > 1e-9);
}
std::vector<Model::Line> run(Model& m, std::vector<std::string> w) { std::vector<Model::Line> o; m.run(w, o); return o; }
bool red(const std::vector<Model::Line>& l, const char* t) { for (auto& x : l) if (x.bad && x.text.find(t) != std::string::npos) return true; return false; }
Json session(App& a) { return a.state().at("session"); }
bool flag(const Json& j, const char* k) { return j.at(k).b; }
int bad_lines(App& a, const char* t) { int n = 0; const Json log = a.command("log"); for (auto& l : log.at("lines").arr) n += l.at("bad").b && l.at("t").str.find(t) != std::string::npos; return n; }
int lines(App& a, const char* t) { int n = 0; const Json log = a.command("log"); for (auto& l : log.at("lines").arr) n += l.at("t").str.find(t) != std::string::npos; return n; }
}  // namespace

TEST(11, "share codes and files") {
  int off = 0, file = 0, text = 0;
  for (auto& id : preset_ids()) {
    const Model m = Model::example(id, load), q = Model::from_code(m.code(), load), f = Model::from_file(m.to_file(), load);
    off += differ(m.spec(), q.spec()); text += q.code() != m.code(); file += differ(m.spec(), f.spec()) + (f.code() != m.code());
  }
  check_max("every example through its share code: values that differ", off, 0);
  check_max("every example through its share code: codes that differ", text, 0);
  check_max("every example through a file: values that differ", file, 0);
  // changed by hand, with one of everything
  Model m = Model::example("v8", load);
  for (auto& w : std::vector<std::vector<std::string>>{{"BORE", "95"}, {"CRANK", "FLAT"}, {"HID", "280"}, {"XOVER", "5500"}, {"PHASE", "3000", "20"}, {"IGNMAP", "4000", "1", "-2"}, {"FUELMAP", "6000", "1", "12.2"}, {"RUNNER", "300"}, {"OCTANE", "91"}, {"BOOST", "0.4"}, {"COMP", "60"}}) run(m, w);
  check_max("a V8 with one of every kind of change through its code: values that differ", differ(m.spec(), Model::from_code(m.code(), load).spec()), 0);
  Model r = Model::from_code("R2_e15_R105_w80_cr10_side_s10_h450_i0_f12.8_b0_r9300", load);
  for (auto& w : std::vector<std::vector<std::string>>{{"ROTORS", "3"}, {"PORT", "PERIPHERAL"}, {"IN1OPEN", "-70"}, {"ECC", "14.5"}, {"PORT", "BRIDGE"}, {"EXCLOSE", "40"}}) run(r, w);
  check_max("a rotary with its ports changed through its code: values that differ", differ(r.spec(), Model::from_code(r.code(), load).spec()), 0);
  // every number under More, one at a time, on engines that start from no example: its code must change and bring it back
  int lost = 0, tried = 0;
  for (const char* on : {"I4_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400", "V8_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400", "R2_e15_R105_w80_cr10_side_s10_h450_i0_f12.8_b0_r9300"}) for (auto& p : params()) {
    const bool rot = on[0] == 'R'; Model x = Model::from_code(on, load); const double was = p.get(x.spec());
    if (!(p.kind & (rot ? Param::Rotary : Param::Piston)) || std::isnan(was) || (!strcmp(p.cmd, "BANK") && on[0] != 'V')) continue;
    run(x, {p.cmd, std::to_string(was + (was + p.step > p.hi ? -p.step : p.step))});
    if (std::fabs(p.get(x.spec()) - was) < 1e-9) continue;  // held where it was by another number
    tried++;
    if (differ(x.spec(), Model::from_code(x.code(), load).spec()) || x.code() == Model::from_code(on, load).code()) { lost++; note("%s on %.2s: lost in %s", p.cmd, on, x.code().c_str()); }
  }
  check_min("numbers changed one at a time", tried, 60);
  check_max("of these lost in the share code", lost, 0);
  // codes from before there were versions: the prototype's own, and the one in ROTARY.md
  const Model old = Model::from_code("V12_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400", load);
  EngineSpec want = EngineSpec::make(Layout::V, 12, 86, 86, 58, 620); want.compression = 11; want.ignition_deg = 1; want.afr = 12.8; want.limit_rpm = 8400; want.redline_rpm = 8100;
  check_max("a code of the prototype still opens: values that differ", differ(old.spec(), want), 0);
  check_true("a rotary code starts with R and the number of rotors", r.code().compare(0, 3, "R3_") == 0);
  int refused = 0;
  for (const char* c : {"", "hello", "V12_86x86", "I4_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400_v99", "I4_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400_v2_zz:1", "I4_86x86_crx_cam58_h620_i1_f12.8_b0_r8400"}) try { Model::from_code(c, load); } catch (const std::exception&) { refused++; }
  check_min("broken codes refused with a reason, of 6", refused, 6);
  std::stringstream s; { std::ifstream f(root_path("data/engines/k20a2.json")); s << f.rdbuf(); }
  check_max("a bare engine file, as before there was a file format, still opens: values that differ", differ(Model::from_file(s.str(), load).spec(), Model::example("k20a2", load).spec()), 0);
}

TEST(11, "ranges") {
  // Every number at both ends, on an engine that has it.
  int wrong = 0, count = 0;
  for (auto& p : params()) for (const char* on : {"I4_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400", "V8_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400", "R2_e15_R105_w80_cr10_side_s10_h450_i0_f12.8_b0_r9300"}) {
    const bool rot = on[0] == 'R';
    if (!(p.kind & (rot ? Param::Rotary : Param::Piston)) || (!strcmp(p.cmd, "BANK") && on[0] != 'V') || !strncmp(p.cmd, "IN3", 3)) continue;
    for (const char* v : {"-99999", "99999"}) {
      Model m = Model::from_code(on, load);
      const auto l = run(m, {p.cmd, v}); const double got = p.get(m.spec());
      count++;
      if (!red(l, " runs from ") || !red(l, "Used ") || got < p.lo - 1e-9 - (rot ? 0.5 : 0) || got > p.hi + 1e-9) { wrong++; note("%s,%s on %.2s: %g %s", p.cmd, v, on, got, l.empty() ? "nothing said" : l.back().text.c_str()); }
    }
  }
  check_min("numbers pushed past their ends", count, 100);
  check_max("of these not held at the end with a red line saying so", wrong, 0);
  // the table of UI_SPEC.md and ROTARY.md
  struct Row { const char* cmd; double lo, hi, step, def; };
  int table = 0;
  const Model m; const Model r = [] { Model x; run(x, {"LAYOUT", "ROTARY"}); return x; }();
  for (const Row& w : {Row{"CYL", 1, 12, 1, 4}, {"BORE", 60, 110, 1, 86}, {"STROKE", 55, 110, 1, 86}, {"CR", 8, 14, 0.1, 11}, {"CAM", 0, 100, 1, 58}, {"HDR", 350, 1000, 10, 620}, {"BOOST", 0, 1.5, 0.05, 0}, {"IGN", -10, 12, 1, 1}, {"AFR", 10.5, 15, 0.1, 12.8}, {"LIM", 5000, 11000, 100, 8400}})
    for (auto& p : params()) if (!strcmp(p.cmd, w.cmd)) table += p.lo != w.lo || p.hi != w.hi || p.step != w.step || std::fabs(p.get(m.spec()) - w.def) > 1e-9;
  for (const Row& w : {Row{"ROTORS", 1, 4, 1, 2}, {"ECC", 11, 17, 0.5, 15}, {"RAD", 85, 120, 1, 105}, {"WIDTH", 50, 90, 1, 80}, {"SPLIT", 0, 20, 1, 10}})
    for (auto& p : params()) if (!strcmp(p.cmd, w.cmd)) table += p.lo != w.lo || p.hi != w.hi || p.step != w.step || std::fabs(p.get(r.spec()) - w.def) > 1e-9;
  check_max("rows that differ from the tables of the interface spec", table, 0);
  // a rotary's own limits
  Model q = r; run(q, {"RAD", "90"}); auto l = run(q, {"ECC", "17"});
  check_true("eccentricity held to a sixth of the radius, with the reason", red(l, "30 degrees") && q.spec().radius_mm >= 6 * q.spec().eccentricity_mm);
  int broke = 0, held = 0;
  for (double e = 11; e <= 17; e += 1) for (double R = 85; R <= 120; R += 7) {
    Model x = r; run(x, {"RAD", "120"}); run(x, {"ECC", std::to_string(e)}); run(x, {"RAD", std::to_string(R)}); const auto c = run(x, {"CR", "11"});
    try { make_chamber(x.spec()); } catch (const std::exception&) { broke++; }
    held += red(c, "flank");
  }
  check_max("rotors of all sizes at the most compression the window allows: flanks that can't do it", broke, 0);
  note("compression was held below 11 by the flank in %d of 42", held);
  Model b = r;
  check_true("bore, stroke and cam say that they don't apply to a rotary", red(run(b, {"BORE", "90"}), "doesn't apply") && red(run(b, {"STROKE", "90"}), "doesn't apply") && red(run(b, {"CAM", "9"}), "doesn't apply"));
}

TEST(11, "session") {
  App a(root_path("data"));
  a.command("run bore 90"); a.command("run Stroke=88");
  check_true("commands take commas, spaces and equals signs, in any case", a.command("form").at("title").str.find("90 \u00d7 88") != std::string::npos);
  for (int k = 0; k < 6; k++) a.command("do BORE," + std::to_string(91 + k));
  check_max("lines for one button pressed six times", lines(a, "> BORE,9") - 1, 1);
  a.command("run frobnicate 3");
  check_max("red lines pointing to HELP for an unknown command", bad_lines(a, "HELP"), 1);
  const std::string code = session(a).at("code").str;
  a.command("run example v12"); a.command("run load " + code);
  check_true("LOAD brings the engine back", session(a).at("code").str == code);
  const std::string p = root_path("build/stage11-test.revlab");
  a.command("do CR,12"); check_true("a change is known to be unsaved", flag(session(a), "dirty"));
  a.command("save " + p); check_true("and saved", !flag(session(a), "dirty"));
  const std::string kept = session(a).at("code").str;
  a.command("run new"); a.command("open " + p);
  check_true("the file opens again as the same engine", session(a).at("code").str == kept && !flag(session(a), "dirty"));
  std::remove(p.c_str());
  check_true("a missing file is an error, not a crash", a.command("open /nowhere/x.revlab").find("error") != nullptr);
}

static double field_share(App& a) {  // colours in the picture that only a solved gas field gives: more than four bands in the gas
  std::lock_guard<std::mutex> l(a.frame_mutex);
  const Frame& f = a.frame(760, 560);
  std::set<uint8_t> s; for (uint8_t c : f.px) if (c >= 1 && c <= 9) s.insert(c);
  return double(s.size());
}
TEST(11, "Solve as the window runs it") {
  App a(root_path("data"));
  a.command("run NEW");
  const double t0 = now();
  a.command("run SOLVE");
  std::set<size_t> steps; double curve = 0, all = 0;
  while (now() - t0 < 300) {
    const Json q = session(a); const size_t n = a.command("results").at("now").at("rpm").arr.size();
    steps.insert(n);
    if (curve == 0 && q.at("status").str.find("fields") != std::string::npos) curve = now() - t0;
    if (!flag(q, "solving")) { all = now() - t0; break; }
    wait(0.02);
  }
  const Json r = a.command("results").at("now");
  note("%zu speeds, 1500 to %.0f rpm: %.1f s, then fields %.1f s. Peak %.1f hp", r.at("rpm").arr.size(), r.at("rpm").arr.back().num, curve, all - curve, r.at("peak_hp").num);
  check_max("4 cylinders, 1500 rpm to the limiter on 4 threads", curve, 30, " s");
  check_min("different lengths of the curve seen while it ran", double(steps.size()), 8);
  check_true("status says Solved", session(a).at("status").str.compare(0, 6, "Solved") == 0);
  check_min("lines of the table and the result in the log", lines(a, "  Done. ") + lines(a, "    2000") + lines(a, "    8000"), 3);
  field_share(a);
  const Json v = a.state().at("view");
  check_true("the picture says whose solution it shows", v.at("foot").str.find("Cylinder 1 solution, phased") != std::string::npos);
  const std::string peak = std::to_string(r.at("peak_hp").num);
  // stale and back
  a.command("do BORE,87"); wait(1.0);
  a.state(); field_share(a);
  const Json s = a.state();
  check_true("after a change: status, stale curves, and no solved field in the picture", s.at("session").at("status").str == "Model changed. Press Solve." && flag(s.at("session"), "stale") && s.at("view").at("foot").str.find("solution") == std::string::npos);
  a.command("do BORE,86"); wait(1.0); field_share(a);
  check_true("the change undone: the solution holds again", a.state().at("view").at("foot").str.find("solution") != std::string::npos && !flag(session(a), "stale"));
  // another cylinder: fields only
  a.command("do SHOW,3"); a.command("run SOLVE"); wait(0.3);
  check_true("Solve with another cylinder chosen keeps the curves", session(a).at("status").str.find("Solving fields") == 0 && std::to_string(a.command("results").at("now").at("peak_hp").num) == peak);
  const double t1 = now(); a.command("run STOP"); while (flag(session(a), "solving")) wait(0.01);
  check_max("STOP during the fields", now() - t1, 1.0, " s");
  a.command("do CR,11.5"); a.command("run SOLVE"); wait(0.7);
  const double t2 = now(); a.command("run STOP"); while (flag(session(a), "solving")) wait(0.01);
  check_max("STOP during the speeds", now() - t2, 1.0, " s");
  check_true("and the window says it was stopped", session(a).at("status").str.compare(0, 7, "Stopped") == 0);
  a.command("run LIM,11000"); a.command("run SOLVE");
  while (flag(session(a), "solving") && session(a).at("status").str.find("fields") == std::string::npos) wait(0.05);
  check_min("red lines about valve float at 11,000 rpm", bad_lines(a, "valve float"), 1);
  a.command("run STOP");
}

TEST(11, "the picture shows the solution") {
  // The colours of the picture against the solved field, cell by cell, in the view of one cylinder without mesh lines.
  auto tab = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin")));
  const EngineSpec s = EngineSpec::load(root_path("data/engines/k20a2.json"));
  auto known = std::make_shared<Solution>(); known->spec = s; known->complete = true; known->field_rpm = 3000; known->curve.resize(1);
  SolveJob j([](const std::string&, bool) {}); SolveJob::Order o; o.spec = s; o.tables = tab; o.known = known; j.start(o);
  while (j.busy()) wait(0.05);
  const auto sol = j.now();
  check_true("fields solved", !sol->field.empty());
  if (sol->field.empty()) return;
  SectionScene sc; sc.shape = std::make_shared<const SectionShape>(s); sc.field = sol->field.begin()->second; sc.mesh = false; sc.show = 1; sc.field_rpm = 3000;
  constexpr int W = 1500, H = 1300;
  Frame f; SectionNotes n; int wrong = 0, seen = 0; double worst_ms = 0;
  for (Plot p : {Plot::Temperature, Plot::Pressure}) for (double deg : {40.0, 200.0, 300.0, 372.0, 400.0, 480.0, 640.0}) {
    sc.plot = p; sc.deg = deg; f.resize(W, H);
    const double t0 = now(); draw_section(f, sc, n); worst_ms = std::max(worst_ms, 1e3 * (now() - t0));
    const GasFrame& g = sc.field->gas.frame[size_t(std::lround(deg / 4)) % 180];
    std::vector<double> X(size_t((g.nx + 1) * (g.ny + 1))), Y(X.size());
    sc.shape->mesh->nodes(deg, g.nx, g.ny, X.data(), Y.data());
    // the picture's scale from two known points: the widest gas, and the crown's height
    const float k = std::min((float(W) - 132) / (2.12f * sc.shape->half), (float(H) - 74) / (sc.shape->top - sc.shape->bottom)), ox = 118 + (float(W) - 132) / 2, oy = 40 + (float(H) - 74 - (sc.shape->top - sc.shape->bottom) * k) / 2 + sc.shape->top * k;
    for (int q = 0; q < g.ny; q++) for (int i = 0; i < g.nx; i++) {
      const size_t a = size_t(q * (g.nx + 1) + i), w = size_t(g.nx + 1);
      const double x = 0.25 * (X[a] + X[a + 1] + X[a + w] + X[a + w + 1]), y = 0.25 * (Y[a] + Y[a + 1] + Y[a + w] + Y[a + w + 1]);
      if ((Y[a + w] - Y[a]) * k < 2.5 || q == 0 || q == g.ny - 1) continue;  // thinner than a few pixels, or under an outline
      const double v = p == Plot::Temperature ? double(g.T[size_t(q * g.nx + i)]) : double(g.p[size_t(q * g.nx + i)]) * 1e-5;
      int b = 1; while (b < 9 && v >= n.level[b]) b++;
      seen++; wrong += f.px[size_t(int(oy - float(y) * k)) * size_t(W) + size_t(int(ox + float(x) * k))] != b;
    }
  }
  check_min("cells looked up in the picture", seen, 2000);
  check_max("of these with another colour than their value's band", wrong, 0);
  sc.shape = std::make_shared<const SectionShape>(EngineSpec::load(root_path("data/engines/v12.json"))); sc.show = 0; sc.mesh = true;
  worst_ms = 0; for (int i = 0; i < 40; i++) { sc.deg = 18 * i; f.resize(780, 560); const double t0 = now(); draw_section(f, sc, n); worst_ms = std::max(worst_ms, 1e3 * (now() - t0)); }
  check_max("time to draw all 12 cylinders with their mesh, longest of 40", worst_ms, 33, " ms");
}
