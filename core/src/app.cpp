#include "app.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include "notes.hpp"
#include "presets.hpp"
#include "prompt.hpp"
#include "scenes.hpp"

namespace rl {
static constexpr double kHp = 745.69987, kLbFt = 1.3558179;
double App::now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
double self_test_value(double x) {
  double s = 0;
  for (int k = 1; k <= 1000; k++) s += std::sin(k * x) / (k * std::sqrt(double(k)));
  return s;
}
static std::string upper(std::string s) { for (char& c : s) c = char(toupper(c)); return s; }

App::App(std::string d) : data_dir_(std::move(d)), job_([this](const std::string& t, bool bad) { say(t, bad); }) {
  saved_ = model_.to_file(); code_ = model_.code(); fresh_parts();
  shape_ = std::make_shared<const SectionShape>(model_.spec()); shape_code_ = code_;  // 15 ms, so that the first picture isn't empty
  say("  This is " + model_.spec().title() + ". Change it on the left or type a command. HELP lists them.");
}
App::~App() {
  { std::lock_guard<std::mutex> l(mutex_); quit_ = true; }
  wake_.notify_all();
  if (builder_.joinable()) builder_.join();
  job_.stop();
  audio_.stop();
}
std::shared_ptr<const Tables> App::tables() { if (!tables_) tables_ = std::make_shared<const Tables>(Tables::load(data_dir_ + "/tables.bin")); return tables_; }
Model::Loader App::loader() const {
  return [dir = data_dir_](const std::string& id) {
    if (id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos) throw std::runtime_error("there is no example \"" + id + "\"");
    std::ifstream f(dir + "/engines/" + id + ".json"); if (!f) throw std::runtime_error("there is no example \"" + id + "\"");
    std::stringstream s; s << f.rdbuf(); return Json::parse(s.str());
  };
}

// ---- log ----
void App::say(const std::string& text, bool bad, const std::string& key) {
  std::lock_guard<std::mutex> l(log_mutex_);
  if (!key.empty() && !log_.empty() && log_.back().key == key) log_.pop_back();  // one line for a button pressed many times
  std::istringstream in(text);
  for (std::string t; std::getline(in, t);) log_.push_back({t, bad, key});
  if (log_.size() > 600) log_.erase(log_.begin(), log_.begin() + 200);
  log_rev_++;
}

// ---- model ----
void App::fresh_parts() { const auto& s = model_.spec(); ring_.assign(size_t(s.cylinders), 0.0); seal_.assign(size_t(s.cylinders), 1.0); wear_said_ = cooked_ = false; }
void App::set_up(Live& e) const { e.ambient_K = cooling_.ambient_K; e.radiator = cooling_.radiator; e.fan = cooling_.fan; e.thermostat_K = cooling_.thermostat_K; e.speedup = cooling_.speedup; e.load = brake_; }
void App::changed() {
  const std::string c = model_.code();
  if (c == code_) return;
  code_ = c; form_rev_++; solid_changed();
  if (job_.busy() && !current()) job_.only_curve();
  if (ring_.size() != size_t(model_.spec().cylinders)) fresh_parts();
  if (show_ > model_.spec().pipes_in()) show_ = 0;
  want_build(0.25);
}
void App::load(Model m) {
  if (dirty_ && model_.code() != m.code()) say("  The engine before, not saved: LOAD," + model_.code());
  model_ = std::move(m); code_.clear(); show_ = 0; solid_.select = -1; reset_view(); fresh_parts(); start_ = 1; changed();
  say("  Loaded " + (model_.base_id().empty() ? "" : model_.spec().name + ": ") + model_.spec().title() + ".");
}
bool App::current() const { const auto s = job_.now(); return s && s->code == code_ && s->ambient_K == cooling_.ambient_K; }
std::string App::status() const {
  std::string t;
  const auto s = job_.now();
  if (job_.busy()) t = job_.status();
  else if (!s) t = "Press Solve";
  else if (!current()) t = s->code == code_ ? "Air temperature changed. Press Solve." : "Model changed. Press Solve.";
  else if (job_.failed()) t = job_.status();
  else t = s->complete ? "Solved" : "Stopped. Press Solve.";
  if (!note_.empty()) t += (t.back() == '.' ? " " : ". ") + note_;
  return t;
}
void App::solve() {
  const auto s = job_.now(); const EngineSpec& e = model_.spec();
  const int unit = show_ > 0 ? show_ - 1 : 0, chamber = e.rotary() ? 3 * unit : unit;
  SolveJob::Order o; o.spec = e; o.code = code_; o.ring_mm2 = ring_; o.seal_wear = seal_; o.ambient_K = cooling_.ambient_K; o.cooked = cooked_; o.chamber = chamber;
  if (current() && s->complete && solved_ring_ == ring_ && solved_seal_ == seal_) {
    const bool have = s->field.count(chamber) > 0;
    if (job_.busy()) { say("  Already at it."); return; }
    if (have) { say("  Nothing has changed since the last Solve."); return; }
    char b[96]; snprintf(b, sizeof b, "  The curves still hold. Solving fields of %s %d.", e.rotary() ? "rotor" : "cylinder", unit + 1); say(b);
    o.known = s;
  } else if (s && s->complete) before_ = s;
  try { o.tables = tables(); } catch (const std::exception& x) { say(std::string("  Could not solve: ") + x.what() + ".", true); return; }
  solved_ring_ = ring_; solved_seal_ = seal_;
  job_.start(std::move(o));
}

void App::run(const std::string& text, bool typed) {
  std::vector<std::string> w(1);
  for (char c : text) if (c == ',' || c == '=' || isspace(static_cast<unsigned char>(c))) { if (!w.back().empty()) w.emplace_back(); } else w.back() += c;
  if (w.back().empty()) w.pop_back();
  if (w.empty()) return;
  w[0] = upper(w[0]);
  const std::string c = w[0], a = w.size() > 1 ? upper(w[1]) : "", key = typed ? "" : c;
  std::string all = c; for (size_t i = 1; i < w.size(); i++) all += "," + (c == "LOAD" || c == "EXAMPLE" ? w[i] : upper(w[i]));
  auto need_one = [&](const char* what) { say("> " + all); say(std::string("  ") + c + " needs " + what + ".", true); };

  std::vector<Model::Line> out;
  if (model_.run(w, out)) {
    if (typed && std::none_of(out.begin(), out.end(), [](auto& l) { return l.text.compare(0, 2, "> ") == 0; })) say("> " + all);
    for (auto& l : out) say(l.text, l.bad, l.text.compare(0, 2, "> ") == 0 ? (key.empty() ? "" : l.text.substr(0, l.text.rfind(','))) : "");
    changed(); return;
  }
  if (c == "SOLVE") { say("> SOLVE"); solve(); return; }
  if (c == "STOP") { say("> STOP"); if (job_.busy()) job_.stop(); else say("  Nothing is being solved."); return; }
  if (c == "SHARE") { say("> SHARE"); say("  Share code: " + code_); return; }
  if (c == "LOAD" || c == "EXAMPLE" || c == "NEW") {
    if (c != "NEW" && w.size() < 2) { need_one(c == "LOAD" ? "a share code" : "a name, such as v12"); return; }
    say("> " + all);
    try {
      Model m = c == "NEW" ? Model() : c == "LOAD" ? Model::from_code(w[1], loader()) : Model::example(w[1], loader());
      load(std::move(m)); path_.clear(); saved_ = model_.to_file(); dirty_ = false;
    } catch (const std::exception& e) { say(std::string("  Not loaded: ") + e.what() + ".", true); }
    return;
  }
  if (c == "PLOT") {
    static const std::map<std::string, Plot> p{{"TEMP", Plot::Temperature}, {"TEMPERATURE", Plot::Temperature}, {"PRES", Plot::Pressure}, {"PRESSURE", Plot::Pressure}, {"VEL", Plot::Velocity}, {"VELOCITY", Plot::Velocity}, {"STRESS", Plot::Stress}, {"SOLID", Plot::Solid}};
    const auto i = p.find(a); if (i == p.end()) { need_one("TEMP, PRES, VEL, STRESS or SOLID"); return; }
    static const char* n[] = {"TEMP", "PRES", "VEL", "STRESS", "SOLID"};
    plot_ = i->second; solid_changed(); if (plot_ == Plot::Solid && block_code_ != code_) want_build(0);
    say(std::string("> PLOT,") + n[int(plot_)], false, key); return;
  }
  if (c == "SHOW") {
    const int n = a == "ALL" ? 0 : atoi(a.c_str());
    if (a != "ALL" && (n < 1 || n > model_.spec().pipes_in())) { need_one(("ALL or 1 to " + std::to_string(model_.spec().pipes_in())).c_str()); return; }
    show_ = n; say("> SHOW," + (n ? std::to_string(n) : std::string("ALL")), false, key); return;
  }
  if (c == "MESH") { if (a != "ON" && a != "OFF") { need_one("ON or OFF"); return; } mesh_ = a == "ON"; say("> MESH," + a, false, key); return; }
  // ---- the rendered view. Any of these brings it up ----
  auto solid = [&](const std::string& t) { solid_changed(); if (plot_ != Plot::Solid) { plot_ = Plot::Solid; if (block_code_ != code_) want_build(0); } say("> " + t, false, key); };
  if (c == "SHADED") { solid_.inside = false; solid_.explode = 0; solid(c); return; }
  if (c == "INSIDE" || c == "EDGES") { if (a != "ON" && a != "OFF") { need_one("ON or OFF"); return; } (c == "EDGES" ? solid_.edges : solid_.inside) = a == "ON"; solid(c + "," + a); return; }
  if (c == "EXPLODE" || c == "ZOOM") {
    char* e = nullptr; const double v = strtod(a.c_str(), &e); if (a.empty() || *e) { need_one(c == "ZOOM" ? "a percentage, 50 to 800" : "a percentage, 0 to 100"); return; }
    const double q = c == "ZOOM" ? std::clamp(v, 50.0, 800.0) : std::clamp(v, 0.0, 100.0); (c == "ZOOM" ? solid_.zoom : solid_.explode) = q / 100; solid(c + "," + Model::short_number(q)); return;
  }
  if (c == "FINISH") {
    static const std::map<std::string, Finish> f{{"CAST", Finish::Cast}, {"POLISHED", Finish::Polished}, {"PAINTED", Finish::Painted}};
    const auto i = f.find(a); if (i == f.end()) { need_one("CAST, POLISHED or PAINTED"); return; } solid_.finish = i->second; solid(c + "," + a); return;
  }
  if (c == "PAINT") {
    std::string h = a; if (!h.empty() && h[0] == '#') h.erase(0, 1); char* e = nullptr; const unsigned long v = strtoul(h.c_str(), &e, 16);
    if (h.size() != 6 || *e || h.find_first_not_of("0123456789ABCDEF") != std::string::npos) { need_one("a colour, such as #A01818"); return; } solid_.paint = uint32_t(v); solid("PAINT,#" + h); return;
  }
  if (c == "RESETVIEW") { reset_view(); solid_.select = -1; solid(c); return; }
  if (c == "RENDER") { solid(c); render_ = true; return; }
  if (c == "SOUND") {
    if (a != "ON" && a != "OFF") { need_one("ON or OFF"); return; }
    say("> SOUND," + a, false, key);
    sound_on_ = a == "ON"; need();
    if (sound_on_) {
      audio_.volume = float(volume_);
      if (!live_ || live_code_ != code_) want_build(0); else if (!audio_.running() && !start_sound(false)) say("  No sound device could be opened.", true);
    } else { audio_.volume = 0; if (!sine_ && throttle_ <= 0 && live_ && live_->hold_rpm.load() <= 0) audio_.stop(); }
    return;
  }
  if (c == "VOLUME") {
    char* e = nullptr; const double v = strtod(a.c_str(), &e); if (a.empty() || *e) { need_one("a number, 0 to 100"); return; }
    volume_ = std::clamp(v, 0.0, 100.0) / 100; if (sound_on_ || sine_) audio_.volume = float(volume_);
    say("> VOLUME," + Model::short_number(100 * volume_), false, key); return;
  }
  if (c == "THROTTLE" || c == "PULL" || c == "HOLD") {
    char* e = nullptr; const double v = strtod(a.c_str(), &e); if (c != "PULL" && (a.empty() || *e)) { need_one(c == "HOLD" ? "a speed, or 0 to let go" : "a number, 0 to 100"); return; }
    say("> " + all, false, key); need();
    if (!live_ || live_code_ != code_) { say("  The engine isn't running yet. Try again in a second.", true); want_build(0); return; }
    if (!audio_.running()) start_sound(false);
    if (c == "THROTTLE") { live_->pull_rpm_s = 0; live_->hold_rpm = 0; live_->throttle = throttle_ = std::clamp(v, 0.0, 100.0) / 100; }
    else if (c == "HOLD") { live_->pull_rpm_s = 0; live_->hold_rpm = v > 0 ? std::clamp(v, 500.0, limit_rpm_) : 0; }
    else { live_->throttle = throttle_ = 1; live_->pull_rpm_s = (limit_rpm_ - 1500) / 10; live_->hold_rpm = 1500; }
    return;
  }
  // ---- the test stand: air, cooling, load ----
  if (c == "AIR" || c == "RADIATOR" || c == "THERMOSTAT" || c == "WARMUP" || c == "BRAKE") {
    struct { const char* c; double lo, hi; const char* need; } const q[] = {{"AIR", -20, 50, "a temperature of the air in \u00b0C, -20 to 50"}, {"RADIATOR", 20, 200, "a size in % of the one that fits, 20 to 200"}, {"THERMOSTAT", 60, 105, "the temperature in \u00b0C where it opens, 60 to 105"},
      {"WARMUP", 1, 50, "how many times faster heat runs than the engine, 1 to 50"}, {"BRAKE", 0, 100, "a load in %, 0 to 100"}};
    const auto& r = *std::find_if(std::begin(q), std::end(q), [&](auto& x) { return c == x.c; });
    char* e = nullptr; double v = strtod(a.c_str(), &e); if (a.empty() || *e || !std::isfinite(v)) { need_one(r.need); return; }
    const double u = std::clamp(v, r.lo, r.hi);
    if (c == "AIR") cooling_.ambient_K = u + kCelsius; else if (c == "RADIATOR") cooling_.radiator = u / 100; else if (c == "THERMOSTAT") cooling_.thermostat_K = u + kCelsius; else if (c == "WARMUP") cooling_.speedup = u; else brake_ = u / 100;
    if (live_) set_up(*live_);
    say("> " + c + "," + Model::short_number(v), false, key);
    if (u != v) say("  " + c + " goes from " + Model::short_number(r.lo) + " to " + Model::short_number(r.hi) + ". Used " + Model::short_number(u) + ".", true);
    return;
  }
  if (c == "FAN") {
    if (a != "ON" && a != "OFF" && a != "AUTO") { need_one("ON, OFF or AUTO"); return; }
    cooling_.fan = a == "ON" ? 1 : a == "OFF" ? 0 : 2; if (live_) set_up(*live_); say("> FAN," + a, false, key); return;
  }
  if (c == "START") {
    if (a != "COLD" && a != "WARM") { need_one("COLD or WARM"); return; }
    say("> START," + a, false, key); start_ = a == "WARM"; live_code_.clear(); build_no_++; want_build(0); need(); return;
  }
  if (c == "REPAIR") { say("> REPAIR"); const std::string n = wear_note(model_.spec(), ring_, seal_, cooked_); fresh_parts(); start_ = 1; live_code_.clear(); want_build(0); say(n.empty() ? "  Nothing was broken." : "  Rings, seals and pistons are new."); return; }
  if (c == "CLEAR") { std::lock_guard<std::mutex> l(log_mutex_); log_.clear(); log_rev_++; return; }
  if (c == "HELP") { say("> HELP"); say(Model::help()); return; }
  say("> " + text); say("  Not a command. HELP lists them.", true);
}

// ---- live engine ----
bool App::start_sound(bool null_device) {
  playing_ = live_.get(); coming_ = nullptr; spent_.clear();
  load_ = load_busy_ = load_made_ = 0; need();
  keep_fast_cores_free(true);
  audio_.volume = float(sound_on_ ? volume_ : 0);
  const bool ok = audio_.start([this](float* o, int n) {
    Live* a = playing_.load();
    if (Live* b = coming_.exchange(nullptr)) {  // another engine takes over: one goes down while the other comes up, for 2 ms
      float t[AudioOut::kBlock];
      if (a) a->generate(o, n); else std::fill(o, o + n, 0.f);
      b->generate(t, n);
      for (int i = 0; i < n; i++) { const float w = float(i + 1) / float(n); o[i] += w * (t[i] - o[i]); }
      playing_.store(b);
    } else if (a) a->generate(o, n);
    else std::fill(o, o + n, 0.f);
  }, null_device);
  if (ok && audio_.is_null && !null_device && sound_on_) note_ = "No sound device found: running silently";
  return ok;
}
void App::adopt(std::shared_ptr<Live> next) {
  note_ = next->coarseness() ? "Live model coarsened to keep up" : "";
  limit_rpm_ = model_.spec().limit_rpm; live_name_ = model_.spec().name;
  if (audio_.running() && !sine_) { spent_.push_back(live_); live_ = next; coming_ = next.get(); need(); }
  else if (!sine_) { live_ = next; start_sound(false); }
}
void App::want_build(double wait_s) {
  want_build_ = true; build_at_ = now() + wait_s;
  if (!builder_.joinable()) builder_ = std::thread([this] { builder(); });
  wake_.notify_all();
}
// Makes the shapes of the picture and the live engine for a changed model, while the old engine goes on running.
void App::builder() {
  run_on_fast_cores();
  std::unique_lock<std::mutex> l(mutex_);
  for (;;) {
    wake_.wait(l, [&] { return quit_ || want_build_; });
    while (!quit_ && now() < build_at_) wake_.wait_for(l, std::chrono::duration<double>(build_at_ - now()));
    if (quit_) return;
    want_build_ = false;
    const EngineSpec s = model_.spec(); const std::string code = code_; const int no = build_no_;
    const std::vector<double> ring = ring_, seal = seal_; const int start = start_; const HeatModel heat = heat_;
    std::shared_ptr<const Tables> tab;
    try { tab = tables(); } catch (const std::exception& e) { note_ = e.what(); continue; }
    building_ = true;
    auto blocks = [&] {                          // the solid bodies of the same shape
      if (want_build_ || shape_code_ != code || block_code_ == code) return;
      const auto sh = shape_; l.unlock(); auto b = std::make_shared<const Block>(sh); l.lock(); if (code == code_) { solid_.block = b; block_code_ = code; }
    };
    try {
      if (shape_code_ != code) { l.unlock(); auto sh = std::make_shared<const SectionShape>(s); l.lock(); shape_ = sh; shape_code_ = code; }
      if (plot_ == Plot::Solid) blocks();
      if (!want_build_ && !sine_ && no == build_no_ && live_code_ != code) {
        const double rpm = live_ && audio_.running() ? live_->rpm.load() : 0, thr = throttle_;
        l.unlock();
        auto next = std::make_shared<Live>(s, tab, Live::Spark::Thread, -1, 1, 1);
        next->set_wear(ring, seal); set_up(*next);
        if (start == 2 && heat.T[0] > 0 && heat.rotary() == s.rotary()) next->start_heat(heat); else next->start_heat(start == 0);
        next->start_at(rpm > 0 ? std::min(rpm, s.limit_rpm) : 1.3 * s.idle_rpm, thr);
        float b[AudioOut::kBlock]; for (int i = 0; i < 125; i++) next->generate(b, AudioOut::kBlock);  // a quarter of a second, so its pipes are already moving
        l.lock();
        if (!want_build_ && !quit_ && !sine_ && no == build_no_ && code == code_) { next->throttle = throttle_; live_code_ = code; start_ = 2; heat_ = next->engine().heat; set_up(*next); adopt(next); }
      }
      blocks();
    } catch (const std::exception& e) { if (!l.owns_lock()) l.lock(); say(std::string("  This engine doesn't run: ") + e.what() + ".", true); }
    building_ = false;
  }
}
// If the sound thread needs nearly all the time there is, it goes on with a coarser grid, and the window says so.
void App::watch() {
  keep_fast_cores_free(audio_.running());
  spent_.erase(std::remove_if(spent_.begin(), spent_.end(), [&](auto& p) { return p.get() != playing_.load() && p.get() != coming_.load(); }), spent_.end());
  if (!live_ || !audio_.running() || sine_) return;
  const double busy = audio_.generator_busy_s.load(), made = double(audio_.frames_made.load()) / AudioOut::kRate;
  if (made - load_made_ >= 1.0) {
    load_ = (busy - load_busy_) / (made - load_made_);
    load_busy_ = busy; load_made_ = made;
    if (load_ > 0.85 && playing_.load() == live_.get() && live_->coarsen()) note_ = "Live model coarsened to keep up";
  }
  ZoneCycle z;
  if (live_->cycle(z)) {
    if (live_code_ == code_ && z.ring_mm2.size() == ring_.size()) {
      ring_ = z.ring_mm2; seal_ = z.seal_wear;
      heat_ = z.heat; cooked_ = z.heat.worn_mm2 > 0;
      const std::string n = wear_note(model_.spec(), ring_, seal_, cooked_);
      if (!n.empty() && !wear_said_) { say("  " + n + " REPAIR mends it.", true); wear_said_ = true; }
    }
    zones_ = std::make_shared<const ZoneCycle>(std::move(z)); zones_code_ = live_code_;
  }
  // Without sound it only runs as long as somebody revs it, and a little longer to show how it idles.
  if (throttle_ > 0 || live_->hold_rpm.load() > 0) need();
  if (!sound_on_ && !building_ && now() - needed_at_ > 5 && zones_code_ == live_code_) audio_.stop();
}

// ---- commands from the page and the tests ----
Json App::command(const std::string& line) {
  std::istringstream in(line);
  std::string c;
  in >> c;
  Json r = Json::object();
  if (c == "pick") {                             // pick <x> <y>: the part of the tree at that pixel of the last picture
    int x = -1, y = -1; in >> x >> y; std::lock_guard<std::mutex> f(frame_mutex), l(mutex_); return r.set("part", plot_ == Plot::Solid && !tracer_.active() ? solid_view_.pick(x, y) : -1);
  }
  std::lock_guard<std::mutex> lock(mutex_);
  auto rest = [&] { std::string t; std::getline(in >> std::ws, t); return t; };
  if (c == "run" || c == "do") { run(rest(), c == "run"); return r.set("code", code_); }  // typed, or done with the mouse
  if (c == "solid") return solid(rest());
  if (c == "hello") { if (!live_ && !building_ && !want_build_) want_build(0); return r.set("engine", model_.spec().title()); }
  if (c == "form") return form().set("rev", form_rev_);
  if (c == "log") {
    std::lock_guard<std::mutex> l(log_mutex_);
    Json a = Json::array(); for (auto& x : log_) a.arr.push_back(Json::object().set("t", x.text).set("bad", x.bad));
    return r.set("lines", a).set("rev", log_rev_);
  }
  if (c == "results") return results();
  if (c == "pressure") return pressure();
  if (c == "still") { std::string v; in >> v; still_ = v == "1"; return r.set("still", still_); }
  if (c == "open") {
    const std::string p = rest();
    try { Model m = Model::from_file(read_file(p), loader()); const std::string code = m.code(); say("> LOAD," + code); load(std::move(m)); path_ = p; saved_ = model_.to_file(); dirty_ = false; }
    catch (const std::exception& e) { say("  Could not open " + p.substr(p.rfind('/') + 1) + ": " + e.what() + ".", true); return r.set("error", std::string(e.what())); }
    return r.set("opened", p);
  }
  if (c == "save") {
    std::string p = rest(); if (p.empty()) p = path_;
    if (p.empty()) return r.set("error", "no file");
    if (p.size() < 7 || p.compare(p.size() - 7, 7, ".revlab") != 0) p += ".revlab";
    const std::string t = model_.to_file();
    // written beside it first, so a full disk can't take the old file along
    { std::ofstream f(p + ".part", std::ios::binary); f << t; f.flush(); if (!f) { std::remove((p + ".part").c_str()); say("  Could not save to " + p + ".", true); return r.set("error", "could not write"); } }
    if (std::rename((p + ".part").c_str(), p.c_str()) != 0) { say("  Could not save to " + p + ".", true); return r.set("error", "could not write"); }
    path_ = p; saved_ = t; dirty_ = false; say("  Saved to " + p.substr(p.rfind('/') + 1) + ".");
    return r.set("saved", p);
  }
  if (c == "calc") {
    double x = 0;
    if (!(in >> x)) return r.set("error", "calc needs a number");
    return r.set("value", self_test_value(x));
  }
  if (c == "volume") {
    double v = 0;
    if (!(in >> v)) return r.set("error", "volume needs a number from 0 to 1");
    volume_ = std::min(1.0, std::max(0.0, v)); if (sound_on_ || sine_) audio_.volume = float(volume_);
    return r.set("volume", volume_);
  }
  if (c == "sound") {  // sound sine|off [null]
    std::string what, dev;
    in >> what >> dev;
    if (what != "off" && what != "sine") return r.set("error", "sound needs sine or off");
    audio_.stop(); playing_ = nullptr; coming_ = nullptr; spent_.clear(); live_.reset(); live_code_.clear(); note_.clear(); build_no_++;
    sound_on_ = sine_ = false; throttle_ = 0;
    if (what == "off") { test_view_ = false; return r.set("sound", "off"); }
    phase_ = 0; sine_ = true; audio_.volume = float(volume_);
    const bool ok = audio_.start([this](float* o, int n) {
      for (int i = 0; i < n; i++) { o[i] = float(0.5 * std::sin(phase_)); phase_ += 2 * M_PI * 220 / AudioOut::kRate; }
      phase_ = std::fmod(phase_, 2 * M_PI);
    }, dev == "null");
    if (!ok) { sine_ = false; return r.set("error", "no sound device could be opened"); }
    return r.set("sound", what);
  }
  if (c == "engine") {  // engine <id> [null] [coarseness]: loads an example and starts it, with sound, before it answers
    std::string id, a;
    bool null = false; int level = -1;
    in >> id;
    while (in >> a) { if (a == "null") null = true; else level = std::max(0, std::min(2, atoi(a.c_str()))); }
    try {
      Model m = Model::example(id, loader());
      audio_.stop(); sine_ = false; throttle_ = 0; build_no_++;
      auto next = std::make_shared<Live>(m.spec(), tables(), Live::Spark::Thread, level, 1, 1);
      set_up(*next); next->start_heat(false);
      load(std::move(m)); saved_ = model_.to_file(); dirty_ = false; path_.clear(); start_ = 2; heat_ = next->engine().heat;
      live_ = next; live_code_ = code_; limit_rpm_ = model_.spec().limit_rpm; live_name_ = model_.spec().name; sound_on_ = true; test_view_ = false;
      note_ = next->coarseness() ? "Live model coarsened to keep up" : "";
      if (!start_sound(null)) return r.set("error", "no sound device could be opened");
    } catch (const std::exception& e) { return r.set("error", std::string(e.what())); }
    return r.set("engine", model_.spec().name).set("coarseness", live_->coarseness());
  }
  if (c == "throttle" || c == "hold" || c == "pull") {
    double v = 0;
    if (c != "pull" && !(in >> v)) return r.set("error", c + " needs a number");
    if (c == "throttle") throttle_ = std::min(1.0, std::max(0.0, v));  // also for an engine that is still being built
    need();
    if (!live_) { if (!building_) want_build(0); return c == "throttle" ? r.set(c, v) : r.set("error", "no engine is running"); }
    if (!audio_.running()) start_sound(false);
    if (c == "throttle") { live_->pull_rpm_s = 0; live_->hold_rpm = 0; live_->throttle = throttle_; }
    else if (c == "hold") { live_->pull_rpm_s = 0; live_->hold_rpm = v > 0 ? std::min(std::max(v, 500.0), limit_rpm_) : 0; }
    else { live_->throttle = throttle_ = 1; live_->pull_rpm_s = (limit_rpm_ - 1500) / 10; live_->hold_rpm = 1500; }
    return r.set(c, v);
  }
  if (c == "record") {  // record <seconds>, then: record stop <path without ending>. Writes a wav and a csv of block times
    std::string a, path;
    in >> a;
    if (a != "stop") { const double n = atof(a.c_str()); if (n <= 0 || n > 900) return r.set("error", "record needs 1 to 900 seconds"); audio_.trace_start(n); return r.set("record", n); }
    std::getline(in >> std::ws, path);
    const AudioOut::Trace t = audio_.trace_stop();
    std::vector<float> ms = t.block_ms;
    std::sort(ms.begin(), ms.end());
    auto pct = [&](double q) { return ms.empty() ? 0.0 : double(ms[size_t(q * double(ms.size() - 1))]); };
    double sum = 0, low = 1e9; for (float v : ms) sum += v; for (float v : t.fill_ms) low = std::min(low, double(v));
    if (!path.empty()) {
      write_wav(path + ".wav", t.sound);
      if (FILE* f = fopen((path + ".csv").c_str(), "w")) { fprintf(f, "block_ms,ring_ms\n"); for (size_t i = 0; i < t.block_ms.size(); i++) fprintf(f, "%.4f,%.2f\n", double(t.block_ms[i]), double(t.fill_ms[i])); fclose(f); }
    }
    return r.set("seconds", double(t.sound.size()) / AudioOut::kRate).set("gaps", double(t.gaps)).set("blocks", double(ms.size())).set("block_ms", 1e3 * AudioOut::kBlock / AudioOut::kRate)
            .set("mean_ms", ms.empty() ? 0.0 : sum / double(ms.size())).set("p50_ms", pct(0.5)).set("p99_ms", pct(0.99)).set("max_ms", pct(1)).set("ring_low_ms", ms.empty() ? 0.0 : low);
  }
  if (c == "engines") {
    Json list = Json::array();
    for (const std::string& id : preset_ids()) {
      try { Json e = Json::object(); e.set("id", id).set("name", EngineSpec::load(data_dir_ + "/engines/" + id + ".json").name); list.arr.push_back(e); }
      catch (const std::exception&) { /* a missing file just isn't listed */ }
    }
    return r.set("engines", list);
  }
  if (c == "view") { std::string v; in >> v; test_view_ = v == "test"; return r.set("view", v); }
  return r.set("error", "unknown command: " + c);
}

Json App::solid(const std::string& line) {
  std::istringstream in(line); std::string c; in >> c; Json r = Json::object();
  if (c == "orbit") {                            // degrees. It stops before it would flip
    double x = 0, y = 0; in >> x >> y; solid_changed(); solid_.yaw = std::remainder(solid_.yaw + x, 360.0); solid_.pitch = std::clamp(solid_.pitch + y, -80.0, 80.0);
    return r.set("yaw", solid_.yaw).set("pitch", solid_.pitch);
  }
  if (c == "zoom") { double f = 1; in >> f; if (f > 0) { solid_changed(); solid_.zoom = std::clamp(solid_.zoom * f, 0.5, 8.0); } return r.set("zoom", solid_.zoom); }
  if (c == "select") { int k = -1; in >> k; if (k != solid_.select) { solid_.select = k; solid_changed(); } return r.set("select", solid_.select); }
  if (c == "png") {
    std::string p; std::getline(in >> std::ws, p); if (p.empty()) return r.set("error", "no file");
    if (p.size() < 4 || p.compare(p.size() - 4, 4, ".png") != 0) p += ".png";
    if (!tracer_.save_png(p)) { say(tracer_.finished() ? "  Could not save to " + p + "." : "  Press Render first, and let it finish.", true); return r.set("error", "not saved"); }
    say("  Picture saved to " + p.substr(p.rfind('/') + 1) + "."); return r.set("saved", p);
  }
  return r.set("error", "unknown command: solid " + c);
}

// ---- what the page shows ----
Json App::form() { return model_.form(); }
Json App::results() {
  const auto s = job_.now();
  auto curve = [](const Solution* p) {
    Json r = Json::object(), a = Json::array(), h = Json::array(), t = Json::array();
    if (p) for (auto& e : p->curve) { a.arr.emplace_back(e.rpm); h.arr.emplace_back(std::round(10 * e.power_W / kHp) / 10); t.arr.emplace_back(std::round(10 * e.torque_Nm / kLbFt) / 10); }
    r.set("rpm", a).set("hp", h).set("tq", t);
    if (p && !p->curve.empty()) { const auto &x = p->best_power(), &y = p->best_torque(); r.set("peak_hp", x.power_W / kHp).set("peak_hp_rpm", x.rpm).set("peak_tq", y.torque_Nm / kLbFt).set("peak_tq_rpm", y.rpm).set("limit", p->spec.limit_rpm).set("title", p->spec.title()); }
    return r;
  };
  return Json::object().set("now", curve(s.get())).set("before", curve(before_.get())).set("rev", result_rev_);
}
Json App::pressure() {
  const auto s = job_.now(); const EngineSpec& e = model_.spec();
  std::shared_ptr<const ZoneCycle> z; char b[96] = "Nothing has run yet.";
  if (s && s->code == code_ && s->zones) { z = s->zones; snprintf(b, sizeof b, "Solved, %.0f rpm, full throttle.", z->rpm); }
  else if (zones_ && zones_code_ == code_) { z = zones_; snprintf(b, sizeof b, "Live engine, %.0f rpm.", z->rpm); }
  Json r = Json::object(), all = Json::array();
  const double cycle = e.cycle_deg();
  if (z && z->at.size() == size_t(e.cylinders * ZoneCycle::kBins)) {
    const auto fire = e.firing_angles_deg();
    for (int i = 0; i < e.cylinders; i++) {
      Json c = Json::array();
      for (int k = 0; k <= 180; k++) { double a = std::fmod(k * cycle / 180 - fire[size_t(i)], cycle); if (a < 0) a += cycle; c.arr.emplace_back(std::round(100 * double(z->get(i, a / cycle).p_bar)) / 100); }
      all.arr.push_back(c);
    }
  }
  const int unit = std::max(show_, 1) - 1;
  return r.set("cycle", cycle).set("note", b).set("chosen", e.rotary() ? 3 * unit : unit).set("curves", all);
}
// The row by the throttle. State: cold, warn or hot where it isn't normal. The limits are estimates of where a driver should care.
Json App::gauges() const {
  const auto& g = live_->gauge; const bool rot = model_.spec().rotary();
  Json out = Json::array();
  auto put = [&](const char* id, const std::string& name, double v, const char* unit, const char* st, int digits = 0) {
    char b[32]; snprintf(b, sizeof b, "%.*f", digits, std::fabs(v) < 0.5 * std::pow(10, -digits) ? 0.0 : v);
    out.arr.push_back(Json::object().set("id", id).set("name", name).set("v", b).set("unit", unit).set("state", st));
  };
  auto level = [](double v, double cold, double warn, double hot) { return v < cold ? "cold" : v >= hot ? "hot" : v >= warn ? "warn" : ""; };
  const double water = g.coolant_K.load() - kCelsius, oil = g.oil_K.load() - kCelsius, ex = g.exhaust_K.load() - kCelsius, room = g.headroom_K.load(), m = 100 * g.knock_margin.load(), afr = g.afr.load();
  put("coolant", "Coolant", water, "\u00b0C", g.coolant_level.load() < 0.9 ? "hot" : level(water, 60, 108, 118));
  put("oil", "Oil", oil, "\u00b0C", level(oil, 60, 145, 160));
  put("exhaust", "Exhaust", ex, "\u00b0C", level(ex, -300, 900, 950));
  put("piston", rot ? "Rotor" : "Piston", g.mover_K.load() - kCelsius, "\u00b0C", room <= 0 || g.melted.load() ? "hot" : room < 25 ? "warn" : "");
  put("knock", "Knock margin", m, "%", m < -100 * kTraceKnock ? "hot" : m < 10 ? "warn" : "");
  const bool fuel = !live_->limiting.load() && live_->fuel.load() && !g.melted.load();
  if (fuel) put("afr", "AFR", afr, "", afr > 14.8 ? "warn" : "", 1); else out.arr.push_back(Json::object().set("id", "afr").set("name", "AFR").set("v", "no fuel").set("unit", "").set("state", "warn"));
  put("torque", "Torque", live_->torque_Nm.load() / kLbFt, "lb-ft", "");
  put("load", "Load", g.brake_Nm.load() / kLbFt, "lb-ft", "");
  return out;
}
Json App::state() {
  std::lock_guard<std::mutex> lock(mutex_);
  watch();
  Json a = Json::object();
  a.set("running", audio_.running()).set("device", audio_.device_name).set("backend", audio_.backend_name)
   .set("null_device", audio_.is_null).set("underruns", double(audio_.underruns.load()))
   .set("callbacks", double(audio_.callbacks.load())).set("played_s", double(audio_.frames_played.load()) / AudioOut::kRate)
   .set("busy_s", audio_.generator_busy_s.load()).set("period_frames", audio_.device_period_frames)
   .set("buffer_frames", audio_.device_buffer_frames).set("volume", volume_);
  Json r = Json::object();
  r.set("audio", a).set("frames_drawn", double(frames_drawn_));
  if (live_) {
    const EngineSpec& s = model_.spec();
    Json e = Json::object();
    e.set("id", live_code_ == code_ ? model_.base_id() : "").set("name", live_name_).set("cycle_deg", s.cycle_deg()).set("rpm", live_->rpm.load()).set("torque_Nm", live_->torque_Nm.load()).set("throttle", live_->plate.load())
     .set("manifold_bar", live_->manifold_Pa.load() / 1e5).set("spark_deg", live_->spark_deg.load()).set("redline_rpm", s.redline_rpm).set("limit_rpm", limit_rpm_)
     .set("limiting", live_->limiting.load()).set("coarseness", live_->coarseness()).set("cells", live_->cells()).set("threads", live_->threads()).set("load", load_).set("note", note_).set("fresh", live_code_ == code_).set("gauges", gauges()).set("why", audio_.running() ? power_note(s, *live_) : "At rest. Rev it, open the throttle or turn the sound on.");
    r.set("engine", e);
  }
  const auto s = job_.now();
  if (s.get() != seen_) { seen_ = s.get(); result_rev_++; }
  if (dirty_rev_ != form_rev_) { dirty_rev_ = form_rev_; dirty_ = model_.to_file() != saved_; }
  Json q = Json::object();
  { std::lock_guard<std::mutex> l(log_mutex_); q.set("log_rev", log_rev_); }
  q.set("form_rev", form_rev_).set("result_rev", result_rev_).set("title", model_.spec().title()).set("status", status()).set("solving", job_.busy()).set("solved", current() && s->complete)
   .set("stale", s && !s->curve.empty() && !current()).set("dirty", dirty_).set("file", path_).set("sound", sound_on_).set("code", code_).set("throttle", throttle_)
   .set("brake", brake_).set("air_C", std::round(10 * (cooling_.ambient_K - kCelsius)) / 10).set("radiator", cooling_.radiator).set("thermostat_C", std::round(10 * (cooling_.thermostat_K - kCelsius)) / 10).set("warmup", cooling_.speedup).set("fan", cooling_.fan == 0 ? "OFF" : cooling_.fan == 1 ? "ON" : "AUTO");
  static const char* plots[] = {"TEMP", "PRES", "VEL", "STRESS", "SOLID"};
  Json v = Json::object(), lev = Json::array(), lab = Json::array();
  for (double x : notes_.level) lev.arr.emplace_back(x);
  for (auto& x : notes_.label) lab.arr.push_back(Json::object().set("t", x.text).set("x", double(x.x)).set("y", double(x.y)));
  v.set("plot", plots[int(plot_)]).set("mesh", mesh_).set("show", show_).set("units", model_.spec().pipes_in()).set("unit_word", model_.spec().rotary() ? "Rotor" : "Cylinder").set("deg", deg_).set("deg_per_s", turning_)
   .set("name", notes_.name).set("unit", notes_.unit).set("foot", notes_.foot).set("levels", notes_.has_scale ? lev : Json::array()).set("labels", lab).set("w", frame_w_).set("h", frame_h_);
  if (plot_ == Plot::Solid) {
    static const char* fin[] = {"CAST", "POLISHED", "PAINTED"}; char paint[8]; snprintf(paint, sizeof paint, "#%06x", solid_.paint);
    const double y = solid_.yaw * kDeg, p = solid_.pitch * kDeg; Json ax = Json::array(); for (double x : {std::cos(y), -std::sin(p) * std::sin(y), 0.0, std::cos(p), -std::sin(y), -std::sin(p) * std::cos(y)}) ax.arr.emplace_back(x);  // x, y and z on the screen, right and up
    v.set("solid", Json::object().set("inside", solid_.inside).set("edges", solid_.edges).set("explode", std::round(100 * solid_.explode)).set("finish", fin[int(solid_.finish)]).set("paint", paint).set("zoom", solid_.zoom).set("yaw", solid_.yaw).set("pitch", solid_.pitch)
      .set("select", solid_.select).set("fresh", block_code_ == code_).set("triangles", solid_.block ? double(solid_.block->triangles()) : 0).set("render", render_ || tracer_.active() ? tracer_.finished() ? "done" : "drawing" : "").set("share", tracer_.share()).set("axes", ax));
  }
  if (notes_.has_range) v.set("min", notes_.min).set("max", notes_.max);
  return r.set("session", q).set("view", v);
}

// Throwaway content that costs about what a contour view will: 3,528 moving quads with edges.
void App::draw_test_mesh(double t) {
  static const uint32_t band[9] = {0x0018ff, 0x0090ff, 0x00e0ff, 0x00f0a0, 0x10e010, 0xa8f000, 0xffee00, 0xff9000, 0xff1000};
  for (int i = 0; i < 9; i++) frame_.color(i + 1, band[i]);
  frame_.color(0, 0x000000); frame_.color(10, 0x101418);
  frame_.clear(0);
  const int nx = 72, ny = 49;
  auto at = [&](int i, int j) {
    const double x = double(i) / nx, y = double(j) / ny;
    return P2{float((0.06 + 0.88 * x + 0.02 * std::sin(6 * y + 2 * t)) * frame_.w),
              float((0.08 + 0.84 * y * (0.75 + 0.25 * std::cos(1.3 * t)) + 0.02 * std::sin(9 * x + 3 * t)) * frame_.h)};
  };
  for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
    const double f = 0.5 + 0.5 * std::sin(0.13 * i + 0.17 * j + 4 * t) * std::cos(0.09 * i - 0.11 * j - 2 * t);
    frame_.quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), uint8_t(1 + std::min(8, int(f * 9))), 10);
  }
}

