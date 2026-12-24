// Software rasteriser: flat indexed quads and lines into an 8-bit frame.
#pragma once
#include <cstdint>
#include <vector>

namespace rl {
struct P2 { float x, y; };
struct Frame {
  int w = 0, h = 0;
  uint8_t palette[768] = {};
  std::vector<uint8_t> px;
  void resize(int W, int H) { w = W; h = H; px.assign(size_t(W) * size_t(H), 0); }
  void clear(uint8_t c) { px.assign(px.size(), c); }
  void color(int i, uint32_t rgb) { palette[3 * i] = uint8_t(rgb >> 16); palette[3 * i + 1] = uint8_t(rgb >> 8); palette[3 * i + 2] = uint8_t(rgb); }
  void polygon(const P2* p, int n, uint8_t c);  // convex, any winding, pixel centres, clipped
  void line(P2 a, P2 b, uint8_t c);
  void quad(P2 a, P2 b, P2 c, P2 d, uint8_t fill, int edge = -1) {
    const P2 p[4] = {a, b, c, d};
    polygon(p, 4, fill);
    if (edge >= 0) { line(a, b, uint8_t(edge)); line(b, c, uint8_t(edge)); line(c, d, uint8_t(edge)); line(d, a, uint8_t(edge)); }
  }
};
}  // namespace rl
