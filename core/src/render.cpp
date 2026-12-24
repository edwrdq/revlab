#include "render.hpp"
#include <algorithm>
#include <cmath>
#include <thread>

namespace rl {
const V3 kKey = unit({-0.55, 0.72, 0.62}), kFill = unit({0.9, 0.05, 0.35});
namespace {
constexpr int kRamp = 24, kChrome = 40, kSky = 20;                      // palette entries
constexpr int kRampAt = 24, kChromeAt = kRampAt + 8 * kRamp;             // 0 black, 1 red, 2 pale red, 3 outline, 4.. background
static_assert(kChromeAt + kChrome <= 256);
constexpr uint8_t kBayer[8][8] = {{0, 32, 8, 40, 2, 34, 10, 42}, {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38}, {60, 28, 52, 20, 62, 30, 54, 22}, {3, 35, 11, 43, 1, 33, 9, 41}, {51, 19, 59, 27, 49, 17, 57, 25}, {15, 47, 7, 39, 13, 45, 5, 37}, {63, 31, 55, 23, 61, 29, 53, 21}};
float dither(int x, int y) { return (float(kBayer[y & 7][x & 7]) + 0.5f) / 64; }
uint32_t rgb(Ink c) { auto b = [](float v) { return uint32_t(std::lround(255 * std::clamp(v, 0.0f, 1.0f))); }; return b(c.r) << 16 | b(c.g) << 8 | b(c.b); }
Ink mix(Ink a, Ink b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
Ink hex_ink(uint32_t c) { return {float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255}; }
constexpr float kFull = 0.80f;                   // of a ramp: from here on it climbs to white
}  // namespace

Ink material(Mat m, const SolidScene& s, bool painted, double* power) {
  static const uint32_t c[] = {0x6d7276, 0xa9b0b5, 0xc3c9ce, 0xd0d3d2, 0x8c7a66, 0, 0x1a1a1a}; static const double p[] = {12, 25, 70, 45, 50, 60, 5};
  if (painted) m = Mat::Paint;
  if (power) *power = p[int(m)];
  return hex_ink(m == Mat::Paint ? s.paint : c[int(m)]);
}
bool wears_paint(const Body& b) { return b.name == "cylinder block" || b.name == "crankcase" || b.name == "rotor housing" || b.name == "side plate"; }
bool chrome(const Body& b, Finish f) { return f == Finish::Polished && b.mat != Mat::Rubber && b.mat != Mat::Paint; }
Ink sky(double up) {
  if (up < 0) { const float t = float(std::min(1.0, -up * 1.6)); return mix({0.24f, 0.20f, 0.17f}, {0.62f, 0.56f, 0.48f}, t); }
  const float t = float(up); return t < 0.18f ? mix({1, 1, 1}, {0.80f, 0.87f, 0.95f}, t / 0.18f) : mix({0.80f, 0.87f, 0.95f}, {0.10f, 0.20f, 0.42f}, (t - 0.18f) / 0.82f);
}
bool cut_away(const Block& b, const Body& w, const SolidScene& s, V3 p) {
  if (!s.inside || w.cut < 0) return false;
  const auto& q = b.plane[size_t(w.cut)]; return dot(q.n, p) > q.d + dot(q.n, w.apart) * s.explode;
}

static void look(double yaw, double pitch, Camera& k) { k.to_eye = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)}; k.right = {std::cos(yaw), 0, -std::sin(yaw)}; k.up = cross(k.to_eye, k.right); }
Fit fit_of(const SolidScene& s) {
  Fit f; V3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
  for (auto& b : s.block->body) {
    if (s.inside && b.away) continue;
    const Frame3 at = s.block->place(b, 0, s.explode);
    std::vector<V3> all; for (auto& q : b.solid.p) all.push_back(at.at(q));
    for (int k = 0; k < 60; k++) {               // its outermost points, looking 60 ways spread evenly over the sphere
      const double y = 1 - (2 * k + 1) / 60.0, r = std::sqrt(1 - y * y), a = 2.39996 * k; const V3 d{r * std::cos(a), y, r * std::sin(a)}; const V3 q = *std::max_element(all.begin(), all.end(), [&](V3 p, V3 v) { return dot(p, d) < dot(v, d); }); f.p.push_back(q); lo = {std::min(lo.x, q.x), std::min(lo.y, q.y), std::min(lo.z, q.z)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y), std::max(hi.z, q.z)};
    }
  }
  f.centre = (lo + hi) * 0.5; f.size = length(hi - lo); return f;
}
const Fit& SolidView::fit(const SolidScene& s) {
  if (fit_for_ != s.block || fit_explode_ != s.explode || fit_inside_ != s.inside) { fit_ = fit_of(s); fit_for_ = s.block; fit_explode_ = s.explode; fit_inside_ = s.inside; }
  return fit_;
}
Camera camera_for(const SolidScene& s, const Fit& fit, int w, int h) {
  Camera c; look(s.yaw * kDeg, s.pitch * kDeg, c); c.centre = fit.centre; c.back = 2.6 * fit.size;
  double k = 1e9;                                // the scale at which it fits, the same while it is turned
  for (int i = 0; i < 24; i++) {
    Camera q = c; look(i * kPi / 12, i % 2 ? 0.38 : 0.09, q); double x = 1, v = 1;
    for (const V3& at : fit.p) { const V3 d = at - c.centre; const double g = 1 / (1 - dot(d, q.to_eye) / c.back); x = std::max(x, std::fabs(dot(d, q.right)) * g); v = std::max(v, std::fabs(dot(d, q.up)) * g); }
    k = std::min({k, 0.475 * w / x, 0.465 * h / v});
  }
  c.scale = k * s.zoom; c.cx = w / 2.0; c.cy = h / 2.0; return c;
}

