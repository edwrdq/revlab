#include "raster.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace rl {
void Frame::polygon(const P2* p, int n, uint8_t c) {
  float y0 = p[0].y, y1 = p[0].y;
  for (int i = 1; i < n; i++) { y0 = std::min(y0, p[i].y); y1 = std::max(y1, p[i].y); }
  if (!(y1 >= 0) || !(y0 < float(h))) return;  // also rejects NaN
  const int ya = std::max(0, int(std::ceil(y0 - 0.5f))), yb = std::min(h - 1, int(std::ceil(y1 - 0.5f)) - 1);
  for (int y = ya; y <= yb; y++) {
    const float yc = float(y) + 0.5f;
    float xl = 1e9f, xr = -1e9f;
    for (int i = 0; i < n; i++) {
      const P2 &a = p[i], &b = p[(i + 1) % n];
      if ((a.y <= yc) == (b.y <= yc)) continue;
      const float x = a.x + (yc - a.y) * (b.x - a.x) / (b.y - a.y);
      xl = std::min(xl, x); xr = std::max(xr, x);
    }
    if (!(xr > 0) || !(xl < float(w))) continue;
    const int xa = std::max(0, int(std::ceil(xl - 0.5f))), xb = std::min(w - 1, int(std::ceil(xr - 0.5f)) - 1);
    if (xb >= xa) memset(&px[size_t(y) * size_t(w) + size_t(xa)], c, size_t(xb - xa + 1));
  }
}
void Frame::line(P2 a, P2 b, uint8_t c) {
  const float dx = b.x - a.x, dy = b.y - a.y, m = std::max(std::fabs(dx), std::fabs(dy));
  if (!(m < 20000)) return;
  const int n = std::max(1, int(std::ceil(m)));
  for (int i = 0; i <= n; i++) {
    const int x = int(std::floor(a.x + dx * float(i) / float(n))), y = int(std::floor(a.y + dy * float(i) / float(n)));
    if (x >= 0 && x < w && y >= 0 && y < h) px[size_t(y) * size_t(w) + size_t(x)] = c;
  }
}
}  // namespace rl
