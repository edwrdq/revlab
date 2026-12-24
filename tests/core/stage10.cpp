#include <algorithm>
#include <cmath>
#include "field_metal.hpp"
#include "presets.hpp"
#include "rotary.hpp"
#include "test.hpp"
using namespace rl;
namespace {
std::shared_ptr<const Tables> tables() { static auto t = std::make_shared<const Tables>(Tables::load(root_path("data/tables.bin"))); return t; }
EngineSpec preset(const std::string& id) { return EngineSpec::load(root_path("data/engines/" + id + ".json")); }
std::shared_ptr<SectionMesh> mesh_of(const Engine& e) {
  if (const auto* r = dynamic_cast<const RotorChamber*>(&e.chamber())) return std::make_shared<RotorMesh>(r->geometry());
  return std::make_shared<PistonMesh>(static_cast<const PistonChamber&>(e.chamber()));
}
double leak(const EngineSpec& s) { return s.rotary() ? Calibration().rotary.leak_mm2 * 1e-6 : 0; }
struct Run { std::unique_ptr<Engine> e; Engine::Trace trace; GasField gas; };
Run fired(const EngineSpec& s, double rpm, GasOptions o) {
  Run r; Engine* e = nullptr; solve_speed(s, tables(), Calibration(), rpm, {}, &e); r.e.reset(e);
  r.trace = r.e->trace(0); r.gas = solve_gas(s, *tables(), r.e->chamber(), r.trace, leak(s), o); return r;
}
Run motored(const EngineSpec& s, double rpm, GasOptions o) {
  Run r; r.e = std::make_unique<Engine>(s, tables(), Calibration(), Grid());
  r.e->omega = rpm / 60 * 2 * kPi; r.e->throttle = 1; r.e->fuel_on = r.e->spark_on = false;
  for (int i = 0; i < 20; i++) r.e->run_cycle();
  o.burn = false; r.trace = r.e->trace(0); r.gas = solve_gas(s, *tables(), r.e->chamber(), r.trace, leak(s), o); return r;
}
double worst_pressure(const Run& r, double& at) { double w = 0; for (double d = 0; d < r.trace.cycle_deg; d += 0.5) { const double x = std::fabs(r.gas.at(d).p / r.trace.at(d).p - 1); if (x > w) { w = x; at = d; } } return 100 * w; }
double peak(const Run& r, bool field) { double p = 0; for (double d = 0; d < r.trace.cycle_deg; d += 0.5) p = std::max(p, field ? r.gas.at(d).p : r.trace.at(d).p); return p * 1e-5; }

// Turning of the gas about its own centre of mass against the speed of the crank, and the fastest cell
struct Swirl { double tumble, fastest, mean_speed; };
Swirl swirl(const GasField& g, double deg, double omega) {
  const auto& f = g.frame[size_t(deg / g.mesh->cycle_deg * double(g.frame.size()))]; const int n = f.nx + 1;
  std::vector<double> X(size_t(n * (f.ny + 1))), Y = X; g.mesh->nodes(f.deg, f.nx, f.ny, X.data(), Y.data());
  double m = 0, cx = 0, cy = 0, L = 0, I = 0, top = 0, sp = 0;
  for (int pass = 0; pass < 2; pass++) for (int j = 0; j < f.ny; j++) for (int i = 0; i < f.nx; i++) {
    const size_t a = size_t(j * n + i), b = a + size_t(n), k = size_t(j * f.nx + i);
    const double x = 0.25 * (X[a] + X[a + 1] + X[b] + X[b + 1]), y = 0.25 * (Y[a] + Y[a + 1] + Y[b] + Y[b + 1]), A = 0.5 * std::fabs((X[b + 1] - X[a]) * (Y[b] - Y[a + 1]) - (X[b] - X[a + 1]) * (Y[b + 1] - Y[a])), q = f.p[k] / f.T[k] * A * g.mesh->depth(x);
    if (!pass) { m += q; cx += q * x; cy += q * y; continue; }
    const double dx = x - cx / m, dy = y - cy / m, v = std::hypot(f.u[k], f.v[k]); L += q * (dx * f.v[k] - dy * f.u[k]); I += q * (dx * dx + dy * dy); top = std::max(top, v); sp += q * v / m;
  }
  return {L / I / omega, top, sp};
}
Fe grid(int nx, int ny, const std::function<Point(double, double)>& f) {
  Fe e; std::vector<Point> p; std::vector<std::array<int, 4>> q;
  for (int j = 0; j <= ny; j++) for (int i = 0; i <= nx; i++) p.push_back(f(double(i) / nx, double(j) / ny));
  for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) { const int a = j * (nx + 1) + i; q.push_back({a, a + 1, a + nx + 2, a + nx + 1}); }
  e.build(p, q); return e;
}
}  // namespace

