#include "sound_check.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace rl {
static constexpr double kPi2 = 6.283185307179586;
static void fft(std::vector<std::complex<double>>& a) {
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
  std::vector<std::complex<double>> w(n / 2);
  for (size_t i = 0; i < n / 2; i++) w[i] = std::polar(1.0, -kPi2 * double(i) / double(n));
  for (size_t len = 2; len <= n; len <<= 1) for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; k++) {
    const auto u = a[i + k], v = a[i + k + len / 2] * w[k * (n / len)];
    a[i + k] = u + v; a[i + k + len / 2] = u - v;
  }
}
Spectrum spectrum(const float* x, size_t have, double rate) {
  size_t n = 1; while (n * 2 <= have) n *= 2;
  std::vector<std::complex<double>> a(n);
  for (size_t i = 0; i < n; i++) {
    const double t = kPi2 * double(i) / double(n);
    a[i] = double(x[i]) * (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t));
  }
  fft(a);
  Spectrum s{std::vector<double>(n / 2), rate / double(n)};
  for (size_t i = 0; i < n / 2; i++) s.power[i] = std::norm(a[i]);
  return s;
}
std::vector<size_t> find_jumps(const std::vector<float>& x, double limit, double* worst, double* size_dB) {
  std::vector<size_t> at;
  if (worst) *worst = 0;
  if (x.size() < 9600) return at;
  double peak = 0;
  for (float v : x) peak = std::max(peak, double(std::fabs(v)));
  std::vector<float> r(x.size(), 0.f);
  for (size_t i = 2; i + 2 < x.size(); i++) r[i] = std::fabs(x[i] - (4 * (x[i - 1] + x[i + 1]) - (x[i - 2] + x[i + 2])) / 6);
  std::vector<float> w;
  for (size_t b = 0; b < x.size(); b += 2400) {
    const size_t lo = b > 1200 ? b - 1200 : 0, hi = std::min(x.size(), b + 3600);
    w.assign(r.begin() + long(lo), r.begin() + long(hi));
    std::nth_element(w.begin(), w.begin() + long(w.size() / 2), w.end());
    const double mid = std::max(double(w[w.size() / 2]), 1e-4 * peak);
    for (size_t i = b; i < std::min(x.size(), b + 2400); i++) {
      if (r[i] < 1e-3 * peak) continue;
      if (worst) *worst = std::max(*worst, r[i] / mid);
      if (size_dB && r[i] > limit * mid) *size_dB = std::max(*size_dB, 20 * std::log10(r[i] / peak));
      if (r[i] > limit * mid && (at.empty() || i - at.back() > 48)) at.push_back(i);
    }
  }
  return at;
}
SoundCheck check_sound(const std::vector<float>& x, double rpm, double rate, double deg) {
  SoundCheck c;
  for (float v : x) { c.peak = std::max(c.peak, double(std::fabs(v))); c.rms += double(v) * v; c.clipped += std::fabs(v) >= 0.9499f; }
  c.rms = std::sqrt(c.rms / double(std::max<size_t>(x.size(), 1)));
  c.jumps = find_jumps(x, 40, &c.worst_jump, &c.jump_dB).size();
  if (rpm <= 0 || x.size() < 48000) return c;
  const double f0 = 6 * rpm / deg;
  const Spectrum s = spectrum(x.data(), x.size(), rate);
  double top = 0, mid = 0, fold = 0;
  for (size_t i = size_t(15 / s.df); i < s.power.size(); i++) {
    const double f = double(i) * s.df, k = f / f0, off = std::fabs(k - std::round(k)) * f0;
    if (off < 3 * s.df) { if (s.power[i] > top) { top = s.power[i]; c.loudest_Hz = f; } }
    else if (off > 5 * s.df && f > 0.75 * f0 && s.power[i] > mid) { mid = s.power[i]; c.between_Hz = f; }
    if (f > f0 && std::fabs(off - 0.4 * f0) < 3 * s.df) fold = std::max(fold, s.power[i]);
  }
  c.between_dB = 10 * std::log10(std::max(mid, 1e-30) / std::max(top, 1e-30));
  c.folded_dB = 10 * std::log10(std::max(fold, 1e-30) / std::max(top, 1e-30));
  // each cycle against the next, resampled in a straight line between samples
  const double n = rate / f0;
  double ab = 0, aa = 0, bb = 0;
  for (size_t i = 0; double(i) + n + 1 < double(x.size()); i++) { const double t = double(i) + n; const size_t j = size_t(t); const double b = x[j] + (t - double(j)) * (x[j + 1] - x[j]); ab += x[i] * b; aa += double(x[i]) * x[i]; bb += b * b; }
  c.same_cycle = ab / std::sqrt(std::max(aa * bb, 1e-30));
  return c;
}
std::vector<float> read_wav(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) throw std::runtime_error("cannot open " + path);
  uint8_t h[44]; std::vector<float> x; int16_t b[4096]; size_t n;
  if (fread(h, 1, 44, f) != 44 || memcmp(h, "RIFF", 4) || h[22] != 1 || h[34] != 16) { fclose(f); throw std::runtime_error(path + " is not a 16 bit mono wav"); }
  while ((n = fread(b, 2, 4096, f)) > 0) for (size_t i = 0; i < n; i++) x.push_back(float(b[i]) / 32767);
  fclose(f);
  return x;
}
double alias_speed(double rpm, double deg, double rate) { const double cycles = 6 * rpm / deg, k = std::floor(rate / cycles); return rate / (k + 0.4) * deg / 6; }
}  // namespace rl
