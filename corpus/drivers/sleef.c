/* SPDX-License-Identifier: MIT */ // SLEEF (BSL-1.0): vectorized elementary functions from SLEEF's generated inline headers (sleefinline_avx2.h,
// sleefinline_avx2128.h, sleefinline_purecfma_scalar.h: cmake -DSLEEF_BUILD_INLINE_HEADERS=ON, target inline_headers_util,
// output in build-inline/include), called directly (no dispatcher) in loops over float/double arrays in this driver; the
// functions are always_inline, so each loop is one k_* function. The build line adds -mavx2 -mfma to every file (the AVX2
// variants need them). Inputs are in [0.25, 3.25].
#include "harness.h"
#include <immintrin.h>
#include <math.h>
#include <string.h> // the inline headers use memcpy (fixed-size type punning, expanded inline), fma, sqrt
#include "sleefinline_avx2.h"
#include "sleefinline_avx2128.h"
#include "sleefinline_purecfma_scalar.h"
#define LOOP8(name, fn)                                                                                                       \
  NOINLINE void name(float *o, const float *a, long n) {                                                                      \
    for (long i = 0; i < n; i += 8) _mm256_store_ps(o + i, fn(_mm256_load_ps(a + i)));                                        \
  }
LOOP8(k_expf8_u10, Sleef_expf8_u10avx2)
LOOP8(k_logf8_u10, Sleef_logf8_u10avx2)
LOOP8(k_sinf8_u35, Sleef_sinf8_u35avx2)
LOOP8(k_tanhf8_u35, Sleef_tanhf8_u35avx2)
LOOP8(k_cbrtf8_u35, Sleef_cbrtf8_u35avx2)
LOOP8(k_atanf8_u10, Sleef_atanf8_u10avx2)
NOINLINE void k_expd4_u10(double *o, const double *a, long n) {
  for (long i = 0; i < n; i += 4) _mm256_store_pd(o + i, Sleef_expd4_u10avx2(_mm256_load_pd(a + i)));
}
NOINLINE void k_expf4_u10_128(float *o, const float *a, long n) {
  for (long i = 0; i < n; i += 4) _mm_store_ps(o + i, Sleef_expf4_u10avx2128(_mm_load_ps(a + i)));
}
NOINLINE void k_expf1_u10_scalar(float *o, const float *a, long n) {
  for (long i = 0; i < n; i++) o[i] = Sleef_expf1_u10purecfma(a[i]);
}
static void prep(long n) {
  (void)n;
  float *a = (float *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = 0.25f + (i % 97) * 0.03125f;
}
static void prepd(long n) {
  (void)n;
  double *a = (double *)AUX;
  for (int i = 0; i < 2048; i++) a[i] = 0.25 + (i % 97) * 0.03125;
}
#define R(f) static void r_##f(long n) { f((float *)OUT, (const float *)AUX, n); }
R(k_expf8_u10) R(k_logf8_u10) R(k_sinf8_u35) R(k_tanhf8_u35) R(k_cbrtf8_u35) R(k_atanf8_u10) R(k_expf4_u10_128)
R(k_expf1_u10_scalar)
static void r_expd(long n) { k_expd4_u10((double *)OUT, (const double *)AUX, n); }
const kernel KERNELS[] = {
  K("expf8_u10", "k_expf8_u10", 4, 4, 1024, 2048, prep, r_k_expf8_u10),
  K("logf8_u10", "k_logf8_u10", 4, 4, 1024, 2048, prep, r_k_logf8_u10),
  K("sinf8_u35", "k_sinf8_u35", 4, 4, 1024, 2048, prep, r_k_sinf8_u35),
  K("tanhf8_u35", "k_tanhf8_u35", 4, 4, 1024, 2048, prep, r_k_tanhf8_u35),
  K("cbrtf8_u35", "k_cbrtf8_u35", 4, 4, 1024, 2048, prep, r_k_cbrtf8_u35),
  K("atanf8_u10", "k_atanf8_u10", 4, 4, 1024, 2048, prep, r_k_atanf8_u10),
  K("expd4_u10", "k_expd4_u10", 8, 8, 512, 1024, prepd, r_expd),
  K("expf4_u10_128", "k_expf4_u10_128", 4, 4, 1024, 2048, prep, r_k_expf4_u10_128),
  K("expf1_u10_scalar", "k_expf1_u10_scalar", 4, 4, 1024, 2048, prep, r_k_expf1_u10_scalar),
};
NK(KERNELS);
