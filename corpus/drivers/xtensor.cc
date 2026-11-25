/* SPDX-License-Identifier: MIT */ // xtensor (BSD-3-Clause, with xtl): element-wise expressions over 1-D arrays adapted with xt::adapt (no ownership),
// header-only, without xsimd. Each k_* function assigns one expression with xt::noalias, so the loop is xtensor's linear
// assigner (contiguous operands of equal shape) inlined into k_* (flatten), or a reducer for k_sum_d. Inputs: float/double
// in [-2, 2) (sqrt: [0.25, 3.25)), int32 values in [-300000, 300000). Data-dependent selections are made predictable (gcc -O2
// compiles them as branches): where_f has a > b for all elements, clip_f's bounds [-3, 3] are never reached.
#include <array>
#include <xtensor/containers/xadapt.hpp>
#include <xtensor/core/xmath.hpp>
#include <xtensor/core/xoperation.hpp>
#include <xtensor/reducers/xreducer.hpp>
#include "harness.h" // after xtensor (its K macro)
template <class T> static auto ad(T *p, long n) {
  return xt::adapt(p, (size_t)n, xt::no_ownership(), std::array<size_t, 1>{(size_t)n});
}
extern "C" {
NOINLINE __attribute__((flatten)) void k_axpb_f(float *o, float *a, float *b, long n) {
  auto O = ad(o, n);
  xt::noalias(O) = 1.5f * ad(a, n) + ad(b, n);
}
NOINLINE __attribute__((flatten)) void k_absdiff_f(float *o, float *a, float *b, long n) {
  auto O = ad(o, n);
  auto A = ad(a, n), B = ad(b, n);
  xt::noalias(O) = xt::maximum(A, B) - xt::minimum(A, B);
}
NOINLINE __attribute__((flatten)) void k_where_f(float *o, float *a, float *b, long n) {
  auto O = ad(o, n);
  auto A = ad(a, n), B = ad(b, n);
  xt::noalias(O) = xt::where(A > B, A - B, 0.5f * B);
}
NOINLINE __attribute__((flatten)) void k_clip_f(float *o, float *a, long n) {
  auto O = ad(o, n);
  xt::noalias(O) = xt::clip(ad(a, n), -3.0f, 3.0f) * 127.0f;
}
NOINLINE __attribute__((flatten)) void k_abssq_d(double *o, double *a, double *b, long n) {
  auto O = ad(o, n);
  xt::noalias(O) = xt::abs(ad(a, n)) + xt::square(ad(b, n));
}
NOINLINE __attribute__((flatten)) void k_cast_i32_f(float *o, int32_t *a, long n) {
  auto O = ad(o, n);
  xt::noalias(O) = xt::cast<float>(ad(a, n)) * (1.0f / 256);
}
NOINLINE __attribute__((flatten)) void k_sqrt_f(float *o, float *a, long n) {
  auto O = ad(o, n);
  xt::noalias(O) = xt::sqrt(ad(a, n)) * 2.0f;
}
NOINLINE __attribute__((flatten)) double k_sum_d(double *a, long n) { return xt::sum(ad(a, n))(); }
NOINLINE __attribute__((flatten)) void k_poly_d(double *o, double *a, long n) {
  auto O = ad(o, n);
  auto A = ad(a, n);
  xt::noalias(O) = ((0.25 * A + 0.5) * A - 1.0) * A + 2.0;
}
}
static void pf(long) {
  float *a = (float *)AUX, *b = (float *)IN;
  for (int i = 0; i < 2048; i++) a[i] = -2.0f + 4.0f * (float)(i % 97) / 97.0f, b[i] = -2.0f + 4.0f * (float)(i % 89) / 89.0f;
}
static void pw(long) { // a > b everywhere (the comparison is a branch in some builds)
  float *a = (float *)AUX, *b = (float *)IN;
  for (int i = 0; i < 2048; i++) a[i] = 0.25f + 1.75f * (float)(i % 97) / 97.0f, b[i] = -2.0f + 2.0f * (float)(i % 89) / 89.0f;
}
static void pd(long) {
  double *a = (double *)AUX, *b = (double *)IN;
  for (int i = 0; i < 1024; i++) a[i] = -2.0 + 4.0 * (i % 97) / 97.0, b[i] = -2.0 + 4.0 * (i % 89) / 89.0;
}
static void ps(long) {
  float *a = (float *)AUX;
  for (int i = 0; i < 2048; i++) a[i] = 0.25f + (float)(i % 97) * 0.03125f;
}
static void pi(long) {
  int32_t *a = (int32_t *)AUX;
  for (int i = 0; i < 2048; i++) a[i] = (int32_t)((i * 2654435761u) % 600000u) - 300000;
}
static void r_axpb_f(long n) { k_axpb_f((float *)OUT, (float *)AUX, (float *)IN, n); }
static void r_absdiff_f(long n) { k_absdiff_f((float *)OUT, (float *)AUX, (float *)IN, n); }
static void r_where_f(long n) { k_where_f((float *)OUT, (float *)AUX, (float *)IN, n); }
static void r_clip_f(long n) { k_clip_f((float *)OUT, (float *)AUX, n); }
static void r_abssq_d(long n) { k_abssq_d((double *)OUT, (double *)AUX, (double *)IN, n); }
static void r_cast_i32_f(long n) { k_cast_i32_f((float *)OUT, (int32_t *)AUX, n); }
static void r_sqrt_f(long n) { k_sqrt_f((float *)OUT, (float *)AUX, n); }
static void r_sum_d(long n) { SINK += (uint64_t)k_sum_d((double *)AUX, n); }
static void r_poly_d(long n) { k_poly_d((double *)OUT, (double *)AUX, n); }
const kernel KERNELS[] = {
  K("axpb_f", "k_axpb_f", 8, 4, 512, 1024, pf, r_axpb_f),
  K("absdiff_f", "k_absdiff_f", 8, 4, 512, 1024, pf, r_absdiff_f),
  K("where_f", "k_where_f", 8, 4, 512, 1024, pw, r_where_f),
  K("clip_f", "k_clip_f", 4, 4, 1024, 2048, pf, r_clip_f),
  K("abssq_d", "k_abssq_d", 16, 8, 256, 512, pd, r_abssq_d),
  K("cast_i32_f", "k_cast_i32_f", 4, 4, 1024, 2048, pi, r_cast_i32_f),
  K("sqrt_f", "k_sqrt_f", 4, 4, 1024, 2048, ps, r_sqrt_f),
  K("sum_d", "k_sum_d", 8, 0, 512, 1024, pd, r_sum_d),
  K("poly_d", "k_poly_d", 8, 8, 512, 1024, pd, r_poly_d),
};
NK(KERNELS);
