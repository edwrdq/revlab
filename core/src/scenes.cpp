#include "scenes.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace rl {
Scene play_scene(Live& e, const std::string& name) {
  Scene s;
  auto run = [&](double seconds) {
    for (int k = 0; k < int(std::lround(seconds * 100)); k++) {
      const size_t at = s.sound.size();
      s.sound.resize(at + 480);
      e.generate(s.sound.data() + at, 480);
      s.rpm.push_back(e.rpm.load());
    }
  };
  if (name == "idle") run(8);
  else if (name == "rev") { run(2); for (double t : {0.25, 0.35, 0.6}) { e.throttle = 1; run(t); e.throttle = 0; run(2.5); } }
  else if (name == "limiter") { run(1.5); e.throttle = 1; run(4); e.throttle = 0; run(2.5); }
  else if (name == "pull") {
    e.throttle = 1; e.hold_rpm = 1500; e.pull_rpm_s = (e.engine().spec().limit_rpm - 1500) / 10; run(10);
    e.hold_rpm = 0; e.pull_rpm_s = 0; e.throttle = 0; run(2.5);
  } else if (name == "slow") {  // no load: the throttle opens a little further every second, then shuts slowly
    run(1.5); for (int i = 0; i <= 100; i++) { e.throttle = 0.12 * i / 100; run(0.07); } for (int i = 100; i >= 0; i--) { e.throttle = 0.12 * i / 100; run(0.03); } run(2);
  } else if (name == "lift") {  // 3 s of full load at the redline, then the foot comes off
    e.throttle = 1; e.hold_rpm = e.engine().spec().redline_rpm; run(3); e.hold_rpm = 0; e.throttle = 0; run(4);
  } else throw std::runtime_error("no scene called " + name + ": idle, rev, slow, limiter, pull or lift");
  return s;
}

void write_wav(const std::string& path, const std::vector<float>& x) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) throw std::runtime_error("cannot write " + path);
  auto u32 = [&](uint32_t v) { const uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; fwrite(b, 1, 4, f); };
  auto u16 = [&](uint32_t v) { const uint8_t b[2] = {uint8_t(v), uint8_t(v >> 8)}; fwrite(b, 1, 2, f); };
  const uint32_t bytes = uint32_t(x.size() * 2);
  fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(1); u32(48000); u32(96000); u16(2); u16(16);
  fwrite("data", 1, 4, f); u32(bytes);
  for (float v : x) u16(uint32_t(uint16_t(int16_t(std::lround(std::fmin(std::fmax(v, -1.f), 1.f) * 32767)))));
  fclose(f);
}
}  // namespace rl
