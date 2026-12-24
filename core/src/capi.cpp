#include "revlab.h"
#include <cstring>
#include <new>
#include "app.hpp"

struct rl_engine { rl::App app; };

static size_t put(const std::string& s, char* out, size_t cap) {
  if (out && cap) { const size_t n = s.size() < cap - 1 ? s.size() : cap - 1; memcpy(out, s.data(), n); out[n] = 0; }
  return s.size();
}
static std::string error_json(const char* what) { return rl::Json::object().set("error", what).dump(); }

extern "C" {
rl_engine* rl_create(const char* data_dir) {
  try { return new rl_engine{rl::App(data_dir ? data_dir : "")}; } catch (...) { return nullptr; }
}
void rl_destroy(rl_engine* e) { delete e; }
size_t rl_command(rl_engine* e, const char* line, char* out, size_t cap) {
  try { return put(e->app.command(line ? line : "").dump(), out, cap); }
  catch (const std::exception& x) { return put(error_json(x.what()), out, cap); }
  catch (...) { return put(error_json("internal error"), out, cap); }
}
size_t rl_state(rl_engine* e, char* out, size_t cap) {
  try { return put(e->app.state().dump(), out, cap); }
  catch (const std::exception& x) { return put(error_json(x.what()), out, cap); }
  catch (...) { return put(error_json("internal error"), out, cap); }
}
size_t rl_frame(rl_engine* e, int w, int h, uint8_t* out, size_t cap) {
  if (w < 1 || h < 1 || w > 4096 || h > 4096) return 0;
  const size_t need = 768 + size_t(w) * size_t(h);
  if (!out || cap < need) return 0;
  try {
    std::lock_guard<std::mutex> lock(e->app.frame_mutex);
    const rl::Frame& f = e->app.frame(w, h);
    memcpy(out, f.palette, 768);
    memcpy(out + 768, f.px.data(), f.px.size());
    return need;
  } catch (...) { return 0; }
}
}