TEST(10, "Moving mesh: a uniform flow stays uniform") {
  Engine a(preset("k20a2"), tables(), Calibration(), Grid()), b(preset("renesis_std"), tables(), Calibration(), Grid());
  const auto pa = mesh_of(a), pb = mesh_of(b);
  double worst = 0; for (double d = 0; d < 720; d += 15) { const double V = [&] { std::vector<double> X(49 * 25), Y = X; pa->nodes(d, 48, 24, X.data(), Y.data()); double v = 0; for (int j = 0; j < 24; j++) for (int i = 0; i < 48; i++) { const size_t k = size_t(j * 49 + i); v += 0.5 * ((X[k + 50] - X[k]) * (Y[k + 49] - Y[k + 1]) - (X[k + 49] - X[k + 1]) * (Y[k + 50] - Y[k])) * pa->depth(0.5 * (X[k] + X[k + 1])); } return v; }(); worst = std::max(worst, std::fabs(V / pa->volume(d) - 1)); }
  check_max("piston: volume of the slab against the cylinder's", 100 * worst, 0.5, "%");
  check_max("piston, 90 degrees over top centre at 3,000 rpm", uniform_flow_error(*pa, 48, 24, pa->fire_deg - 60, 90, 3000, 0, 25, 4), 1e-10);
  check_max("rotor, 90 degrees over top centre at 3,000 rpm", uniform_flow_error(*pb, 96, 12, pb->fire_deg - 60, 90, 3000, 40, 25, 4), 1e-10);
}

TEST(10, "Motored cycle against the zone model") {
  for (auto [id, rpm] : {std::pair{"k20a2", 3000.0}, {"renesis_std", 4000.0}}) {
    const EngineSpec s = preset(id); GasOptions o = field_mesh(s, rpm); if (!s.rotary()) o.nx = 48, o.ny = 24;
    const Run r = motored(s, rpm, o); double at = 0; const double w = worst_pressure(r, at);
    note("%s at %.0f rpm: worst at %.0f degrees; %ld steps, %.0f s", s.name.c_str(), rpm, at, r.gas.steps, r.gas.seconds);
    check_max(std::string(id) + ", mean pressure at every angle", w, 3, "%");
    check_max(std::string(id) + ", mass against what the ports brought", std::fabs(r.gas.mass_error), 1e-6);
    if (s.rotary()) continue;
    // The jets past the valve must show: gas moving much faster than the piston, and turning about its own middle
    const double om = rpm / 60 * 2 * kPi, piston = 2 * s.stroke_mm * 1e-3 * rpm / 60;
    double most = 0, fast = 0; for (double d = 40; d <= 140; d += 4) { const Swirl w2 = swirl(r.gas, d, om); most = std::max(most, std::fabs(w2.tumble)); fast = std::max(fast, w2.fastest); }
    check_min("intake: fastest gas over mean piston speed", fast / piston, 4, "times");
    check_min("intake: turning of the whole charge over crank speed", most, 0.2, "times");
  }
}

TEST(10, "Fired cycle against Solve") {
  struct Case { const char* id; double rpm; };
  for (const Case c : {Case{"k20a2", 6000}, {"v8", 3500}, {"renesis_std", 6000}}) {
    const EngineSpec s = preset(c.id); const GasOptions o = field_mesh(s, c.rpm); const Run r = fired(s, c.rpm, o);
    const double pf = peak(r, true), pz = peak(r, false), at = r.trace.fire_deg + 20, bf = r.gas.at(at).burned, bz = r.trace.at(at).burned;
    note("%s at %.0f rpm, %d by %d cells: peak %.1f bar, Solve %.1f; burned at 20 degrees %.3f, Solve %.3f; %ld steps, %.0f s", s.name.c_str(), c.rpm, o.nx, o.ny, pf, pz, bf, bz, r.gas.steps, r.gas.seconds);
    check_max(std::string(c.id) + ", peak pressure", 100 * std::fabs(pf / pz - 1), 12, "%");
    check_max(std::string(c.id) + ", mass burned 20 degrees after top centre", 100 * std::fabs(bf - bz), 15, "points");
    check_max(std::string(c.id) + ", mass", std::fabs(r.gas.mass_error), 1e-6);
    check_true(std::string(c.id) + ", about 180 frames a cycle", r.gas.frame.size() >= 170 && r.gas.frame.size() <= 200);
    const MetalField m = solve_metal(s, r.e->chamber(), r.gas, c.rpm);
    for (auto& p : m.part) note("  %-8s %3.0f to %3.0f K, largest von Mises stress in the cycle %.0f MPa", p.name.c_str(), p.coolest(), p.hottest(), p.peak() * 1e-6);
    check_max(std::string(c.id) + ", heat into the metal against heat out", 100 * std::fabs(m.heat_in_W / m.heat_out_W - 1), 1, "%");
    if (!s.rotary()) { check_range(std::string(c.id) + ", hottest place of the crown", m.crown_K, 480, 650, "K"); check_range(std::string(c.id) + ", hottest place of the liner", m.liner_K, 360, 480, "K"); }
  }
}

