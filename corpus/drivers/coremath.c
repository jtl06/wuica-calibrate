/* SPDX-License-Identifier: MIT */ // CORE-MATH (MIT): correctly rounded binary32 functions (src/binary32/*/NAME.c), #included into this driver and inlined
// (flatten) into loops over float arrays (the k_* functions); the rare paths (special values, hard-to-round cases, huge
// arguments) stay out of line. Types and static helpers with the same name in several files are renamed per file (macros
// around each #include). The files set #pragma STDC FENV_ACCESS ON, which (in clang) also applies to the loops below, as it
// would to callers in the same file.
// Inputs: expf [-4, 4), logf [0.5, 8), sinf [0.5, 3) (the |x| < 0x1.2d97c8p+3 reduction), tanhf [0.25, 3), atanf [1.1, 8)
// (the |x| >= 1 path), asinf [0.1, 0.5) (|x| < 0.55 path), cospif [0.05, 0.45), cbrtf [0.5, 8), erff [0.5, 3.5) (the table
// path), rsqrtf [0.5, 8). sinf only with SSE4.1 (x86-64-v3/v4 builds). Built with -fno-math-errno, as core-math's own
// Makefiles do for the sqrt users (rsqrt, asin, ...); otherwise clang calls sqrt under FENV_ACCESS.
#include "harness.h"
#include <stdint.h>
#include <errno.h>
#include <fenv.h>
#include <x86intrin.h>
#define b32u32_u b32u32_u_expf
#define b64u64_u b64u64_u_expf
#define u64 u64_expf
#define u128 u128_expf
#define as_special as_special_expf
#define poly12 poly12_expf
#define roundeven_finite roundeven_finite_expf
#include "exp/expf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_logf
#define b64u64_u b64u64_u_logf
#define u64 u64_logf
#define u128 u128_logf
#define as_special as_special_logf
#define poly12 poly12_logf
#define roundeven_finite roundeven_finite_logf
#include "log/logf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_sinf
#define b64u64_u b64u64_u_sinf
#define u64 u64_sinf
#define u128 u128_sinf
#define as_special as_special_sinf
#define poly12 poly12_sinf
#define roundeven_finite roundeven_finite_sinf
#include "sin/sinf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_tanhf
#define b64u64_u b64u64_u_tanhf
#define u64 u64_tanhf
#define u128 u128_tanhf
#define as_special as_special_tanhf
#define poly12 poly12_tanhf
#define roundeven_finite roundeven_finite_tanhf
#include "tanh/tanhf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_atanf
#define b64u64_u b64u64_u_atanf
#define u64 u64_atanf
#define u128 u128_atanf
#define as_special as_special_atanf
#define poly12 poly12_atanf
#define roundeven_finite roundeven_finite_atanf
#include "atan/atanf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_asinf
#define b64u64_u b64u64_u_asinf
#define u64 u64_asinf
#define u128 u128_asinf
#define as_special as_special_asinf
#define poly12 poly12_asinf
#define roundeven_finite roundeven_finite_asinf
#include "asin/asinf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_cospif
#define b64u64_u b64u64_u_cospif
#define u64 u64_cospif
#define u128 u128_cospif
#define as_special as_special_cospif
#define poly12 poly12_cospif
#define roundeven_finite roundeven_finite_cospif
#include "cospi/cospif.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_cbrtf
#define b64u64_u b64u64_u_cbrtf
#define u64 u64_cbrtf
#define u128 u128_cbrtf
#define as_special as_special_cbrtf
#define poly12 poly12_cbrtf
#define roundeven_finite roundeven_finite_cbrtf
#include "cbrt/cbrtf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_erff
#define b64u64_u b64u64_u_erff
#define u64 u64_erff
#define u128 u128_erff
#define as_special as_special_erff
#define poly12 poly12_erff
#define roundeven_finite roundeven_finite_erff
#include "erf/erff.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define b32u32_u b32u32_u_rsqrtf
#define b64u64_u b64u64_u_rsqrtf
#define u64 u64_rsqrtf
#define u128 u128_rsqrtf
#define as_special as_special_rsqrtf
#define poly12 poly12_rsqrtf
#define roundeven_finite roundeven_finite_rsqrtf
#include "rsqrt/rsqrtf.c"
#undef b32u32_u
#undef b64u64_u
#undef u64
#undef u128
#undef as_special
#undef poly12
#undef roundeven_finite
#define LOOP(nm)                                                                                                              \
  NOINLINE __attribute__((flatten)) void k_##nm(float *o, const float *a, long n) {                                           \
    for (long i = 0; i < n; i++) o[i] = cr_##nm(a[i]);                                                                        \
  }
LOOP(expf) LOOP(logf) LOOP(tanhf) LOOP(atanf) LOOP(asinf) LOOP(cospif) LOOP(cbrtf) LOOP(erff) LOOP(rsqrtf)
#ifdef __SSE4_1__ // sinf rounds with __builtin_roundeven: a libm call without SSE4.1
LOOP(sinf)
#endif
// inputs: lo + (hi - lo) * (i % 97 + off) / 97 in AUX; the offset is chosen per function so that no element takes a
// hard-to-round path (a mispredicted branch once per period otherwise)
static void fill(float lo, float hi, float off) {
  float *a = (float *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = lo + (hi - lo) * ((float)(i % 97) + off) / 97.0f;
}
#define P(nm, lo, hi, off) static void p_##nm(long n) { (void)n; fill(lo, hi, off); }
#define R(nm) static void r_##nm(long n) { k_##nm((float *)OUT, (const float *)AUX, n); }
P(expf, -4.0f, 4.0f, 0.25f) P(logf, 0.5f, 8.0f, 0.375f) P(sinf, 0.5f, 3.0f, 0.5f) P(tanhf, 0.25f, 3.0f, 0.5f)
P(atanf, 1.1f, 8.0f, 0.5f) P(asinf, 0.1f, 0.5f, 0.125f) P(cospif, 0.05f, 0.45f, 0.25f) P(cbrtf, 0.5f, 8.0f, 0.375f)
P(erff, 0.5f, 3.5f, 0.5f) P(rsqrtf, 0.5f, 8.0f, 0.5f)
R(expf) R(logf) R(tanhf) R(atanf) R(asinf) R(cospif) R(cbrtf) R(erff) R(rsqrtf)
#ifdef __SSE4_1__
R(sinf)
#endif
#define KF(nm) K(#nm, "k_" #nm, 4, 4, 1024, 2048, p_##nm, r_##nm)
const kernel KERNELS[] = {KF(expf), KF(logf), KF(tanhf), KF(atanf), KF(asinf), KF(cospif), KF(cbrtf), KF(erff), KF(rsqrtf),
#ifdef __SSE4_1__
                          KF(sinf),
#endif
};
NK(KERNELS);
