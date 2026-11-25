/* SPDX-License-Identifier: MIT */ // pffft (marton78/pffft, FFTPACK/UCAR BSD-style license), float SIMD build (SSE, 4 lanes; with FMA where the config has it):
// single FFTPACK passes of pffft_priv_impl.h (static, so pffft.c is included) called with l1 = 1, ido ~ 2n (the twiddle
// loop) or ido = 2, l1 = n (the twiddle-free loop), the real/complex finalize and preprocess steps with Ncvec ~ 4n, and
// pffft_zconvolve_accumulate with a setup whose Ncvec is set to n per call. All out of place (IN/AUX -> OUT) except the
// accumulate (grows linearly, stays finite).
#include "harness.h"
#include <pffft.c> // angle brackets: not this driver (same name)
#define FLAT __attribute__((noinline, used, flatten))
static SETUP_STRUCT zs;
static const float *W; // twiddles (AUX)
FLAT void k_passf2(int n) { passf2_ps(2, n, (const v4sf *)IN, (v4sf *)OUT, W, -1.0f); }
FLAT void k_passf2_tw(int n) { passf2_ps(2 * n, 1, (const v4sf *)IN, (v4sf *)OUT, W, -1.0f); }
FLAT void k_passf4_tw(int n) { passf4_ps(2 * n, 1, (const v4sf *)IN, (v4sf *)OUT, W, W + 256, W + 512, 1.0f); }
FLAT void k_radf2_tw(int n) { radf2_ps(2 * n + 2, 1, (const v4sf *)IN, (v4sf *)OUT, W); }
FLAT void k_radb4_tw(int n) { radb4_ps(2 * n + 2, 1, (const v4sf *)IN, (v4sf *)OUT, W, W + 256, W + 512); }
FLAT void k_real_fin(int n) { FUNC_REAL_FINALIZE(4 * n, (const v4sf *)IN, (v4sf *)OUT, (const v4sf *)W); }
FLAT void k_real_pre(int n) { FUNC_REAL_PREPROCESS(4 * n, (const v4sf *)IN, (v4sf *)OUT, (const v4sf *)W); }
FLAT void k_cplx_fin(int n) { FUNC_CPLX_FINALIZE(4 * n, (const v4sf *)IN, (v4sf *)OUT, (const v4sf *)W); }
FLAT void k_zconv_acc(int n) {
  zs.Ncvec = n;
  FUNC_ZCONVOLVE_ACCUMULATE(&zs, (const float *)IN, (const float *)(IN + 8192), (float *)OUT, 0.001f);
}
static void prep(long n) {
  (void)n;
  float *in = (float *)IN, *out = (float *)OUT, *aux = (float *)AUX;
  for (int i = 0; i < 4096; i++) in[i] = 0.25f + (float)((i * 37) % 101) / 128.0f, out[i] = 0.5f;
  for (int i = 0; i < 2048; i++) aux[i] = cosf(0.001f * i + (float)(i & 1) * 1.5707963f);
  W = aux;
  zs.N = 0, zs.transform = PFFFT_COMPLEX;
}
#define R(f, k) static void f(long n) { k((int)n); SINK += *(uint32_t *)(OUT + 64); }
R(r1, k_passf2) R(r2, k_passf2_tw) R(r3, k_passf4_tw) R(r4, k_radf2_tw) R(r5, k_radb4_tw) R(r6, k_real_fin) R(r7, k_real_pre)
R(r8, k_cplx_fin) R(r9, k_zconv_acc)
// units: one inner-loop iteration; bytes of 16-byte vectors read / written per iteration
const kernel KERNELS[] = {
  K("passf2", "passf2_ps", 64, 64, 64, 128, prep, r1),          K("passf2_tw", "passf2_ps", 64, 64, 64, 128, prep, r2),
  K("passf4_tw", "passf4_ps", 128, 128, 32, 64, prep, r3),      K("radf2_tw", "radf2_ps", 64, 64, 64, 128, prep, r4),
  K("radb4_tw", "radb4_ps", 128, 128, 32, 64, prep, r5),        K("real_finalize", "pffft_real_finalize", 128, 128, 32, 64, prep, r6),
  K("real_preprocess", "pffft_real_preprocess", 128, 128, 32, 64, prep, r7),
  K("cplx_finalize", "pffft_cplx_finalize", 128, 128, 32, 64, prep, r8),
  K("zconvolve_accumulate", "pffft_zconvolve_accumulate", 64, 32, 96, 192, prep, r9),
};
NK(KERNELS);
