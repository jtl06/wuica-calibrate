/* SPDX-License-Identifier: MIT */ // muFFT (MIT; COPYING.GPLv2 covers only bench.c/test.c, which are not built): single FFT passes and the real-FFT resolve and
// convolve loops of kernel.c (plain C, config flags) and x86/kernel.{sse,sse3,avx}.c (each compiled with upstream's CMake
// per-file flags), called directly by their mangled names (cpu.c / fft.c, the plan and CPU dispatch, are not built). One call
// is one pass over samples = n * VSIZE * radix complex values: the *_p1 passes have no twiddles; the generic passes use a fixed
// p = 16 (a middle stage: k = i & 15 cycles, scattered stores) with unit-magnitude twiddles. All out of place (IN -> OUT,
// twiddles in AUX), so values stay as prepared.
#include "harness.h"
#include <math.h>
#include "fft_internal.h"
#define P 16
static cfloat *TW; // AUX: 8 * P twiddles for the generic passes, then 2048 for the resolve loops
static void prep(long n) {
  (void)n;
  float *in = (float *)IN;
  for (int i = 0; i < 6144; i++) in[i] = 0.25f + (float)((i * 37) % 101) / 128.0f - (float)(i & 1) * 0.5f;
  TW = (cfloat *)AUX;
  for (int i = 0; i < 8 * P; i++) TW[i] = cfloat_create(cosf(0.37f * i + 0.1f), -sinf(0.37f * i + 0.1f));
  for (int i = 0; i < 2048; i++) TW[8 * P + i] = cfloat_create(cosf(0.0015f * i), -sinf(0.0015f * i));
}
#define C (const cfloat *)
// unit = one inner-loop iteration (VSIZE complex values per input stream: 4 for AVX, 2 for SSE/SSE3, 1 for C)
static void r1(long n) { mufft_radix2_p1_avx(OUT, IN, TW, 1, (unsigned)n * 8); SINK += *(uint32_t *)(OUT + 64); }
static void r2(long n) { mufft_forward_radix4_p1_sse3(OUT, IN, TW, 1, (unsigned)n * 8); SINK += *(uint32_t *)(OUT + 64); }
static void r3(long n) { mufft_inverse_radix8_p1_sse3(OUT, IN, TW, 1, (unsigned)n * 16); SINK += *(uint32_t *)(OUT + 64); }
static void r4(long n) { mufft_radix2_generic_sse(OUT, IN, TW, P, (unsigned)n * 4); SINK += *(uint32_t *)(OUT + 64); }
static void r5(long n) { mufft_radix4_generic_avx(OUT, IN, TW, P, (unsigned)n * 16); SINK += *(uint32_t *)(OUT + 64); }
static void r6(long n) { mufft_radix8_generic_sse3(OUT, IN, TW, P, (unsigned)n * 16); SINK += *(uint32_t *)(OUT + 64); }
static void r7(long n) { mufft_radix8_generic_c(OUT, IN, TW, P, (unsigned)n * 8); SINK += *(uint32_t *)(OUT + 64); }
static void r8(long n) { mufft_resolve_r2c_avx((cfloat *)OUT, C IN, TW + 8 * P, (unsigned)n * 4); SINK += *(uint32_t *)(OUT + 64); }
static void r9(long n) { mufft_resolve_c2r_sse3((cfloat *)OUT, C IN, TW + 8 * P, (unsigned)n * 2); SINK += *(uint32_t *)(OUT + 64); }
static void r10(long n) { mufft_convolve_sse(OUT, IN, IN + 8192, 0.5f, (unsigned)n * 2); SINK += *(uint32_t *)(OUT + 64); }
const kernel KERNELS[] = {
  K("radix2_p1_avx", "mufft_radix2_p1_avx", 64, 64, 64, 128, prep, r1),
  K("fwd_radix4_p1_sse3", "mufft_forward_radix4_p1_sse3", 64, 64, 64, 128, prep, r2),
  K("inv_radix8_p1_sse3", "mufft_inverse_radix8_p1_sse3", 128, 128, 32, 64, prep, r3),
  K("radix2_generic_sse", "mufft_radix2_generic_sse", 32, 32, 128, 256, prep, r4),
  K("radix4_generic_avx", "mufft_radix4_generic_avx", 128, 128, 32, 64, prep, r5),
  K("radix8_generic_sse3", "mufft_radix8_generic_sse3", 128, 128, 32, 64, prep, r6),
  K("radix8_generic_c", "mufft_radix8_generic_c", 64, 64, 64, 128, prep, r7),
  K("resolve_r2c_avx", "mufft_resolve_r2c_avx", 64, 32, 64, 128, prep, r8),
  K("resolve_c2r_sse3", "mufft_resolve_c2r_sse3", 32, 16, 128, 256, prep, r9),
  K("convolve_sse", "mufft_convolve_sse", 32, 16, 128, 256, prep, r10),
};
NK(KERNELS);
