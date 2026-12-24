// Measures faults in recorded sound: gaps, clipping, jumps and aliasing. Used by revlab-tool and by the tests.
#pragma once
#include <string>
#include <vector>

namespace rl {
struct Spectrum { std::vector<double> power; double df = 0; };
Spectrum spectrum(const float* x, size_t n, double rate);  // 4-term Blackman-Harris window, side lobes below -92 dB

struct SoundCheck {
  double peak = 0, rms = 0;
  size_t clipped = 0;        // samples at or above 0.9499, the limiter's ceiling
  size_t jumps = 0;          // see find_jumps
  double worst_jump = 0;     // times the usual misfit
  double jump_dB = -200;     // size of the largest one against the peak of the sound
  // Only for a steady speed with cycles that repeat: the strongest line that is not a multiple of the cycle frequency,
  // against the strongest harmonic. A harmonic above half the sample rate folds back to a place between the others.
  double between_dB = 0, between_Hz = 0, loudest_Hz = 0;
  double folded_dB = 0;      // the same, only 0.4 of the way between harmonics, where folded ones fall at an alias_speed()
  double same_cycle = 0;     // correlation of each cycle with the next, 1: identical
};
// A jump is a sample that the ones around it don't lead to: the difference from the cubic through its four neighbours,
// more than `limit` times the median of that difference over the 100 ms around it, and above -60 dB of the peak.
std::vector<size_t> find_jumps(const std::vector<float>& x, double limit, double* worst, double* size_dB = nullptr);
SoundCheck check_sound(const std::vector<float>& x, double rpm, double rate = 48000, double degrees_per_cycle = 720);  // rpm 0: not steady
std::vector<float> read_wav(const std::string& path);  // 16 bit mono, as write_wav makes
// The speed nearest to rpm at which folded harmonics fall 0.4 of the way between the true ones. Not half way: an engine
// whose cycles alternate has honest lines there.
double alias_speed(double rpm, double degrees_per_cycle = 720, double rate = 48000);
}  // namespace rl