TEST(10, "One cylinder in under a minute") {
  const EngineSpec s = preset("k20a2");
  double worst = 0;
  for (double rpm : {1500.0, 8000.0}) { const Run r = fired(s, rpm, field_mesh(s, rpm)); note("%.0f rpm: %d by %d cells, %.1f s on 4 threads", rpm, r.gas.frame[90].nx, r.gas.frame[90].ny, r.gas.seconds); worst = std::max(worst, r.gas.seconds);
    if (rpm < 8000) continue;  // the hottest the metal gets
    const MetalField m = solve_metal(s, r.e->chamber(), r.gas, rpm);
    check_range("crown at 8,000 rpm", m.crown_K, 480, 650, "K"); check_range("liner at 8,000 rpm", m.liner_K, 360, 480, "K");
  }
  check_max("slowest", worst, 60, "s");
}

TEST(10, "Heat conduction") {
  Fe e = grid(8, 3, [](double x, double y) { return Point{0.02 * x, 0.01 * y}; });
  auto T = e.heat([&](int k) -> std::pair<double, double> { const Point m = e.middle(e.edges[size_t(k)]); return m.x < 1e-9 ? std::pair{1000.0, 1500.0} : m.x > 0.02 - 1e-9 ? std::pair{5000.0, 360.0} : std::pair{0.0, 0.0}; });
  const double q = (1500 - 360) / (1 / 1000. + 0.02 / e.metal.k_W_mK + 1 / 5000.);
  double worst = 0; for (size_t i = 0; i < T.size(); i++) worst = std::max(worst, std::fabs((T[i] - (1500 - q / 1000 - q * e.node[i].x / e.metal.k_W_mK)) / (1500 - 360)));
  check_max("slab between two films", 100 * worst, 1, "%");
  const double ri = 0.04, ro = 0.06; Fe t = grid(8, 3, [=](double x, double y) { return Point{ri + (ro - ri) * x, 0.03 * y}; }); t.round = true;
  T = t.heat([&](int k) -> std::pair<double, double> { const Point m = t.middle(t.edges[size_t(k)]); return m.x < ri + 1e-9 ? std::pair{1000.0, 1500.0} : m.x > ro - 1e-9 ? std::pair{5000.0, 360.0} : std::pair{0.0, 0.0}; });
  const double Q = (1500 - 360) / (1 / (1000 * ri) + std::log(ro / ri) / t.metal.k_W_mK + 1 / (5000 * ro));
  worst = 0; for (size_t i = 0; i < T.size(); i++) worst = std::max(worst, std::fabs((T[i] - (1500 - Q / (1000 * ri) - Q * std::log(t.node[i].x / ri) / t.metal.k_W_mK)) / (1500 - 360)));
  check_max("wall of a tube between two films", 100 * worst, 1, "%");
}

