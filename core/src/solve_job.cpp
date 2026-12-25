#include "solve_job.hpp"
#include <algorithm>
#include <cmath>
#include "notes.hpp"
#include "prompt.hpp"

namespace rl {
static constexpr double kHp = 745.69987, kLbFt = 1.3558179;
const EngineReport& Solution::best_power() const { return *std::max_element(curve.begin(), curve.end(), [](auto& a, auto& b) { return a.power_W < b.power_W; }); }
const EngineReport& Solution::best_torque() const { return *std::max_element(curve.begin(), curve.end(), [](auto& a, auto& b) { return a.torque_Nm < b.torque_Nm; }); }

std::vector<double> SolveJob::speeds(const EngineSpec& s) {
  std::vector<double> r;
  const double step = s.pipes_in() <= 4 && !(s.boost_bar > 0) ? 250 : 500;  // more cylinders and turbos take longer
  for (double x = 1500; x < s.limit_rpm - 1; x += step) r.push_back(x);
  r.push_back(s.limit_rpm);
  return r;
}
void SolveJob::start(Order o) {
  stop();
  { std::lock_guard<std::mutex> l(m_); error_.clear(); if (!o.known) { auto s = std::make_shared<Solution>(); s->code = o.code; s->spec = o.spec; now_ = s; } }
  stop_ = false; only_curve_ = false; fields_ = o.known != nullptr; rpm_ = 1500; done_ = 0; busy_ = true;
  thread_ = std::thread([this, o = std::move(o)] { run(o); busy_ = false; });
}
void SolveJob::stop() { stop_ = true; if (thread_.joinable()) thread_.join(); }
std::string SolveJob::status() const {
  { std::lock_guard<std::mutex> l(m_); if (!error_.empty()) return "Could not solve: " + error_; }
  char b[64];
  if (fields_) snprintf(b, sizeof b, "Solving fields, %.0f%%", 100 * done_.load()); else snprintf(b, sizeof b, "Solving, %.0f rpm", rpm_.load());
  return b;
}
static std::string row(double a, double b, double c) { char t[64]; snprintf(t, sizeof t, "%8.0f%8.0f%8.0f", a, b, c); return t; }

static std::shared_ptr<const ZoneCycle> zones_of(const std::vector<Engine::Trace>& t, const Engine& e) {
  auto z = std::make_shared<ZoneCycle>();
  z->rpm = e.crank_rpm(); z->ready = true; z->ring_mm2 = e.ring_mm2; z->seal_wear = e.seal_wear;
  for (auto& c : t) {
    z->wall.push_back(c.wall);
    for (int k = 0; k < ZoneCycle::kBins; k++) {
      const auto r = c.at((k + 0.5) * c.cycle_deg / ZoneCycle::kBins);
      // the zones share the volume by mass times specific volume; at one pressure that goes with temperature
      const double b = r.burned <= 0 ? 0 : r.burned * r.T_b / (r.burned * r.T_b + (1 - r.burned) * r.T_u);
      z->at.push_back({float(r.p * 1e-5), float(r.T_u), float(r.T_b), float(b)});
    }
  }
  return z;
}

void SolveJob::run(Order o) {
  try {
    run_in_background();
    auto sol = o.known ? std::make_shared<Solution>(*o.known) : std::make_shared<Solution>();
    SteadyOptions opt; opt.stop = &stop_; opt.ring_mm2 = o.ring_mm2; opt.seal_wear = o.seal_wear; opt.ambient.T_K = o.ambient_K;
    if (!o.known) {
      sol->code = o.code; sol->spec = o.spec; sol->ambient_K = o.ambient_K;
      const std::vector<double> r = speeds(o.spec);
      std::vector<EngineReport> got(r.size()); std::vector<char> have(r.size(), 0);
      std::atomic<size_t> next{0}; std::string error; std::mutex m; size_t said = 0;
      say_("     rpm   lb-ft      hp", false);
      auto work = [&] {
        run_in_background();
        for (size_t k; (k = next++) < r.size() && !stop_;) {
          EngineReport e;
          try { e = solve_speed(o.spec, o.tables, Calibration(), r[k], opt); }
          catch (const std::exception& x) { std::lock_guard<std::mutex> l(m); if (error.empty()) error = x.what(); stop_ = true; return; }
          std::lock_guard<std::mutex> l(m);
          got[k] = e; have[k] = 1;
          auto s = std::make_shared<Solution>(*sol); s->curve.clear();
          for (size_t i = 0; i < r.size(); i++) if (have[i]) s->curve.push_back(got[i]);
          sol = s; put(s);
          for (; said < r.size() && have[said]; said++) {  // the table comes in order, whichever is done first
            rpm_ = r[std::min(said + 1, r.size() - 1)];
            if (std::fmod(r[said], 1000) < 1 || said + 1 == r.size()) say_(row(r[said], got[said].torque_Nm / kLbFt, got[said].power_W / kHp), false);
          }
        }
      };
      std::vector<std::thread> t;
      for (int i = 1; i < o.threads; i++) t.emplace_back(work);
      work();
      for (auto& x : t) x.join();
      if (!error.empty() && error != "stopped") throw std::runtime_error(error);
      if (stop_) throw std::runtime_error("stopped");
      auto s = std::make_shared<Solution>(*sol); s->complete = true; s->field_rpm = s->best_power().rpm; sol = s; put(s);
      char b[96]; const auto &hp = s->best_power(), &tq = s->best_torque();
      snprintf(b, sizeof b, "  Done. %.0f hp at %.0f, %.0f lb-ft at %.0f.", hp.power_W / kHp, hp.rpm, tq.torque_Nm / kLbFt, tq.rpm); say_(b, false);
      for (auto& w : warnings(o.spec, s->curve)) say_("  " + w, true);
      const std::string w = wear_note(o.spec, o.ring_mm2, o.seal_wear, o.cooked); if (!w.empty()) say_("  " + w + " REPAIR mends it.", true);
    }
    // ---- one speed again, to look inside ----
    if (only_curve_) return;
    fields_ = true; done_ = 0;
    Engine* p = nullptr;
    solve_speed(o.spec, o.tables, Calibration(), sol->field_rpm, opt, &p);
    std::unique_ptr<Engine> e(p);
    std::vector<Engine::Trace> tr;
    for (int i = 0; i < o.spec.cylinders; i++) { if (stop_) throw std::runtime_error("stopped"); tr.push_back(e->trace(i)); }
    { auto s = std::make_shared<Solution>(*sol); s->zones = zones_of(tr, *e); sol = s; put(s); }
    GasOptions g = field_mesh(o.spec, sol->field_rpm); g.threads = o.threads; g.on_thread = run_in_background; g.stop = &stop_; g.done = &done_;
    auto f = std::make_shared<Field>();
    f->gas = solve_gas(o.spec, *o.tables, e->chamber(), tr[size_t(o.chamber)], o.spec.rotary() ? Calibration().rotary.leak_mm2 * 1e-6 * (o.seal_wear.empty() ? 1.0 : o.seal_wear.at(size_t(o.chamber))) : 0, g);
    f->metal = solve_metal(o.spec, e->chamber(), f->gas, sol->field_rpm);
    f->p_low = 1e12f;
    for (auto& q : f->gas.frame) for (size_t i = 0; i < q.T.size(); i++) {
      f->T_top = std::max(f->T_top, q.T[i]); f->p_low = std::min(f->p_low, q.p[i]); f->p_top = std::max(f->p_top, q.p[i]); f->v_top = std::max(f->v_top, std::hypot(q.u[i], q.v[i]));
    }
    for (auto& q : f->metal.part) f->stress_top = std::max(f->stress_top, float(q.peak()));
    auto s = std::make_shared<Solution>(*sol); s->field[o.chamber] = f; put(s);
    char b[96]; snprintf(b, sizeof b, "  Fields of %s %d solved at %.0f rpm, full throttle.", o.spec.rotary() ? "rotor" : "cylinder", o.spec.pipe_of(o.chamber) + 1, sol->field_rpm); say_(b, false);
  } catch (const std::exception& x) {
    if (std::string(x.what()) == "stopped" || stop_) { if (std::string(x.what()) == "stopped") { if (!only_curve_) say_("  Stopped.", false); return; } }
    { std::lock_guard<std::mutex> l(m_); error_ = x.what(); }
    say_(std::string("  Could not solve: ") + x.what() + ".", true);
  }
}
}  // namespace rl
