// The test sounds. Used by revlab-tool wav and by the tests, so both hear the same thing.
#pragma once
#include <string>
#include <vector>
#include "live.hpp"

namespace rl {
struct Scene { std::vector<float> sound; std::vector<double> rpm; };  // rpm once per 480 samples
// idle: 8 s. rev: three blips from idle. limiter: 4 s of open throttle with no load. pull: full load from 1500 rpm to the limit in 10 s.
// slow: up and down again over 10 s with no load. lift: from full load at the redline to a shut throttle.
Scene play_scene(Live& e, const std::string& name);  // throws std::runtime_error for an unknown name
void write_wav(const std::string& path, const std::vector<float>& x);  // 48 kHz, 16 bit, mono
}  // namespace rl
