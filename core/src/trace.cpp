#include "trace.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include "prompt.hpp"

namespace rl {
static Ink blend(Ink a, Ink b, double t) { const float k = float(std::clamp(t, 0.0, 1.0)); return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }

// ---- the scene as triangles in boxes ----
void Tracer::build(const Body& b, const SolidScene& s) {
  const Frame3 at = s.block->place(b, s.deg, s.explode); Part p; std::vector<V3> pos, nor; for (auto& q : b.solid.p) pos.push_back(at.at(q)); for (auto& q : b.solid.n) nor.push_back(at.turn(q));
  for (auto& t : b.solid.tri) { const size_t i = size_t(t[0]), j = size_t(t[1]), k = size_t(t[2]); p.tri.push_back({pos[i], pos[j] - pos[i], pos[k] - pos[i], nor[i], nor[j], nor[k]}); }
  if (p.tri.empty()) return;
  p.chrome = chrome(b, s.finish); p.colour = material(b.mat, s, s.finish == Finish::Painted && wears_paint(b), &p.power);
  static const double mirror[] = {0.04, 0.10, 0.28, 0.16, 0.14, 0.22, 0}; p.mirror = p.chrome ? 0.82 : s.finish == Finish::Painted && wears_paint(b) ? 0.22 : mirror[int(b.mat)];
  if (s.inside && b.cut >= 0) { p.plane = b.cut; const auto& q = s.block->plane[size_t(b.cut)]; p.at = q.d + dot(q.n, b.apart) * s.explode; }
  auto mid = [](const Tri& t) { return t.a * 3 + t.u + t.v; };
  std::function<void(int, int)> split = [&](int a, int n) {
    Node o; o.lo = {1e30, 1e30, 1e30}; o.hi = {-1e30, -1e30, -1e30}; o.first = a; const size_t me = p.node.size();
    for (int i = a; i < a + n; i++) { const Tri& t = p.tri[size_t(i)]; for (const V3& q : {t.a, t.a + t.u, t.a + t.v}) { o.lo = {std::min(o.lo.x, q.x), std::min(o.lo.y, q.y), std::min(o.lo.z, q.z)}; o.hi = {std::max(o.hi.x, q.x), std::max(o.hi.y, q.y), std::max(o.hi.z, q.z)}; } }
    p.node.push_back(o); if (n <= 4) { p.node[me].n = n; return; }
    const V3 d = o.hi - o.lo; const int ax = d.x > d.y && d.x > d.z ? 0 : d.y > d.z ? 1 : 2; auto of = [&](const Tri& t) { const V3 q = mid(t); return ax == 0 ? q.x : ax == 1 ? q.y : q.z; };
    std::nth_element(p.tri.begin() + a, p.tri.begin() + a + n / 2, p.tri.begin() + a + n, [&](const Tri& x, const Tri& y) { return of(x) < of(y); });
    split(a, n / 2); p.node[me].right = int(p.node.size()); split(a + n / 2, n - n / 2);
  };
  split(0, int(p.tri.size())); part_.push_back(std::move(p));
}

// ---- rays ----
template <class F> void Tracer::walk(const Part& p, V3 o, V3 d, double far, F&& f) const {  // f(t, triangle, u, v, whether it was struck from outside) may bring `far` closer by what it returns
  const V3 inv{1 / d.x, 1 / d.y, 1 / d.z}; int stack[64], n = 0; stack[n++] = 0;
  while (n) {
    const Node& q = p.node[size_t(stack[--n])];
    const double x0 = (q.lo.x - o.x) * inv.x, x1 = (q.hi.x - o.x) * inv.x, y0 = (q.lo.y - o.y) * inv.y, y1 = (q.hi.y - o.y) * inv.y, z0 = (q.lo.z - o.z) * inv.z, z1 = (q.hi.z - o.z) * inv.z;
    const double in = std::max({std::min(x0, x1), std::min(y0, y1), std::min(z0, z1), 0.0}), out = std::min({std::max(x0, x1), std::max(y0, y1), std::max(z0, z1), far}); if (!(in <= out + 1e-9)) continue;
    if (!q.n) { stack[n++] = q.right; stack[n++] = int(&q - p.node.data()) + 1; continue; }
    for (int i = q.first; i < q.first + q.n; i++) {                       // Moeller and Trumbore 1997
      const Tri& t = p.tri[size_t(i)]; const V3 h = cross(d, t.v); const double det = dot(t.u, h); if (std::fabs(det) < 1e-12) continue;
      const V3 s = o - t.a; const double u = dot(s, h) / det; if (u < 0 || u > 1) continue;
      const V3 k = cross(s, t.u); const double v = dot(d, k) / det; if (v < 0 || u + v > 1) continue;
      const double at = dot(t.v, k) / det; if (at > 1e-6 && at < far) far = f(at, t, u, v, det > 0);
    }
  }
}
// A body opened by the cut plane: what lies beyond is gone, and where the plane runs through metal there is a cut face.
bool Tracer::cut(const Part& p, V3 o, V3 d, Hit& h) const {
  const V3 n = scene_.block->plane[size_t(p.plane)].n; const double side = dot(n, o) - p.at, rate = dot(n, d), at = std::fabs(rate) > 1e-12 ? -side / rate : -1;
  double from = 0, to = 1e30; if (side > 0) { if (at <= 0) return false; from = at; } else if (at > 0) to = at;   // the stretch of the ray where it stands
  Hit first; int inside = 0;                     // backs less fronts beyond the plane
  walk(p, o, d, 1e30, [&](double t, const Tri& tri, double u, double v, bool front) { if (side > 0 && t > from) inside += front ? -1 : 1; if (t > from && t < to && t < first.t) { first.t = t; first.tri = &tri; first.u = u; first.v = v; } return 1e30; });
  if (side > 0 && inside > 0) { first.t = from; first.cap = true; first.tri = nullptr; }
  if (first.t >= h.t || (!first.tri && !first.cap)) return false;
  first.part = &p; h = first; return true;
}
bool Tracer::nearest(V3 o, V3 d, Hit& h) const {
  for (auto& p : part_) {
    if (p.plane >= 0) { cut(p, o, d, h); continue; }
    walk(p, o, d, h.t, [&](double t, const Tri& tri, double u, double v, bool) { h.t = t; h.part = &p; h.tri = &tri; h.u = u; h.v = v; h.cap = false; return t; });
  }
  if (with_floor_ && d.y < 0) { const double t = (ground_ - o.y) / d.y; if (t > 1e-6 && t < h.t) { h = {}; h.t = t; h.floor = true; } }
  return h.part || h.floor;
}
bool Tracer::blocked(V3 o, V3 d) const {
  for (auto& p : part_) {
    if (p.plane >= 0) { Hit h; if (cut(p, o, d, h)) return true; continue; }
    bool hit = false; walk(p, o, d, 1e30, [&](double, const Tri&, double, double, bool) { hit = true; return -1.0; }); if (hit) return true;
  }
  return false;
}
Ink Tracer::look(V3 o, V3 d, int depth, float height) const {
  auto background = [&] { return depth == 0 ? blend({28 / 255.f, 42 / 255.f, 74 / 255.f}, {143 / 255.f, 163 / 255.f, 189 / 255.f}, double(height)) : sky(d.y); };
  Hit h; if (!nearest(o, d, h)) return background();
  const V3 p = o + d * h.t; V3 n; Ink c; double power = 20, mirror = 0; bool shiny = false;
  if (h.floor) {
    const double tile = size_ / 9; const bool odd = (long(std::floor(p.x / tile)) + long(std::floor(p.z / tile))) & 1; c = odd ? Ink{0.72f, 0.72f, 0.74f} : Ink{0.36f, 0.36f, 0.38f}; n = {0, 1, 0}; mirror = 0.16;
  } else if (h.cap) {                            // flat red hatching, as on the screen
    const V3 q = p - cam_.centre; const double s = dot(q, cam_.right) + dot(q, cam_.up), k = s / (7 / cam_.scale) - std::floor(s / (7 / cam_.scale)); return k < 0.3 ? Ink{0.82f, 0.13f, 0.13f} : Ink{0.94f, 0.72f, 0.66f};
  } else {
    const Tri& t = *h.tri; n = unit(t.na * (1 - h.u - h.v) + t.nb * h.u + t.nc * h.v); c = h.part->colour; power = h.part->power; mirror = h.part->mirror; shiny = h.part->chrome;
  }
  V3 flat = h.tri ? unit(cross(h.tri->u, h.tri->v)) : n; if (dot(flat, d) > 0) flat = flat * -1.0; if (dot(n, d) > 0) n = unit(n - d * (1.02 * dot(n, d)));
  const V3 start = p + flat * (1e-4 * size_); const double facing = dot(n, key_), away = dot(flat, key_);
  const bool lit = facing > 0 && away > 0 && !blocked(start, key_);
  const double diffuse = 0.13 + (lit ? 0.80 * facing : 0) + 0.13 * std::max(0.0, dot(n, fill_)); const V3 half = unit(key_ - d); const double spot = lit && !h.floor ? 0.65 * std::pow(std::max(0.0, dot(n, half)), 1.6 * power) : 0;
  const float k = float(diffuse * (shiny ? 0.25 : 1)), w = float(spot); Ink out{c.r * k + w, c.g * k + w, c.b * k + w};
  if (mirror > 0 && depth < 2) { const V3 r = unit(d - n * (2 * dot(d, n))); const Ink m = look(start, dot(r, flat) > 0 ? r : unit(r + flat * (1e-3 - dot(r, flat))), depth + 1, height); const float q = float(mirror); out = {out.r * (1 - 0.5f * q) + m.r * q, out.g * (1 - 0.5f * q) + m.g * q, out.b * (1 - 0.5f * q) + m.b * q}; }
  if (h.floor) { const double far = length(V3{p.x - cam_.centre.x, 0, p.z - cam_.centre.z}) / size_; out = blend(out, background(), (far - 0.9) / 1.6); }  // it ends in the background
  return out;
}

// ---- drawing ----
void Tracer::start(SolidScene s, const Frame& before) {
  cancel(); scene_ = std::move(s); w_ = before.w; h_ = before.h; part_.clear(); rows_ = 0; stop_ = false;
  rgb_.resize(before.px.size() * 3); for (size_t i = 0; i < before.px.size(); i++) std::copy_n(before.palette + 3 * before.px[i], 3, &rgb_[3 * i]);
  const Fit fit = fit_of(scene_); cam_ = camera_for(scene_, fit, w_, h_); size_ = fit.size; ground_ = 1e30; for (auto& p : fit.p) ground_ = std::min(ground_, p.y); ground_ -= 0.01 * size_;
  with_floor_ = cam_.eye().y > ground_; auto world = [&](V3 p) { return cam_.right * p.x + cam_.up * p.y + cam_.to_eye * p.z; }; key_ = world(kKey); fill_ = world(kFill);
  thread_ = std::thread([this] { run_in_background(); run(); });
}
void Tracer::cancel() { stop_ = true; if (thread_.joinable()) thread_.join(); rgb_.clear(); part_.clear(); near_.clear(); chosen_at_ = 0; rows_ = 0; }
void Tracer::run() {
  for (auto& b : scene_.block->body) { if (stop_) return; if (!(scene_.inside && b.away)) build(b, scene_); }
  const V3 eye = cam_.eye(); std::vector<uint8_t> line(size_t(w_) * 3);
  for (int y = 0; y < h_; y++) {
    for (int x = 0; x < w_; x++) {
      if (stop_) return;
      Ink sum{0, 0, 0};
      for (int k = 0; k < 4; k++) {              // four rays a pixel, each clipped on its own so that edges stay clean
        const double px = x + (k & 1 ? 0.75 : 0.25), py = y + (k & 2 ? 0.75 : 0.25); const V3 to = cam_.centre + cam_.right * ((px - cam_.cx) / cam_.scale) + cam_.up * ((cam_.cy - py) / cam_.scale);
        const Ink c = look(eye, unit(to - eye), 0, float(y) / float(h_ - 1)); sum.r += std::min(c.r, 1.0f); sum.g += std::min(c.g, 1.0f); sum.b += std::min(c.b, 1.0f);
      }
      const float v[3] = {sum.r / 4, sum.g / 4, sum.b / 4}; for (int j = 0; j < 3; j++) line[size_t(3 * x + j)] = uint8_t(std::lround(255 * std::clamp(v[j], 0.0f, 1.0f)));
    }
    std::copy(line.begin(), line.end(), rgb_.begin() + long(y) * w_ * 3); rows_ = y + 1;
  }
}
// 255 colours chosen for the picture by median cut (Heckbert, SIGGRAPH 1982, 297), as programs of the time did.
void Tracer::choose_colours() {
  std::vector<int> count(32768, 0); for (size_t i = 0; i < rgb_.size(); i += 3) count[size_t((rgb_[i] >> 3) << 10 | (rgb_[i + 1] >> 3) << 5 | rgb_[i + 2] >> 3)]++;
  struct Box { std::vector<int> bin; long weight = 0; int wide = 0, axis = 0; }; auto part = [](int bin, int axis) { return bin >> (10 - 5 * axis) & 31; };
  auto measure = [&](Box& b) { b.weight = 0; b.wide = -1; int lo[3] = {99, 99, 99}, hi[3] = {-1, -1, -1}; for (int k : b.bin) { b.weight += count[size_t(k)]; for (int a = 0; a < 3; a++) { lo[a] = std::min(lo[a], part(k, a)); hi[a] = std::max(hi[a], part(k, a)); } } for (int a = 0; a < 3; a++) if (hi[a] - lo[a] > b.wide) { b.wide = hi[a] - lo[a]; b.axis = a; } };
  std::vector<Box> box(1); for (int k = 0; k < 32768; k++) if (count[size_t(k)]) box[0].bin.push_back(k); measure(box[0]);
  while (box.size() < 255) {
    size_t best = 0; double most = 0; for (size_t i = 0; i < box.size(); i++) { const double v = std::pow(double(box[i].weight), 0.4) * box[i].wide; if (box[i].bin.size() > 1 && v > most) { most = v; best = i; } } if (most <= 0) break;
    Box a = std::move(box[best]), b; std::sort(a.bin.begin(), a.bin.end(), [&](int x, int y) { return part(x, a.axis) < part(y, a.axis); }); long half = 0; size_t k = 0; while (k + 1 < a.bin.size() && (k == 0 || half < a.weight / 2)) half += count[size_t(a.bin[k++])];
    b.bin.assign(a.bin.begin() + long(k), a.bin.end()); a.bin.resize(k); measure(a); measure(b); box[best] = std::move(a); box.push_back(std::move(b));
  }
  std::vector<std::array<int, 3>> c; for (auto& b : box) { double sum[3] = {0, 0, 0}; for (int k : b.bin) for (int a = 0; a < 3; a++) sum[a] += (part(k, a) * 8 + 4) * double(count[size_t(k)]); std::array<int, 3> q; for (int a = 0; a < 3; a++) q[size_t(a)] = int(std::lround(sum[a] / double(std::max(1L, b.weight)))); c.push_back(q); }
  colour_ = c; near_.resize(32768);
  for (int k = 0; k < 32768; k++) { int best = 0, least = 1 << 30; for (size_t i = 0; i < c.size(); i++) { int d = 0; for (int a = 0; a < 3; a++) { const int e = part(k, a) * 8 + 4 - c[i][size_t(a)]; d += e * e; } if (d < least) { least = d; best = int(i); } } near_[size_t(k)] = uint8_t(best); }
}
void Tracer::show(Frame& f) {
  static constexpr uint8_t bayer[8][8] = {{0, 32, 8, 40, 2, 34, 10, 42}, {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38}, {60, 28, 52, 20, 62, 30, 54, 22}, {3, 35, 11, 43, 1, 33, 9, 41}, {51, 19, 59, 27, 49, 17, 57, 25}, {15, 47, 7, 39, 13, 45, 5, 37}, {63, 31, 55, 23, 61, 29, 53, 21}};
  if (!active()) return;
  const int done = rows_.load(); if (near_.empty() || done >= chosen_at_ + 24 || (done == h_ && chosen_at_ < h_)) { choose_colours(); chosen_at_ = done; }
  for (size_t i = 0; i < colour_.size(); i++) f.color(int(i), uint32_t(colour_[i][0]) << 16 | uint32_t(colour_[i][1]) << 8 | uint32_t(colour_[i][2]));
  f.color(255, 0xffe000);
  for (int y = 0; y < f.h; y++) for (int x = 0; x < f.w; x++) {
    const uint8_t* c = &rgb_[3 * (size_t(std::min(y * h_ / f.h, h_ - 1)) * size_t(w_) + size_t(std::min(x * w_ / f.w, w_ - 1)))]; const int d = bayer[y & 7][x & 7] / 6 - 5; int q[3]; for (int k = 0; k < 3; k++) q[k] = std::clamp(int(c[k]) + d, 0, 255) >> 3;  // the same step for all three, so no tint
    f.px[size_t(y) * size_t(f.w) + size_t(x)] = near_[size_t(q[0] << 10 | q[1] << 5 | q[2])];
  }
  const int row = done * f.h / std::max(1, h_); if (row < f.h) std::fill_n(f.px.begin() + long(row) * f.w, f.w, uint8_t(255));  // the line it is at
}
bool Tracer::save_png(const std::string& path) const { return finished() && write_png(path, w_, h_, rgb_); }

// PNG with stored blocks: large, but nothing to depend on. Formats: RFC 2083, 1950 and 1951.
bool write_png(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb) {
  static const auto table = [] { std::array<uint32_t, 256> t{}; for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; } return t; }();
  std::vector<uint8_t> raw, out{0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
  auto be = [](std::vector<uint8_t>& o, uint32_t v) { for (int k = 24; k >= 0; k -= 8) o.push_back(uint8_t(v >> k)); };
  auto chunk = [&](const char* name, const std::vector<uint8_t>& d) { be(out, uint32_t(d.size())); const size_t at = out.size(); out.insert(out.end(), name, name + 4); out.insert(out.end(), d.begin(), d.end()); uint32_t c = ~0u; for (size_t i = at; i < out.size(); i++) c = table[(c ^ out[i]) & 255] ^ (c >> 8); be(out, ~c); };
  std::vector<uint8_t> head; be(head, uint32_t(w)); be(head, uint32_t(h)); for (uint8_t v : {8, 2, 0, 0, 0}) head.push_back(v); chunk("IHDR", head);
  for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgb.begin() + long(y) * w * 3, rgb.begin() + long(y + 1) * w * 3); }
  std::vector<uint8_t> z{0x78, 0x01}; uint32_t a = 1, b = 0; for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
  for (size_t i = 0; i < raw.size(); i += 65535) { const size_t n = std::min<size_t>(65535, raw.size() - i); z.push_back(i + n == raw.size()); for (unsigned v : {unsigned(n), ~unsigned(n)}) { z.push_back(uint8_t(v)); z.push_back(uint8_t(v >> 8)); } z.insert(z.end(), raw.begin() + long(i), raw.begin() + long(i + n)); }
  be(z, b << 16 | a); chunk("IDAT", z); chunk("IEND", {});
  FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return false; const bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size(); return (std::fclose(f) == 0) && ok;
}
}  // namespace rl
