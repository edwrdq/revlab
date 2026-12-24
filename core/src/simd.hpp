// Four doubles at once, with the vector types of GCC and Clang.
#pragma once
#include <cmath>
#ifdef __AVX2__
#include <immintrin.h>
#endif

namespace rl {
typedef double D4 __attribute__((vector_size(32)));
typedef long long M4 __attribute__((vector_size(32)));
inline D4 broadcast(double x) { return D4{x, x, x, x}; }
inline D4 sel(M4 m, D4 a, D4 b) { return m ? a : b; }
inline bool any(M4 m) {
#ifdef __AVX2__
  return _mm256_movemask_pd(__m256d(m)) != 0;
#else
  return m[0] || m[1] || m[2] || m[3];
#endif
}
inline D4 vsqrt(D4 x) {
#ifdef __AVX2__
  return D4(_mm256_sqrt_pd(__m256d(x)));
#else
  return D4{std::sqrt(x[0]), std::sqrt(x[1]), std::sqrt(x[2]), std::sqrt(x[3])};
#endif
}
inline D4 vabs(D4 x) { return x < 0.0 ? -x : x; }
inline D4 vmax(D4 a, D4 b) { return a > b ? a : b; }
inline D4 vmin(D4 a, D4 b) { return a < b ? a : b; }
inline D4 vmax(D4 a, double b) { return vmax(a, broadcast(b)); }
inline D4 vmin(D4 a, double b) { return vmin(a, broadcast(b)); }
// the same names for one number, so that a formula can be written once
inline double vsqrt(double x) { return std::sqrt(x); }
inline double vmax(double a, double b) { return a > b ? a : b; }
inline double vmin(double a, double b) { return a < b ? a : b; }
}  // namespace rl
