/* SPDX-License-Identifier: MIT */ // openlibm (MIT / BSD-2-Clause / ISC; the msun files used here: FreeBSD/Sun permissive): scalar libm functions from src/*.c,
// #included into this driver (each in its own namespace, since the files share static constant names) and inlined
// (flatten) into loops over float/double arrays (the k_* functions). The large-argument reductions (__ieee754_rem_pio2*,
// __kernel_rem_pio2) stay out of line and are not reached. Inputs are chosen so that every range branch takes the same path
// for all elements: sinf/cosf/tanf/sin/cos [0.05, 0.78] (|x| < pi/4 kernels), exp2f/exp2 [0.1, 3), log2f [1.05, 1.35) (one
// normalization path), cbrtf/cbrt [0.5, 8). The files are compiled as C++ here; openlibm's weak aliases are disabled.
#include "harness.h"
#include <float.h>
#include <stdint.h>
#include "cdefs-compat.h"
#include <openlibm_math.h>
#include "math_private.h"
#undef openlibm_weak_reference
#define openlibm_weak_reference(sym, alias)
#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923
#endif
namespace o_krem {
int __kernel_rem_pio2(double *, double *, int, int, int) __attribute__((noinline));
#include "k_rem_pio2.c"
}
namespace o_sinf {
#include "k_sinf.c"
#include "k_cosf.c"
using o_krem::__kernel_rem_pio2;
int __ieee754_rem_pio2f(float, double *) __attribute__((noinline));
#include "e_rem_pio2f.c"
#include "s_sinf.c"
}
namespace o_cosf {
#include "k_sinf.c"
#include "k_cosf.c"
using o_krem::__kernel_rem_pio2;
int __ieee754_rem_pio2f(float, double *) __attribute__((noinline));
#include "e_rem_pio2f.c"
#include "s_cosf.c"
}
namespace o_tanf {
#include "k_tanf.c"
using o_krem::__kernel_rem_pio2;
int __ieee754_rem_pio2f(float, double *) __attribute__((noinline));
#include "e_rem_pio2f.c"
#include "s_tanf.c"
}
namespace o_sin {
#include "k_sin.c"
#include "k_cos.c"
using o_krem::__kernel_rem_pio2;
int __ieee754_rem_pio2(double, double *) __attribute__((noinline));
#include "e_rem_pio2.c"
#include "s_sin.c"
}
namespace o_cos {
#include "k_sin.c"
#include "k_cos.c"
using o_krem::__kernel_rem_pio2;
int __ieee754_rem_pio2(double, double *) __attribute__((noinline));
#include "e_rem_pio2.c"
#include "s_cos.c"
}
namespace o_exp2f {
#include "s_exp2f.c"
}
namespace o_exp2 {
#include "s_exp2.c"
}
namespace o_log2f {
#include "e_log2f.c"
}
namespace o_cbrtf {
#include "s_cbrtf.c"
}
namespace o_cbrt {
#include "s_cbrt.c"
}
#define LOOPF(name, fn)                                                                                                       \
  extern "C" NOINLINE __attribute__((flatten)) void name(float *o, const float *a, long n) {                                  \
    for (long i = 0; i < n; i++) o[i] = fn(a[i]);                                                                             \
  }
#define LOOPD(name, fn)                                                                                                       \
  extern "C" NOINLINE __attribute__((flatten)) void name(double *o, const double *a, long n) {                                \
    for (long i = 0; i < n; i++) o[i] = fn(a[i]);                                                                             \
  }
LOOPF(k_sinf, o_sinf::sinf)
LOOPF(k_cosf, o_cosf::cosf)
LOOPF(k_tanf, o_tanf::tanf)
LOOPF(k_exp2f, o_exp2f::exp2f)
LOOPF(k_log2f, o_log2f::log2f)
LOOPF(k_cbrtf, o_cbrtf::cbrtf)
LOOPD(k_sin, o_sin::sin)
LOOPD(k_cos, o_cos::cos)
LOOPD(k_exp2, o_exp2::exp2)
LOOPD(k_cbrt, o_cbrt::cbrt)
// inputs: lo + (hi - lo) * (i % 97 + 0.5) / 97, in AUX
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
PF(sinf, 0.05f, 0.78f) PF(cosf, 0.05f, 0.78f) PF(tanf, 0.05f, 0.78f) PF(exp2f, 0.1f, 3.0f) PF(log2f, 1.05f, 1.35f)
PF(cbrtf, 0.5f, 8.0f) PD(sin, 0.05, 0.78) PD(cos, 0.05, 0.78) PD(exp2, 0.1, 3.0) PD(cbrt, 0.5, 8.0)
RF(sinf) RF(cosf) RF(tanf) RF(exp2f) RF(log2f) RF(cbrtf) RD(sin) RD(cos) RD(exp2) RD(cbrt)
#define KF(nm) K(#nm, "k_" #nm, 4, 4, 1024, 2048, p_##nm, r_##nm)
#define KD(nm) K(#nm, "k_" #nm, 8, 8, 512, 1024, p_##nm, r_##nm)
const kernel KERNELS[] = {KF(sinf), KF(cosf), KF(tanf), KF(exp2f), KF(log2f),
                          KF(cbrtf), KD(sin), KD(cos), KD(exp2), KD(cbrt)};
NK(KERNELS);