const Frame& App::frame(int w, int h) {
  frame_.resize(w, h);
  SectionScene sc; bool test, solid = false, render = false; SolidScene so;
  {
    std::lock_guard<std::mutex> l(mutex_);
    test = test_view_;
    const double t = now(), dt = std::min(0.1, t - drawn_at_); drawn_at_ = t;
    // At 1/20 of the speed of the live engine, or of its idle while none is running
    const bool on = live_ && live_code_ == code_; const double idle = model_.spec().idle_rpm, rpm = on ? live_->rpm.load() : idle;
    turning_ = still_ && throttle_ <= 0 && rpm < 1.5 * idle ? 0 : rpm * 6 / 20;
    deg_ = std::fmod(deg_ + turning_ * dt, model_.spec().cycle_deg());
    if (!test && plot_ == Plot::Solid && solid_.block) {
      solid = true; so = solid_; so.deg = so.block->spec().rotary() == model_.spec().rotary() ? deg_ : 0; render = render_ && block_code_ == code_;
      if (tracer_.active() && !render) { tracer_.show(frame_); notes_ = {}; notes_.name = "Solid model"; if (!tracer_.finished()) notes_.foot = "Drawing line " + std::to_string(int(tracer_.share() * h)) + " of " + std::to_string(h); frame_w_ = w; frame_h_ = h; frames_drawn_++; return frame_; }
    }
    sc.shape = shape_; sc.plot = plot_; sc.mesh = mesh_; sc.show = show_; sc.deg = deg_;
    if (shape_code_ == code_) {  // never a result of another engine
      const auto s = job_.now();
      if (s && s->code == code_) {
        const int unit = std::max(show_, 1) - 1; auto f = s->field.find(model_.spec().rotary() ? 3 * unit : unit);
        if (f == s->field.end()) f = s->field.begin();
        if (f != s->field.end()) { sc.field = f->second; sc.field_of = f->first; sc.field_rpm = s->field_rpm; }
        if (s->zones && job_.busy()) { sc.zones = s->zones; sc.zones_solved = true; }
      }
      if (!sc.zones && zones_code_ == code_) sc.zones = zones_;
    }
  }
  SectionNotes n;
  if (test) draw_test_mesh(now()); else if (solid) { solid_view_.draw(frame_, so, 2); n.name = "Solid model"; } else draw_section(frame_, sc, n);
  std::lock_guard<std::mutex> l(mutex_);
  if (render && render_) { render_ = false; so.select = -1; tracer_.start(so, frame_); }
  notes_ = std::move(n); frame_w_ = w; frame_h_ = h; frames_drawn_++;
  return frame_;
}
}  // namespace rl
