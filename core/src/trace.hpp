// The still that the Render button draws: a small ray tracer after Whitted (Comm. ACM 23, 1980, 343). One light with hard
// shadows, up to two mirror bounces, a checkerboard floor. It fills in line by line from the top on a thread of its own.
#pragma once
#include <atomic>
#include <string>
#include <thread>
#include "render.hpp"

namespace rl {
class Tracer {
 public:
  ~Tracer() { cancel(); }
  void start(SolidScene s, const Frame& before);  // the size of `before`, which stays visible where no line is drawn yet
  void cancel();                                 // stops it, forgets the picture, and waits for the thread
  bool active() const { return !rgb_.empty(); }  // being drawn, or finished
  bool finished() const { return active() && rows_.load() == h_; }
  double share() const { return h_ ? double(rows_.load()) / h_ : 0; }
  void show(Frame& f);                           // in 255 colours that suit it, dithered
  bool save_png(const std::string& path) const;  // in full colour. Only a finished picture
  const std::vector<uint8_t>& pixels() const { return rgb_; }
  int width() const { return w_; }
  int height() const { return h_; }
 private:
  struct Node { V3 lo, hi; int first = 0, n = 0, right = 0; };  // a leaf has n triangles, else its left child follows it
  struct Tri { V3 a, u, v; V3 na, nb, nc; };
  struct Part { std::vector<Tri> tri; std::vector<Node> node; Ink colour; double power = 0, mirror = 0; bool chrome = false; int plane = -1; double at = 0; };
  struct Hit { double t = 1e30; const Part* part = nullptr; const Tri* tri = nullptr; double u = 0, v = 0; bool cap = false, floor = false; };
  void build(const Body& b, const SolidScene& s);
  bool nearest(V3 o, V3 d, Hit& h) const;
  bool blocked(V3 o, V3 d) const;
  template <class F> void walk(const Part& p, V3 o, V3 d, double far, F&& f) const;
  bool cut(const Part& p, V3 o, V3 d, Hit& h) const;
  Ink look(V3 o, V3 d, int depth, float height) const;
  void run();
  void choose_colours();
  std::vector<std::array<int, 3>> colour_; std::vector<uint8_t> near_; int chosen_at_ = 0;  // of show(): the nearest of them for every colour of 15 bits
  SolidScene scene_; Camera cam_; std::vector<Part> part_; V3 key_, fill_; double ground_ = 0, size_ = 1; bool with_floor_ = true;
  int w_ = 0, h_ = 0; std::vector<uint8_t> rgb_; std::atomic<int> rows_{0}; std::atomic<bool> stop_{false}; std::thread thread_;
};
bool write_png(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb);
}  // namespace rl
