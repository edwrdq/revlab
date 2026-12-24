#include "app.hpp"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <algorithm>
#include "scenes.hpp"

namespace rl {
static double now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
double self_test_value(double x) {
  double s = 0;
  for (int k = 1; k <= 1000; k++) s += std::sin(k * x) / (k * std::sqrt(double(k)));
  return s;
}

App::App(std::string d) : data_dir_(std::move(d)) {}
App::~App() { audio_.stop(); }

Json App::start_engine(const std::string& id, bool null_device, int coarseness) {
  Json r = Json::object();
  const bool carry = coarseness >= 0 && live_ && engine_id_ == id;  // the same engine must go on with a coarser grid
  std::shared_ptr<Live> before;
  if (id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos) return r.set("error", "no such engine");
  try {
    if (!tables_) tables_ = std::make_shared<const Tables>(Tables::load(data_dir_ + "/tables.bin"));
    const EngineSpec s = EngineSpec::load(data_dir_ + "/engines/" + id + ".json");
    audio_.stop();
    auto next = std::make_shared<Live>(s, tables_, Live::Spark::Thread, carry ? -1 : coarseness, carry ? coarseness : 0);
    if (coarseness < 0 || engine_id_ != id) note_ = next->coarseness() ? "Live model coarsened to keep up" : "";
    else note_ = "Live model coarsened to keep up";
    if (carry) before = live_;
    live_ = next; spec_ = s; engine_id_ = id;
  } catch (const std::exception& e) { return r.set("error", std::string(e.what())); }
  load_ = load_busy_ = load_made_ = 0;
  if (before) {  // the same engine on a coarser grid: carry on where it was
    live_->throttle = before->throttle.load(); live_->pull_rpm_s = before->pull_rpm_s.load();
    live_->hold_rpm = before->hold_rpm.load() > 0 ? before->rpm.load() : 0;
    live_->set_speed(before->rpm.load());
  }
  Live* e = live_.get();
  if (!audio_.start([e](float* o, int n) { e->generate(o, n); }, null_device)) return r.set("error", "no sound device could be opened");
  if (audio_.is_null && !null_device) note_ = "No sound device found: running silently";
  view_ = "engine";
  return r.set("engine", spec_.name).set("coarseness", live_->coarseness());
}

// If the sound thread needs nearly all the time there is, go on with a coarser grid, and say so.
void App::watch_load() {
  if (!live_ || !audio_.running()) return;
  const double busy = audio_.generator_busy_s.load(), made = double(audio_.frames_made.load()) / AudioOut::kRate;
  if (made - load_made_ < 1.0) return;
  load_ = (busy - load_busy_) / (made - load_made_);
  load_busy_ = busy; load_made_ = made;
  if (load_ > 0.92 && live_->coarseness() < 2) start_engine(engine_id_, audio_.is_null, live_->coarseness() + 1);
}

Json App::command(const std::string& line) {
  std::istringstream in(line);
  std::string c;
  in >> c;
  Json r = Json::object();
  std::lock_guard<std::mutex> lock(mutex_);
  if (c == "calc") {
    double x = 0;
    if (!(in >> x)) return r.set("error", "calc needs a number");
    return r.set("value", self_test_value(x));
  }
  if (c == "volume") {
    double v = 0;
    if (!(in >> v)) return r.set("error", "volume needs a number from 0 to 1");
    audio_.volume = float(std::min(1.0, std::max(0.0, v)));
    return r.set("volume", double(audio_.volume.load()));
  }
  if (c == "sound") {  // sound sine|off [null]
    std::string what, dev;
    in >> what >> dev;
    if (what == "off") { audio_.stop(); live_.reset(); engine_id_.clear(); note_.clear(); view_ = "engine"; return r.set("sound", "off"); }
    if (what != "sine") return r.set("error", "sound needs sine or off");
    phase_ = 0;
    audio_.stop(); live_.reset();
    const bool ok = audio_.start([this](float* o, int n) {
      for (int i = 0; i < n; i++) { o[i] = float(0.5 * std::sin(phase_)); phase_ += 2 * M_PI * 220 / AudioOut::kRate; }
      phase_ = std::fmod(phase_, 2 * M_PI);
    }, dev == "null");
    if (!ok) return r.set("error", "no sound device could be opened");
    return r.set("sound", what);
  }
  if (c == "engine") {  // engine <id> [null] [coarseness]
    std::string id, a;
    bool null = false; int level = -1;
    in >> id;
    while (in >> a) { if (a == "null") null = true; else level = std::max(0, std::min(2, atoi(a.c_str()))); }
    return start_engine(id, null, level);
  }
  if (c == "throttle" || c == "hold" || c == "pull") {
    if (!live_) return r.set("error", "no engine is running");
    double v = 0;
    if (c != "pull" && !(in >> v)) return r.set("error", c + " needs a number");
    if (c == "throttle") { live_->pull_rpm_s = 0; live_->hold_rpm = 0; live_->throttle = std::min(1.0, std::max(0.0, v)); }
    else if (c == "hold") { live_->pull_rpm_s = 0; live_->hold_rpm = v > 0 ? std::min(std::max(v, 500.0), spec_.limit_rpm) : 0; }
    else { live_->throttle = 1; live_->pull_rpm_s = (spec_.limit_rpm - 1500) / 10; live_->hold_rpm = 1500; }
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
    for (const char* id : {"k20a2", "f20c", "single", "inline6", "flat4", "v8", "v12"}) {
      try { Json e = Json::object(); e.set("id", id).set("name", EngineSpec::load(data_dir_ + "/engines/" + id + ".json").name); list.arr.push_back(e); }
      catch (const std::exception&) { /* a missing file just isn't listed */ }
    }
    return r.set("engines", list);
  }
  if (c == "view") { in >> view_; return r.set("view", view_); }
  return r.set("error", "unknown command: " + c);
}

Json App::state() {
  std::lock_guard<std::mutex> lock(mutex_);
  watch_load();
  Json a = Json::object();
  a.set("running", audio_.running()).set("device", audio_.device_name).set("backend", audio_.backend_name)
   .set("null_device", audio_.is_null).set("underruns", double(audio_.underruns.load()))
   .set("callbacks", double(audio_.callbacks.load())).set("played_s", double(audio_.frames_played.load()) / AudioOut::kRate)
   .set("busy_s", audio_.generator_busy_s.load()).set("period_frames", audio_.device_period_frames)
   .set("buffer_frames", audio_.device_buffer_frames).set("volume", double(audio_.volume.load()));
  Json r = Json::object();
  r.set("audio", a).set("frames_drawn", double(frames_drawn_));
  if (live_) {
    Json e = Json::object();
    e.set("id", engine_id_).set("name", spec_.name).set("rpm", live_->rpm.load()).set("torque_Nm", live_->torque_Nm.load()).set("throttle", live_->plate.load())
     .set("manifold_bar", live_->manifold_Pa.load() / 1e5).set("spark_deg", live_->spark_deg.load()).set("redline_rpm", spec_.redline_rpm).set("limit_rpm", spec_.limit_rpm)
     .set("limiting", live_->limiting.load()).set("coarseness", live_->coarseness()).set("cells", live_->cells()).set("threads", live_->threads()).set("load", load_).set("note", note_);
    r.set("engine", e);
  }
  return r;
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

// Every cylinder side by side: piston, gas coloured by temperature, valves. A plain picture until the real renderer.
void App::draw_engine() {
  frame_.color(0, 0x10161c); frame_.color(1, 0x5b6f86); frame_.color(2, 0xb9c2ca); frame_.color(3, 0xeef2f5); frame_.color(4, 0x2a3540);
  for (int i = 0; i < 64; i++) {  // dark blue through red to yellow: 300 to 2900 K
    const double t = i / 63.0;
    auto ch = [](double v) { return uint32_t(std::min(255.0, std::max(0.0, 255 * v))); };
    frame_.color(16 + i, ch(1.6 * t + 0.1) << 16 | ch(2.0 * t - 0.75) << 8 | ch(t < 0.3 ? 0.45 - 0.8 * t : 2.5 * t - 2.0));
  }
  frame_.clear(0);
  std::shared_ptr<Live> live;
  { std::lock_guard<std::mutex> l(mutex_); live = live_; }
  if (!live) return;
  live->view(picture_);
  const int n = int(picture_.cyl.size()), rows = n > 6 ? 2 : 1, per = (n + rows - 1) / rows;
  const double cw = double(frame_.w) / per, ch = double(frame_.h) / rows, bw = std::min(0.72 * cw, 0.42 * ch), sh = 0.55 * ch;
  auto box = [&](double x0, double y0, double x1, double y1, int fill, int edge = -1) {
    frame_.quad({float(x0), float(y0)}, {float(x1), float(y0)}, {float(x1), float(y1)}, {float(x0), float(y1)}, uint8_t(fill), edge);
  };
  for (int i = 0; i < n; i++) {
    const auto& c = picture_.cyl[size_t(i)];
    const double x = (i % per + 0.5) * cw, y = (i / per) * ch + 0.22 * ch, roof = 0.03 * ch, top = y + roof + c.drop * sh;
    const int gas = 16 + int(63 * std::min(1.0, std::max(0.0, (double(c.T_K) - 300) / 2600)));
    box(x - bw / 2 - 5, y - 5, x + bw / 2 + 5, y + sh + 0.2 * ch, 1);
    box(x - bw / 2, y, x + bw / 2, y + sh + 0.2 * ch, 4);
    box(x - bw / 2, y, x + bw / 2, top, gas);
    box(x - bw / 2 + 1, top, x + bw / 2 - 1, top + 0.13 * ch, 2, 3);
    for (int s = 0; s < 2; s++) {  // intake left, exhaust right
      const double vx = x + (s ? 0.24 : -0.24) * bw, lift = 0.05 * ch * std::min(1.2f, s ? c.lift_ex : c.lift_in);
      box(vx - 2, y - 0.12 * ch + lift, vx + 2, y + lift, 3);
      box(vx - 0.17 * bw, y + lift, vx + 0.17 * bw, y + lift + 4, 3);
    }
  }
}

const Frame& App::frame(int w, int h) {
  frame_.resize(w, h);
  std::string view;
  { std::lock_guard<std::mutex> l(mutex_); view = view_; }
  if (view == "test") draw_test_mesh(now_s()); else draw_engine();
  frames_drawn_++;
  return frame_;
}
}  // namespace rl
