/* SPDX-License-Identifier: MIT */ // dav1d (BSD-2-Clause): C motion-compensation functions of src/mc_tmpl.c, compiled for 8 bits per component (the template is
// included here so that its static functions can be called directly; hand-written config.h under cfg/dav1d, no meson, no
// NASM). Only loops whose trip count grows with the block width: blocks are one row of width n (two rows of 8-tap input
// context for the vertical filter are rows above / below). itx (fixed transform sizes) and loopfilter (per-4-pixel edge
// decisions) have no such loop.
#define BITDEPTH 8
#include "src/mc_tmpl.c"
#include "harness.h"

#define SHARP2 (DAV1D_FILTER_8TAP_SHARP | (DAV1D_FILTER_8TAP_SHARP << 2))

static void prep(long n) {
  for (long i = 0; i < 24576; i++) IN[i] = (unsigned char)(i * 7 + (i >> 5));
  for (long i = 0; i < 8192; i++) AUX[i] = (unsigned char)((i * 5) % 65); // masks: [0, 64]
  int16_t *t = (int16_t *)(IN + 32768); // intermediate (prep) values, 8 bpc: [-5132, 9212]
  for (long i = 0; i < 12288; i++) t[i] = (int16_t)((i * 997) % 14000 - 5000);
  (void)n;
}
#define T1 ((const int16_t *)(IN + 32768))
#define T2 ((const int16_t *)(IN + 32768 + 8192))

static void put_h(long n) { put_8tap_c(OUT, 0, IN + 3, 0, (int)n, 1, 5, 0, SHARP2), SINK += OUT[n - 1]; }
static void put_v(long n) { put_8tap_c(OUT, 0, IN + 3 * n, n, (int)n, 1, 0, 11, SHARP2), SINK += OUT[n - 1]; }
static void prep_h(long n) { prep_8tap_c((int16_t *)OUT, IN + 3, 0, (int)n, 1, 7, 0, SHARP2), SINK += OUT[2 * n - 1]; }
static void k_avg(long n) { avg_c(OUT, 0, T1, T2, (int)n, 1), SINK += OUT[n - 1]; }
static void k_w_avg(long n) { w_avg_c(OUT, 0, T1, T2, (int)n, 1, 11), SINK += OUT[n - 1]; }
static void k_mask(long n) { mask_c(OUT, 0, T1, T2, (int)n, 1, AUX), SINK += OUT[n - 1]; }
static void k_blend(long n) { blend_c(OUT, 0, IN, (int)n, 1, AUX), SINK += OUT[n - 1]; }
static void k_w_mask(long n) { // units of 2 pixels (one mask byte)
  w_mask_422_c(OUT, 0, T1, T2, (int)(2 * n), 1, AUX + 8192, 0), SINK += OUT[2 * n - 1] + AUX[8192 + n - 1];
}
static void k_resize(long n) { // downscale by 2 - 1/16
  resize_c(OUT, 0, IN, 0, (int)n, 1, (int)(2 * n), (2 << 14) - 1024, 0), SINK += OUT[n - 1];
}

const kernel KERNELS[] = {
  K("put_8tap_h", "put_8tap_c", 1, 1, 4096, 8192, prep, put_h),
  K("put_8tap_v", "put_8tap_c", 8, 1, 1024, 2048, prep, put_v),
  K("prep_8tap_h", "prep_8tap_c", 1, 2, 2048, 4096, prep, prep_h),
  K("avg", "avg_c", 4, 1, 2048, 4096, prep, k_avg),
  K("w_avg", "w_avg_c", 4, 1, 2048, 4096, prep, k_w_avg),
  K("mask", "mask_c", 5, 1, 2048, 4096, prep, k_mask),
  K("blend", "blend_c", 3, 1, 4096, 8192, prep, k_blend),
  K("w_mask_422", "w_mask_c", 8, 3, 1024, 2048, prep, k_w_mask),
  K("resize", "resize_c", 2, 1, 4096, 8192, prep, k_resize),
};
NK(KERNELS);
