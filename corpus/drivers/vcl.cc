/* SPDX-License-Identifier: MIT */ // VCL, Agner Fog's vectorclass version 2 (Apache-2.0): vector math functions (vectormath_exp.h, _trig.h) over float
// and double arrays in loops written in this driver (the k_* functions; flatten: the inline functions are inlined at -O2
// too). Vec8f/Vec4d are 256-bit vectors (two 128-bit halves below AVX, as VCL emulates them at x86-64 / SSE2); the *_f4
// kernels use 128-bit Vec4f. Inputs: exp [-4, 4), log/cbrt [0.5, 8), sin/cos [-3, 3), atan [-4, 4): all lanes in range, so
// the special-case paths (if (!horizontal_and(inrange)) ...) are not taken.
#include "harness.h"
#include "vectorclass.h"
#include "vectormath_exp.h"
#include "vectormath_trig.h"
#define LOOP(name, V, T, expr)                                                                                                \
  extern "C" NOINLINE __attribute__((flatten)) void name(T *o, const T *a, long n) {                                          \
    for (long i = 0; i < n; i += V::size()) {                                                                                 \
      V x;                                                                                                                    \
      x.load_a(a + i);                                                                                                        \
      (expr).store_a(o + i);                                                                                                  \
    }                                                                                                                         \
  }
LOOP(k_exp_f8, Vec8f, float, exp(x))
LOOP(k_log_f8, Vec8f, float, log(x))
LOOP(k_sin_f8, Vec8f, float, sin(x))
LOOP(k_atan_f8, Vec8f, float, atan(x))
LOOP(k_cbrt_f8, Vec8f, float, cbrt(x))
LOOP(k_exp_d4, Vec4d, double, exp(x))
LOOP(k_log_d4, Vec4d, double, log(x))
LOOP(k_cos_d4, Vec4d, double, cos(x))
LOOP(k_exp_f4, Vec4f, float, exp(x))
static void fillf(float lo, float hi) {
  float *a = (float *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = lo + (hi - lo) * ((float)(i % 97) + 0.5f) / 97.0f;
}
static void filld(double lo, double hi) {
  double *a = (double *)AUX;
  for (int i = 0; i < 2048; i++) a[i] = lo + (hi - lo) * ((double)(i % 97) + 0.5) / 97.0;
}
#define PF(nm, lo, hi) static void p_##nm(long) { fillf(lo, hi); }
#define PD(nm, lo, hi) static void p_##nm(long) { filld(lo, hi); }
#define RF(nm) static void r_##nm(long n) { k_##nm((float *)OUT, (const float *)AUX, n); }
#define RD(nm) static void r_##nm(long n) { k_##nm((double *)OUT, (const double *)AUX, n); }
PF(exp_f8, -4.0f, 4.0f) PF(log_f8, 0.5f, 8.0f) PF(sin_f8, -3.0f, 3.0f) PF(atan_f8, -4.0f, 4.0f)
PF(cbrt_f8, 0.5f, 8.0f) PF(exp_f4, -4.0f, 4.0f) PD(exp_d4, -4.0, 4.0) PD(log_d4, 0.5, 8.0) PD(cos_d4, -3.0, 3.0)
RF(exp_f8) RF(log_f8) RF(sin_f8) RF(atan_f8) RF(cbrt_f8) RF(exp_f4) RD(exp_d4) RD(log_d4) RD(cos_d4)
#define KF(nm) K(#nm, "k_" #nm, 4, 4, 1024, 2048, p_##nm, r_##nm)
#define KD(nm) K(#nm, "k_" #nm, 8, 8, 512, 1024, p_##nm, r_##nm)
const kernel KERNELS[] = {KF(exp_f8), KF(log_f8), KF(sin_f8), KF(atan_f8), KF(cbrt_f8), KF(exp_f4),
                          KD(exp_d4), KD(log_d4), KD(cos_d4)};
NK(KERNELS);
