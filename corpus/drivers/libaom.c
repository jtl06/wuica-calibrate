/* SPDX-License-Identifier: MIT */ // libaom (BSD-2-Clause): aom_dsp C and x86 intrinsics functions (SSE2 / SSE4.1 / AVX2), each called by its specific name (no
// run-time dispatch; hand-written aom_config.h / aom_dsp_rtcd.h under cfg/libaom). Kernels are chosen to differ from libvpx's:
// sse, 16-bit sum of squares, 2-D variance, masked blends (no / horizontal subsampling, high bit depth) and satd_lp.
// Block functions are called with one long row (C) or a few rows of width n/4 (SIMD paths require h a multiple of 4).
#include "config/aom_dsp_rtcd.h"
#include "aom_ports/mem.h"
#include "harness.h"

static void prep(long n) {
  for (long i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 7 + (i >> 5));
  for (long i = 0; i < 16384; i++) AUX[i] = (unsigned char)(i * 13 + 5);
  int16_t *s = (int16_t *)(IN + 32768); // signed 16-bit coefficients
  for (long i = 0; i < 8192; i++) s[i] = (int16_t)((i * 37) % 2001 - 1000);
  uint8_t *m = AUX + 16384; // blend masks: alpha in [0, 64]
  for (long i = 0; i < 8192; i++) m[i] = (uint8_t)((i * 5) % 65);
  uint16_t *h = (uint16_t *)(IN + 16384); // 10-bit pixels
  for (long i = 0; i < 8192; i++) h[i] = (uint16_t)((i * 97) & 1023);
  (void)n;
}
#define S16 ((const int16_t *)(IN + 32768))
#define MASK (AUX + 16384)

static void c_sse(long n) { SINK += (uint64_t)aom_sse_c(IN, (int)n, AUX, (int)n, (int)n, 1); }
static void a_sse(long n) { SINK += (uint64_t)aom_sse_avx2(IN, (int)n / 2, AUX, (int)n / 2, (int)n / 2, 2); }
static void c_sumsq(long n) { SINK += aom_sum_squares_i16_c(S16, (uint32_t)n); }
static void s_sumsq(long n) { SINK += aom_sum_squares_i16_sse2(S16, (uint32_t)n); }
static void a_var2d(long n) { SINK += aom_var_2d_u8_avx2(IN, 32, 32, (int)n / 32); }
static void c_blend(long n) {
  aom_blend_a64_mask_c(OUT, (uint32_t)n, IN, (uint32_t)n, AUX, (uint32_t)n, MASK, (uint32_t)n, (int)n, 1, 0, 0);
  SINK += OUT[n - 1];
}
static void a_blend(long n) {
  uint32_t w = (uint32_t)n / 4;
  aom_blend_a64_mask_avx2(OUT, w, IN, w, AUX, w, MASK, w, (int)w, 4, 0, 0);
  SINK += OUT[n - 1];
}
static void s_blend_sx(long n) { // horizontally subsampled mask (2 mask bytes per pixel)
  uint32_t w = (uint32_t)n / 4;
  aom_blend_a64_mask_sse4_1(OUT, w, IN, w, AUX, w, MASK, 2 * w, (int)w, 4, 1, 0);
  SINK += OUT[n - 1];
}
static void h_blend(long n) { // 10-bit pixels
  uint32_t w = (uint32_t)n / 4;
  aom_highbd_blend_a64_mask_sse4_1(CONVERT_TO_BYTEPTR(OUT), w, CONVERT_TO_BYTEPTR(IN + 16384), w,
                                   CONVERT_TO_BYTEPTR(IN + 16384 + 4096), w, MASK, w, (int)w, 4, 0, 0, 10);
  SINK += OUT[2 * n - 1];
}
static void a_satd_lp(long n) { SINK += (uint32_t)aom_satd_lp_avx2(S16, (int)n); }

const kernel KERNELS[] = {
  K("c_sse", "aom_sse_c", 2, 0, 4096, 8192, prep, c_sse),
  K("a_sse", "aom_sse_avx2", 2, 0, 4096, 8192, prep, a_sse),
  K("c_sumsq", "aom_sum_squares_i16_c", 2, 0, 4096, 8192, prep, c_sumsq),
  K("s_sumsq", "", 2, 0, 4096, 8192, prep, s_sumsq),
  K("a_var2d", "aom_var_2d_u8_avx2", 1, 0, 4096, 8192, prep, a_var2d),
  K("c_blend", "aom_blend_a64_mask_c", 3, 1, 2048, 4096, prep, c_blend),
  K("a_blend", "aom_blend_a64_mask_avx2", 3, 1, 2048, 4096, prep, a_blend),
  K("s_blend_sx", "blend_a64_mask_sx_w16n_sse4_1", 4, 1, 2048, 4096, prep, s_blend_sx),
  K("h_blend", "blend_a64_mask_b10_w8n_sse4_1", 5, 2, 1024, 2048, prep, h_blend),
  K("a_satd_lp", "aom_satd_lp_avx2", 2, 0, 4096, 8192, prep, a_satd_lp),
};
NK(KERNELS);
