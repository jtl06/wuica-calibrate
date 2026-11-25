/* SPDX-License-Identifier: MIT */ // MIPP (MIT): portable SIMD wrapper, header-only; its math functions (math/*_mathfun: exp, log, sin, cos, sincos, tan, tanh)
// and complex multiply over float arrays in loops written in this driver (the k_* functions; flatten). The register width
// follows each configuration's ISA (SSE at x86-64, AVX2 at x86-64-v3, AVX-512 at x86-64-v4). Inputs: exp [-4, 4), log
// [0.5, 8), sin/cos/sincos [-3, 3), tan [-1.2, 1.2), tanh [-3, 3).
#include "harness.h"
#include "mipp.h"
typedef mipp::Reg<float> RF;
#define LOOP(name, expr)                                                                                                      \
  extern "C" NOINLINE __attribute__((flatten)) void name(float *o, const float *a, long n) {                                  \
    for (long i = 0; i < n; i += mipp::N<float>()) {                                                                          \
      RF x = mipp::load<float>(a + i);                                                                                        \
      mipp::store<float>(o + i, expr);                                                                                        \
    }                                                                                                                         \
  }
LOOP(k_exp, mipp::exp(x))
LOOP(k_log, mipp::log(x))
LOOP(k_sin, mipp::sin(x))
LOOP(k_cos, mipp::cos(x))
LOOP(k_tan, mipp::tan(x))
LOOP(k_tanh, mipp::tanh(x))
LOOP(k_sqrt_rsqrt, mipp::sqrt(x) + mipp::rsqrt(x))
extern "C" NOINLINE __attribute__((flatten)) void k_sincos(float *o, const float *a, long n) {
  const long W = mipp::N<float>();
  for (long i = 0; i < n; i += W) {
    RF x = mipp::load<float>(a + i), s, c;
    mipp::sincos(x, s, c);
    mipp::store<float>(o + 2 * i, s), mipp::store<float>(o + 2 * i + W, c);
  }
}
// complex multiply, split layout per vector (re[W], im[W] blocks): o = a * b
extern "C" NOINLINE __attribute__((flatten)) void k_cmul(float *o, const float *a, const float *b, long n) {
  const long W = mipp::N<float>();
  for (long i = 0; i < 2 * n; i += 2 * W) {
    mipp::Regx2<float> x(mipp::load<float>(a + i), mipp::load<float>(a + i + W));
    mipp::Regx2<float> y(mipp::load<float>(b + i), mipp::load<float>(b + i + W));
    mipp::Regx2<float> z = x * y;
    mipp::store<float>(o + i, z[0]), mipp::store<float>(o + i + W, z[1]);
  }
}
extern "C" NOINLINE __attribute__((flatten)) float k_dot(const float *a, const float *b, long n) {
  RF s = 0.0f;
  for (long i = 0; i < n; i += mipp::N<float>()) s = mipp::fmadd(RF(mipp::load<float>(a + i)), RF(mipp::load<float>(b + i)), s);
  return mipp::sum(s);
}
static void fillf(float *a, int cnt, float lo, float hi) {
  for (int i = 0; i < cnt; i++) a[i] = lo + (hi - lo) * ((float)(i % 97) + 0.5f) / 97.0f;
}
#define P(nm, lo, hi) static void p_##nm(long) { fillf((float *)AUX, 4096, lo, hi); }
#define R(nm) static void r_##nm(long n) { k_##nm((float *)OUT, (const float *)AUX, n); }
P(exp, -4.0f, 4.0f) P(log, 0.5f, 8.0f) P(sin, -3.0f, 3.0f) P(cos, -3.0f, 3.0f) P(tan, -1.2f, 1.2f) P(tanh, -3.0f, 3.0f)
P(sqrt_rsqrt, 0.5f, 8.0f) P(sincos, -3.0f, 3.0f)
R(exp) R(log) R(sin) R(cos) R(tan) R(tanh) R(sqrt_rsqrt) R(sincos)
static void p_two(long) { fillf((float *)AUX, 4096, -2.0f, 2.0f), fillf((float *)IN, 4096, -1.0f, 3.0f); }
static void r_cmul(long n) { k_cmul((float *)OUT, (const float *)AUX, (const float *)IN, n); }
static void r_dot(long n) { SINK += (uint64_t)k_dot((const float *)AUX, (const float *)IN, n); }
#define KF(nm) K(#nm, "k_" #nm, 4, 4, 1024, 2048, p_##nm, r_##nm)
const kernel KERNELS[] = {KF(exp), KF(log), KF(sin), KF(cos), KF(tan), KF(tanh), KF(sqrt_rsqrt),
                          K("sincos", "k_sincos", 4, 8, 512, 1024, p_sincos, r_sincos),
                          K("cmul", "k_cmul", 16, 8, 256, 512, p_two, r_cmul), K("dot", "k_dot", 8, 0, 1024, 2048, p_two, r_dot)};
NK(KERNELS);
