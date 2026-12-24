// The rendered view: the engine as a solid piece of metal, the way workstations drew it in the 1990s. Everything on the CPU,
// into a frame of 256 colours: Gouraud shading, a z-buffer, ordered dithering. The Render button's picture is in trace.hpp.
#pragma once
#include "block.hpp"
#include "raster.hpp"

namespace rl {
enum class Finish { Cast, Polished, Painted };
struct SolidScene {
  std::shared_ptr<const Block> block;
  double deg = 0;                                // of the engine
  double yaw = 32, pitch = 22, zoom = 1;         // degrees; 1 fits the engine into the frame
  bool inside = false, edges = true;
  double explode = 0;                            // 0 to 1
  Finish finish = Finish::Cast;
  uint32_t paint = 0xa01818;
  int select = -1;                               // tree part to outline, or none
};
struct Camera {                                  // looks at `centre` from `back` away, x right, y up, z towards the viewer
  V3 centre, right, up, to_eye; double back = 1, scale = 1, cx = 0, cy = 0;  // pixels = cx + scale x / (1 - z / back)
  V3 eye() const { return centre + to_eye * back; }
};
struct Fit { V3 centre; double size = 1; std::vector<V3> p; };                // of all that can be seen
Fit fit_of(const SolidScene& s);
Camera camera_for(const SolidScene& s, const Fit& fit, int w, int h);
struct Ink { float r, g, b; };                   // 0 to 1
Ink material(Mat m, const SolidScene& s, bool painted_block, double* power);  // colour, and how tight its highlight is
bool wears_paint(const Body& b);                 // when the finish is Painted
bool chrome(const Body& b, Finish f);
Ink sky(double up);                              // the banded map that Polished reflects: up from -1 to 1
extern const V3 kKey, kFill;                     // towards the lights, as the camera sees them

class SolidView {
 public:
  void draw(Frame& f, const SolidScene& s, int threads = 2);
  int pick(int x, int y) const;                  // tree part there, or -1
 const Fit& fit(const SolidScene& s);
 private:
  Fit fit_; std::shared_ptr<const Block> fit_for_; double fit_explode_ = -1; bool fit_inside_ = false;
  struct Corner { float x, y, z, v; };           // pixels, 1 / distance, shade
  std::vector<std::vector<Corner>> seen_;
  std::vector<float> z_;
  std::vector<uint16_t> id_;
  std::vector<int> tree_;                        // of each id
  int w_ = 0, h_ = 0;
};
bool cut_away(const Block& b, const Body& body, const SolidScene& s, V3 p);  // whether the cut view has removed this place
}  // namespace rl
