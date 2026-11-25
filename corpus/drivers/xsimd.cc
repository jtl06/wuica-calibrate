/* SPDX-License-Identifier: MIT */ // xsimd (BSD-3-Clause): C++ SIMD wrappers, header-only; loops over float/double arrays written with xsimd::batch in this
// driver (the k_* functions). B = batch<T> of the default architecture of each configuration (SSE2 at x86-64, AVX2+FMA at
// x86-64-v3, AVX-512 at x86-64-v4); the *_sse2 kernels use batch<float, sse2> in every configuration. Inputs of the math
// functions are in [0.75, 3.75]. flatten: helpers inlined at -O2 too.
#include "harness.h"
#include <xsimd/xsimd.hpp>
typedef xsimd::batch<float> BF;
typedef xsimd::batch<double> BD;
typedef xsimd::batch<int32_t> BI;
typedef xsimd::batch<float, xsimd::sse2> SF;
#define LOOP1(name, B, T, expr)                                                                                               \
  NOINLINE __attribute__((flatten)) void name(T *o, const T *a, long n) {                                                                              \
    for (long i = 0; i < n; i += B::size) {                                                                                   \
      B x = B::load_aligned(a + i);                                                                                           \
      (expr).store_aligned(o + i);                                                                                            \
    }                                                                                                                         \
  }
extern "C" {
NOINLINE __attribute__((flatten)) void k_axpy_f(float *y, const float *x, long n) {
  BF a(1.5f);
  for (long i = 0; i < n; i += BF::size) xsimd::fma(a, BF::load_aligned(x + i), BF::load_aligned(y + i)).store_aligned(y + i);
}
LOOP1(k_exp_f, BF, float, xsimd::exp(x))
LOOP1(k_log_f, BF, float, xsimd::log(x))
LOOP1(k_exp_d, BD, double, xsimd::exp(x))
LOOP1(k_exp_sse2, SF, float, xsimd::exp(x))
NOINLINE __attribute__((flatten)) float k_sum_f(const float *a, long n) {
  BF s(0.0f);
  for (long i = 0; i < n; i += BF::size) s += BF::load_aligned(a + i);
  return xsimd::reduce_add(s);
}
NOINLINE __attribute__((flatten)) float k_minmax_f(const float *a, long n) {
  BF lo(1e30f), hi(-1e30f);
  for (long i = 0; i < n; i += BF::size) {
    BF x = BF::load_aligned(a + i);
    lo = xsimd::min(lo, x), hi = xsimd::max(hi, x);
  }
  return xsimd::reduce_max(hi) - xsimd::reduce_min(lo);
}
NOINLINE __attribute__((flatten)) void k_cvt_i32_f(float *o, const int32_t *a, long n) {
  BF k(1.0f / 256);
  for (long i = 0; i < n; i += BI::size) (xsimd::batch_cast<float>(BI::load_aligned(a + i)) * k).store_aligned(o + i);
}
}
static void prep(long n) {
  (void)n;
  float *a = (float *)AUX, *b = (float *)IN;
  for (int i = 0; i < 4096; i++) a[i] = 0.75f + (i % 97) * 0.03125f, b[i] = 1.0f + (i % 13) * 0.125f;
}
static void prepd(long n) {
  (void)n;
  double *a = (double *)AUX;
  for (int i = 0; i < 2048; i++) a[i] = 0.75 + (i % 97) * 0.03125;
}
static void prepi(long n) {
  (void)n;
  int32_t *a = (int32_t *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = (int32_t)((i * 2654435761u) >> 12) - 300000;
}
static void r0(long n) { k_axpy_f((float *)OUT, (const float *)IN, n); }
static void r1(long n) { k_exp_f((float *)OUT, (const float *)AUX, n); }
static void r2(long n) { k_log_f((float *)OUT, (const float *)AUX, n); }
static void r5(long n) { k_exp_d((double *)OUT, (const double *)AUX, n); }
static void r7(long n) { k_exp_sse2((float *)OUT, (const float *)AUX, n); }
static void r8(long n) { SINK += (uint64_t)k_sum_f((const float *)AUX, n); }
static void r9(long n) { SINK += (uint64_t)k_minmax_f((const float *)AUX, n); }
static void r10(long n) { k_cvt_i32_f((float *)OUT, (const int32_t *)AUX, n); }
const kernel KERNELS[] = {
  K("axpy_f", "k_axpy_f", 4, 4, 1024, 2048, prep, r0),
  K("exp_f", "k_exp_f", 4, 4, 1024, 2048, prep, r1),
  K("log_f", "k_log_f", 4, 4, 1024, 2048, prep, r2),
  K("exp_d", "k_exp_d", 8, 8, 512, 1024, prepd, r5),
  K("exp_sse2", "k_exp_sse2", 4, 4, 1024, 2048, prep, r7),
  K("sum_f", "k_sum_f", 4, 0, 1024, 2048, prep, r8),
  K("minmax_f", "k_minmax_f", 4, 0, 1024, 2048, prep, r9),
  K("cvt_i32_f", "k_cvt_i32_f", 4, 4, 1024, 2048, prepi, r10),
};
NK(KERNELS);