TEST(10, "Stress") {
  Fe e = grid(4, 4, [](double x, double y) { const double b = 4 * x * (1 - x) * y * (1 - y); return Point{x + 0.08 * std::sin(3 * x + 5 * y) * b, y + 0.1 * std::sin(7 * x + 2 * y) * b}; });
  const double sx = 3e6, sy = -1e6, t = 2e6;
  e.hold([&](int i) { const Point p = e.node[size_t(i)]; return std::hypot(p.x, p.y) < 1e-9 ? 3 : std::hypot(p.x - 1, p.y) < 1e-9 ? 2 : 0; });
  Load l; l.traction = [&](int k) { const Point m = e.middle(e.edges[size_t(k)]); return m.x < 1e-9 ? Point{-sx, -t} : m.x > 1 - 1e-9 ? Point{sx, t} : m.y < 1e-9 ? Point{-t, -sy} : Point{t, sy}; };
  const auto u = e.displace(l); const double E = e.metal.E_Pa, n = e.metal.nu, ex = (sx - n * sy) / E, ey = (sy - n * sx) / E, g = 2 * (1 + n) * t / E;
  double worst = 0; for (size_t i = 0; i < e.node.size(); i++) worst = std::max({worst, std::fabs(u[2 * i] - ex * e.node[i].x - g * e.node[i].y) / g, std::fabs(u[2 * i + 1] - ey * e.node[i].y) / g});
  check_max("patch test on crooked elements, displacement", worst, 1e-9);
  const double ri = 0.04, ro = 0.06, p = 1e7; Fe c = grid(6, 3, [=](double x, double y) { return Point{ri + (ro - ri) * x, 0.03 * y}; }); c.round = true;
  c.hold([&](int i) { return c.node[size_t(i)].y < 1e-9 ? 2 : 0; });
  Load k; k.pressure = [&](int i) { return c.middle(c.edges[size_t(i)]).x < ri + 1e-9 ? p : 0; };
  const auto s = c.solve(k); worst = 0;
  for (size_t i = 0; i < s.size(); i++) { const double r = c.centre(int(i)).x, A = p * ri * ri / (ro * ro - ri * ri), hoop = A * (1 + ro * ro / r / r), rad = A * (1 - ro * ro / r / r); worst = std::max({worst, std::fabs(s[i].z - hoop) / hoop, std::fabs(s[i].x - rad) / hoop}); }
  check_max("thick tube under pressure against Lame", 100 * worst, 2, "%");
  // The real rod, pulled by a pin at each end
  const metal::Rod size = metal::rod_size(0.086, 0.139); Fe r = metal::rod(size);
  r.hold([&](int i) { const Point q = r.node[size_t(i)]; return std::hypot(q.x, q.y + size.R_big) < 1e-6 ? 3 : std::hypot(q.x, q.y - size.L - size.R_small) < 1e-6 ? 1 : 0; });
  const auto a = metal::pin_pressure(r, metal::ring_edges(r, {0, size.L}, size.r_small), {0, size.L}, true, kPi / 2), b = metal::pin_pressure(r, metal::ring_edges(r, {0, 0}, size.r_big), {0, 0}, true, -kPi / 2);
  const double F = 2e4; Load pull; pull.pressure = [&](int i) { return F * (a[size_t(i)] + b[size_t(i)]); };
  const auto v = r.solve(pull); double sum = 0, wide = 0; const double row = (size.L - size.R_big - size.R_small) / 16, mid = 0.5 * (size.R_big + size.L - size.R_small) + 0.5 * row;
  for (size_t i = 0; i < v.size(); i++) if (std::fabs(r.centre(int(i)).y - mid) < 0.5 * row) { sum += v[i].y; wide++; }  // the row of elements just above the middle
  const double w = size.w_big + (size.w_small - size.w_big) * (0.5 + 0.5 / 16);
  note("rod: %.1f MPa over %.0f elements at mid shank, force over area %.1f", sum / wide * 1e-6, wide, F / (w * size.t_shank) * 1e-6);
  check_max("rod, axial stress at mid shank against force over area", 100 * std::fabs(sum / wide / (F / (w * size.t_shank)) - 1), 5, "%");
}

TEST_LONG(10, "Refinement of the gas field") {
  const EngineSpec s = preset("k20a2"); std::vector<Run> r;
  note("K20A2 at 4,000 rpm. Cells   steps    time   peak   burned at +20   indicated work   crown   fastest intake gas");
  std::vector<double> pk, wk;
  for (int nx : {24, 48, 72, 96}) {
    GasOptions o; o.nx = nx; o.ny = nx / 2; const Run a = fired(s, 4000, o); double W = 0; const auto& g = static_cast<const PistonChamber&>(a.e->chamber()).geometry();
    for (double d = 180; d < 540; d += 0.5) W += 0.5 * (a.gas.at(d).p + a.gas.at(d + 0.5).p) * (g.volume((d + 0.5) * kDeg) - g.volume(d * kDeg));
    const MetalField m = solve_metal(s, a.e->chamber(), a.gas, 4000); double v = 0; for (double d = 40; d <= 140; d += 4) v = std::max(v, swirl(a.gas, d, 419).fastest);
    note("%3d by %2d %10ld %6.1f s %6.1f bar %9.3f %14.1f J %10.0f K %8.0f m/s", nx, nx / 2, a.gas.steps, a.gas.seconds, peak(a, true), a.gas.at(380).burned, W, m.crown_K, v);
    pk.push_back(peak(a, true)); wk.push_back(W);
  }
  check_max("peak pressure, 72 against 96 cells across", 100 * std::fabs(pk[2] / pk[3] - 1), 3, "%");
  check_max("work, 72 against 96 cells across", 100 * std::fabs(wk[2] / wk[3] - 1), 2, "%");
}