int SolidView::pick(int x, int y) const { if (x < 0 || y < 0 || x >= w_ || y >= h_) return -1; const int i = id_[size_t(y) * size_t(w_) + size_t(x)]; return i ? tree_[size_t(i)] : -1; }

void SolidView::draw(Frame& f, const SolidScene& s, int threads) {
  const Block& b = *s.block; const int W = f.w, H = f.h, n = int(b.body.size()); w_ = W; h_ = H;
  // ---- palette ----
  f.color(0, 0); f.color(1, 0xd02020); f.color(2, 0xf0b8a8); f.color(3, 0xffe000);
  for (int i = 0; i < kSky; i++) f.color(4 + i, rgb(mix(hex_ink(0x1c2a4a), hex_ink(0x8fa3bd), float(i) / (kSky - 1))));
  for (int m = 0; m < int(Mat::Count) + 1; m++) {
    const Ink c = m < int(Mat::Count) ? material(Mat(m), s, false, nullptr) : Ink{0.5f, 0.1f, 0.1f}, dark = {c.r * 0.22f + 0.012f, c.g * 0.22f + 0.018f, c.b * 0.22f + 0.045f}, white = {1, 1, 1};
    for (int i = 0; i < kRamp; i++) { const float v = float(i) / (kRamp - 1); f.color(kRampAt + m * kRamp + i, rgb(v < kFull ? mix(dark, c, v / kFull) : mix(c, white, (v - kFull) / (1 - kFull)))); }
  }
  for (int i = 0; i < kChrome; i++) f.color(kChromeAt + i, rgb(sky(2.0 * i / (kChrome - 1) - 1)));
  if (z_.size() != f.px.size()) { z_.resize(f.px.size()); id_.resize(f.px.size()); }
  seen_.resize(size_t(n)); tree_.assign(size_t(n) + 1, -1);
  const Camera c = camera_for(s, fit(s), W, H);
  auto lit = [&](V3 p) { return c.right * p.x + c.up * p.y + c.to_eye * p.z; };
  const V3 key = lit(kKey), fill = lit(kFill);
  std::vector<char> shown(size_t(n), 0), glossy(size_t(n), 0), section(size_t(n), 0);
  std::vector<uint8_t> ramp(size_t(n), 0);
  // ---- corners: to the screen, and lit ----
  auto corners = [&](int who) {
    for (int i = who; i < n; i += threads) {
      const Body& w = b.body[size_t(i)]; tree_[size_t(i) + 1] = w.tree; if (s.inside && w.away) { seen_[size_t(i)].clear(); continue; }
      const Frame3 at = b.place(w, s.deg, s.explode); const bool ch = chrome(w, s.finish), pt = s.finish == Finish::Painted && wears_paint(w); double power; (void)material(w.mat, s, pt, &power);
      shown[size_t(i)] = 1; glossy[size_t(i)] = ch; section[size_t(i)] = s.inside && w.cut >= 0; ramp[size_t(i)] = uint8_t(kRampAt + (pt ? int(Mat::Paint) : int(w.mat)) * kRamp);
      auto& o = seen_[size_t(i)]; o.resize(w.solid.p.size());
      for (size_t k = 0; k < o.size(); k++) {
        const V3 p = at.at(w.solid.p[k]), d = p - c.centre, m = at.turn(w.solid.n[k]); const double g = 1 / (1 - dot(d, c.to_eye) / c.back), e = c.scale * g;
        o[k].x = float(c.cx + e * dot(d, c.right)); o[k].y = float(c.cy - e * dot(d, c.up)); o[k].z = float(g);
        const V3 v = unit(c.eye() - p);
        if (ch) o[k].v = float(2 * dot(m, v) * m.y - v.y);   // height of the mirrored view: looked up pixel by pixel
        else { const V3 half = unit(key + v); const double df = std::max(0.0, dot(m, key)), sp = std::pow(std::max(0.0, dot(m, half)), power), fl = std::max(0.0, dot(m, fill)); o[k].v = float(std::min(1.0, 0.10 + kFull * 0.90 * df + 0.13 * fl + 0.42 * sp * (df > 0))); }
      }
    }
  };
  // ---- triangles, each thread its own rows ----
  auto rows = [&](int who) {
    const int ya = H * who / threads, yb = H * (who + 1) / threads;
    for (int y = ya; y < yb; y++) { uint8_t* q = &f.px[size_t(y) * size_t(W)]; const float v = float(y) / float(H - 1) * (kSky - 1); for (int x = 0; x < W; x++) q[x] = uint8_t(4 + std::min(kSky - 1, int(v + dither(x, y)))); }
    std::fill(z_.begin() + long(ya) * W, z_.begin() + long(yb) * W, 0.0f); std::fill(id_.begin() + long(ya) * W, id_.begin() + long(yb) * W, uint16_t(0));
    std::vector<int16_t> count; std::vector<int> touched;
    if (s.inside) count.assign(size_t(yb - ya) * size_t(W), 0);
    for (int i = 0; i < n; i++) {
      if (!shown[size_t(i)]) continue;
      const Body& w = b.body[size_t(i)]; const auto& o = seen_[size_t(i)]; const uint8_t base = ramp[size_t(i)]; const bool ch = glossy[size_t(i)], sec = section[size_t(i)];
      float plane_z[3] = {0, 0, 0}; double nd = 0;                        // the plane as 1 / distance over the picture: linear
      if (sec) {
        const auto& pl = b.plane[size_t(w.cut)]; const double nr = dot(pl.n, c.right), nu = dot(pl.n, c.up); nd = dot(pl.n, c.to_eye);
        const double at = pl.d + dot(pl.n, w.apart) * s.explode - dot(pl.n, c.centre);
        // d = X right + Y up + Z eye with X = (x - cx) / (scale g), Z = back (1 - 1/g), n.d = at  =>  g (nd back - at) = nd back - ((x-cx) nr - (y-cy) nu) / scale
        const double k = nd * c.back - at; if (std::fabs(k) < 1e-9) continue;
        plane_z[0] = float(-nr / c.scale / k); plane_z[1] = float(nu / c.scale / k); plane_z[2] = float((nd * c.back + (c.cx * nr - c.cy * nu) / c.scale) / k);
        touched.clear();
      }
      const float keep = nd >= 0 ? 1.0f : -1.0f;  // the side that is left lies behind the plane when it faces us
      for (const auto& t : w.solid.tri) {
        const Corner *A = &o[size_t(t[0])], *B = &o[size_t(t[1])], *C = &o[size_t(t[2])];
        const float full = (B->x - A->x) * (C->y - A->y) - (B->y - A->y) * (C->x - A->x);  // negative when it faces us, y pointing down
        if (full >= 0 && !sec) continue;
        if (full == 0) continue;
        const float top = std::min({A->y, B->y, C->y}), bot = std::max({A->y, B->y, C->y});
        const int y0 = std::max(ya, int(std::ceil(top - 0.5f))), y1 = std::min(yb - 1, int(std::ceil(bot - 0.5f)) - 1); if (y0 > y1) continue;
        const float left = std::min({A->x, B->x, C->x}), right = std::max({A->x, B->x, C->x}); if (right < 0 || left > float(W)) continue;
        const float inv = 1 / full, zx = ((B->z - A->z) * (C->y - A->y) - (C->z - A->z) * (B->y - A->y)) * inv, zy = ((C->z - A->z) * (B->x - A->x) - (B->z - A->z) * (C->x - A->x)) * inv;
        const float vx = ((B->v - A->v) * (C->y - A->y) - (C->v - A->v) * (B->y - A->y)) * inv, vy = ((C->v - A->v) * (B->x - A->x) - (B->v - A->v) * (C->x - A->x)) * inv;
        const Corner* e[3][2] = {{A, B}, {B, C}, {C, A}};
        for (int y = y0; y <= y1; y++) {
          const float yc = float(y) + 0.5f; float xl = 1e9f, xr = -1e9f;
          for (auto& q : e) { const Corner *a = q[0], *d = q[1]; if ((a->y <= yc) == (d->y <= yc)) continue; if (a->y > d->y) std::swap(a, d); const float x = a->x + (yc - a->y) * (d->x - a->x) / (d->y - a->y); xl = std::min(xl, x); xr = std::max(xr, x); }
          const int xa = std::max(0, int(std::ceil(xl - 0.5f))), xb = std::min(W - 1, int(std::ceil(xr - 0.5f)) - 1);
          float z = A->z + zx * (float(xa) + 0.5f - A->x) + zy * (yc - A->y), v = A->v + vx * (float(xa) + 0.5f - A->x) + vy * (yc - A->y);
          const size_t row = size_t(y) * size_t(W); float* zb = &z_[row]; uint8_t* px = &f.px[row]; uint16_t* id = &id_[row];
          for (int x = xa; x <= xb; x++, z += zx, v += vx) {
            if (sec) {
              const float pz = plane_z[0] * (float(x) + 0.5f) + plane_z[1] * yc + plane_z[2];
              if ((pz - z) * keep < 0) continue;             // taken away
              if (keep > 0) { int16_t& q = count[size_t(y - ya) * size_t(W) + size_t(x)]; if (q == 0) touched.push_back((y - ya) * W + x); q = int16_t(q + (full > 0 ? 1 : -1)); if (q == 0) q = 1000; }
              if (full > 0) continue;
            }
            if (z <= zb[x]) continue;
            zb[x] = z; id[x] = uint16_t(i + 1);
            if (ch) { const float q = (std::clamp(v, -1.0f, 1.0f) * 0.5f + 0.5f) * (kChrome - 1); px[x] = uint8_t(kChromeAt + std::min(kChrome - 1, int(q + dither(x, y)))); }
            else px[x] = uint8_t(base + std::min(kRamp - 1, int(std::clamp(v, 0.0f, 1.0f) * (kRamp - 1) + dither(x, y))));
          }
        }
      }
      if (sec && keep > 0) for (int k : touched) {           // where more backs than fronts lie behind the plane, it cuts through metal
        int16_t& q = count[size_t(k)]; const int sum = q > 500 ? q - 1000 : q; q = 0; if (sum <= 0) continue;
        const int x = k % W, y = ya + k / W; const float pz = plane_z[0] * (float(x) + 0.5f) + plane_z[1] * (float(y) + 0.5f) + plane_z[2]; const size_t at = size_t(y) * size_t(W) + size_t(x);
        if (pz <= z_[at]) continue;
        z_[at] = pz; id_[at] = uint16_t(i + 1); f.px[at] = (x + y) % 7 < 2 ? 1 : 2;
      }
    }
  };
  // ---- edges ----
  auto lines = [&](int who) {
    const int ya = H * who / threads, yb = H * (who + 1) / threads;
    for (int i = 0; i < n; i++) {
      if (!shown[size_t(i)]) continue;
      const auto& o = seen_[size_t(i)]; const Body& w = b.body[size_t(i)]; const bool sec = section[size_t(i)]; Frame3 at; if (sec) at = b.place(w, s.deg, s.explode);
      for (auto& e : w.solid.edge) {
        const Corner &A = o[size_t(e[0])], &B = o[size_t(e[1])]; if (std::max(A.y, B.y) < float(ya) || std::min(A.y, B.y) >= float(yb)) continue;
        if (sec && (cut_away(b, w, s, at.at(w.solid.p[size_t(e[0])]) - unit(b.plane[size_t(w.cut)].n) * 0.01) || cut_away(b, w, s, at.at(w.solid.p[size_t(e[1])]) - unit(b.plane[size_t(w.cut)].n) * 0.01))) continue;
        const float dx = B.x - A.x, dy = B.y - A.y, m = std::max(std::fabs(dx), std::fabs(dy)); if (!(m < 8000)) continue; const int k = std::max(1, int(std::ceil(m)));
        for (int j = 0; j <= k; j++) {
          const float t = float(j) / float(k); const int x = int(std::floor(A.x + dx * t)), y = int(std::floor(A.y + dy * t)); if (x < 0 || x >= W || y < ya || y >= yb) continue;
          const size_t q = size_t(y) * size_t(W) + size_t(x); if ((A.z + (B.z - A.z) * t) * 1.0012f + 0.0004f >= z_[q]) f.px[q] = 0;
        }
      }
    }
  };
  auto split = [&](auto g) { if (threads < 2) { g(0); return; } std::vector<std::thread> t; for (int k = 1; k < threads; k++) t.emplace_back(g, k); g(0); for (auto& x : t) x.join(); };
  split(corners); split(rows); if (s.edges) split(lines);
  if (s.select >= 0) for (int y = 1; y + 1 < H; y++) for (int x = 1; x + 1 < W; x++) {
    const size_t q = size_t(y) * size_t(W) + size_t(x); auto is = [&](size_t k) { return id_[k] && tree_[id_[k]] == s.select; };
    if (is(q) && (!is(q - 1) || !is(q + 1) || !is(q - size_t(W)) || !is(q + size_t(W)))) f.px[q] = 3;
  }
}
}  // namespace rl
