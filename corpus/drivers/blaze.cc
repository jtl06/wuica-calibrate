/* SPDX-License-Identifier: MIT */ // Blaze (BSD-3-Clause): dense vector expressions, header-only, no BLAS (BLAZE_BLAS_MODE 0) and no threads. The arrays are
// mapped as blaze::CustomVector<T, aligned, unpadded> (IN/OUT/AUX are 64-byte aligned); each k_* function evaluates one
// expression, so the loop is Blaze's own SIMD assignment or reduction kernel (SSE2 at x86-64, AVX2 at x86-64-v3, AVX-512 at
// x86-64-v4) with its scalar remainder loop; flatten keeps Blaze's assign/reduce functions inside k_*. Sizes are multiples
// of 4 x 16 floats / 4 x 8 doubles (the AVX-512 unrolling), so the remainder loop does not run.
#include <blaze/math/CustomVector.h>
#include <blaze/math/DynamicVector.h>
#include "harness.h" // after Blaze (its K macro)
template <class T> using V = blaze::CustomVector<T, blaze::aligned, blaze::unpadded>;
typedef V<float> VF;
typedef V<double> VD;
extern "C" {
NOINLINE __attribute__((flatten)) void k_axpy_f(float *y, float *x, long n) { VF Y(y, n), X(x, n); Y += 1.5f * X; }
NOINLINE __attribute__((flatten)) void k_addscaled_d(double *c, double *a, double *b, long n) { VD C(c, n), A(a, n), B(b, n); C = A + B * 2.0; }
NOINLINE __attribute__((flatten)) float k_dot_f(float *a, float *b, long n) { VF A(a, n), B(b, n); return blaze::dot(A, B); }
NOINLINE __attribute__((flatten)) double k_sum_d(double *a, long n) { VD A(a, n); return blaze::sum(A); }
NOINLINE __attribute__((flatten)) float k_max_f(float *a, long n) { VF A(a, n); return blaze::max(A); }
NOINLINE __attribute__((flatten)) float k_norm_f(float *a, long n) { VF A(a, n); return blaze::norm(A); }
NOINLINE __attribute__((flatten)) void k_sqrt_f(float *c, float *a, long n) { VF C(c, n), A(a, n); C = blaze::sqrt(A); }
NOINLINE __attribute__((flatten)) void k_clamp_mul_f(float *c, float *a, float *b, long n) { VF C(c, n), A(a, n), B(b, n); C = blaze::clamp(A * B, -1.0f, 1.0f); }
NOINLINE __attribute__((flatten)) void k_absdiff_d(double *c, double *a, double *b, long n) { VD C(c, n), A(a, n), B(b, n); C = blaze::abs(A - B); }
}
static void pf(long) {
  float *a = (float *)AUX, *b = (float *)IN;
  for (int i = 0; i < 2048; i++) a[i] = 0.25f + (float)(i % 97) * 0.03125f, b[i] = -1.5f + (float)(i % 89) * 0.03125f;
}
static void pd(long) {
  double *a = (double *)AUX, *b = (double *)IN;
  for (int i = 0; i < 1024; i++) a[i] = 0.25 + (i % 97) * 0.03125, b[i] = -1.5 + (i % 89) * 0.03125;
}
static void r_axpy_f(long n) { k_axpy_f((float *)OUT, (float *)AUX, n); }
static void r_addscaled_d(long n) { k_addscaled_d((double *)OUT, (double *)AUX, (double *)IN, n); }
static void r_dot_f(long n) { SINK += (uint64_t)k_dot_f((float *)AUX, (float *)IN, n); }
static void r_sum_d(long n) { SINK += (uint64_t)k_sum_d((double *)AUX, n); }
static void r_max_f(long n) { SINK += (uint64_t)k_max_f((float *)AUX, n); }
static void r_norm_f(long n) { SINK += (uint64_t)k_norm_f((float *)AUX, n); }
static void r_sqrt_f(long n) { k_sqrt_f((float *)OUT, (float *)AUX, n); }
static void r_clamp_mul_f(long n) { k_clamp_mul_f((float *)OUT, (float *)AUX, (float *)IN, n); }
static void r_absdiff_d(long n) { k_absdiff_d((double *)OUT, (double *)AUX, (double *)IN, n); }
const kernel KERNELS[] = {
  K("axpy_f", "k_axpy_f", 4, 4, 1024, 2048, pf, r_axpy_f),
  K("addscaled_d", "k_addscaled_d", 16, 8, 256, 512, pd, r_addscaled_d),
  K("dot_f", "k_dot_f", 8, 0, 1024, 2048, pf, r_dot_f),
  K("sum_d", "k_sum_d", 8, 0, 512, 1024, pd, r_sum_d),
  K("max_f", "k_max_f", 4, 0, 1024, 2048, pf, r_max_f),
  K("norm_f", "k_norm_f", 4, 0, 1024, 2048, pf, r_norm_f),
  K("sqrt_f", "k_sqrt_f", 4, 4, 1024, 2048, pf, r_sqrt_f),
  K("clamp_mul_f", "k_clamp_mul_f", 8, 4, 512, 1024, pf, r_clamp_mul_f),
  K("absdiff_d", "k_absdiff_d", 16, 8, 256, 512, pd, r_absdiff_d),
};
NK(KERNELS);
