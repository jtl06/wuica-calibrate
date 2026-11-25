/* SPDX-License-Identifier: MIT */ // Highway (Apache-2.0 or BSD-3-Clause): hwy/contrib kernels with static dispatch (HWY_HEADER_ONLY, one target per
// configuration: the best one the compiler flags allow; the build line adds -maes -mpclmul, which Highway's SSE4/AVX2/AVX3
// targets require), in loops over float arrays in this driver or called on whole arrays:
//  exp_f, log_f, tanh_f  hn::Exp / hn::Log / hn::Tanh (contrib/math) on every vector of the array
//  dot_f                 hn::Dot::Compute<kMultipleOfVector | kAtLeastOneVector> (contrib/dot)
// vqsort itself was not examined (it needs the library build and its own dispatch).
#define HWY_HEADER_ONLY
#include "harness.h"
#include "hwy/highway.h"
#include "hwy/contrib/math/math-inl.h"
#include "hwy/contrib/dot/dot-inl.h"
namespace hn = hwy::HWY_NAMESPACE;
static const hn::ScalableTag<float> df;
#define LOOPF(name, fn)                                                                                                       \
  NOINLINE void name(float *HWY_RESTRICT o, const float *HWY_RESTRICT a, long n) {                                           \
    const long N = (long)hn::Lanes(df);                                                                                       \
    for (long i = 0; i < n; i += N) hn::Store(fn(df, hn::Load(df, a + i)), df, o + i);                                       \
  }
extern "C" {
LOOPF(k_exp_f, hn::Exp)
LOOPF(k_log_f, hn::Log)
LOOPF(k_tanh_f, hn::Tanh)
NOINLINE float k_dot_f(const float *a, const float *b, long n) {
  return hn::Dot::Compute<hn::Dot::kMultipleOfVector | hn::Dot::kAtLeastOneVector>(df, a, b, (size_t)n);
}
}
static void prep(long n) {
  (void)n;
  float *a = (float *)AUX, *b = (float *)IN;
  for (int i = 0; i < 4096; i++) a[i] = 0.25f + (i % 97) * 0.03125f, b[i] = 1.0f + (i % 13) * 0.125f;
}
static void r0(long n) { k_exp_f((float *)OUT, (const float *)AUX, n); }
static void r1(long n) { k_log_f((float *)OUT, (const float *)AUX, n); }
static void r2(long n) { k_tanh_f((float *)OUT, (const float *)AUX, n); }
static void r3(long n) { SINK += (uint64_t)k_dot_f((const float *)IN, (const float *)AUX, n); }
const kernel KERNELS[] = {
  K("exp_f", "k_exp_f", 4, 4, 1024, 2048, prep, r0),
  K("log_f", "k_log_f", 4, 4, 1024, 2048, prep, r1),
  K("tanh_f", "k_tanh_f", 4, 4, 1024, 2048, prep, r2),
  K("dot_f", "k_dot_f", 4, 0, 1024, 2048, prep, r3),
};
NK(KERNELS);
