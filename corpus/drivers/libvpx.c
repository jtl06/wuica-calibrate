/* SPDX-License-Identifier: MIT */ // libvpx (BSD-3-Clause): vpx_dsp row/block functions with a controllable width (C: sad.c / variance.c / subtract.c / avg.c
// are included here, so that the static sad() and variance() helpers can be called with width n and height 1) and x86
// intrinsics files (SSE2 / AVX2, called by their specific names: no run-time dispatch). The AVX2 8-tap horizontal convolution is
// called with w = 16 and h = n rows (one call to the 16-wide block filter, a loop over rows). The NASM-only functions that the
// AVX2 convolution file references for other widths / tap counts are stubbed (never reached).
#include "vpx_dsp/variance.c"
#include "vpx_dsp/sad.c"
#include "vpx_dsp/subtract.c"
#include "vpx_dsp/avg.c"
#include "harness.h"

// stubs for the NASM (and SSSE3-intrinsics) block filters referenced by vpx_subpixel_8t_intrin_avx2.c for other widths / taps
#define STUB(nm)                                                                                                             \
  void nm(const uint8_t *s, ptrdiff_t sp, uint8_t *o, ptrdiff_t op, uint32_t h, const int16_t *f) {                         \
    (void)s, (void)sp, (void)o, (void)op, (void)h, (void)f;                                                                  \
    __builtin_trap();                                                                                                        \
  }
STUB(vpx_filter_block1d16_h2_avg_ssse3)
STUB(vpx_filter_block1d16_h2_ssse3)
STUB(vpx_filter_block1d16_v2_avg_ssse3)
STUB(vpx_filter_block1d16_v2_ssse3)
STUB(vpx_filter_block1d4_h2_avg_ssse3)
STUB(vpx_filter_block1d4_h2_ssse3)
STUB(vpx_filter_block1d4_h8_avg_ssse3)
STUB(vpx_filter_block1d4_v2_avg_ssse3)
STUB(vpx_filter_block1d4_v2_ssse3)
STUB(vpx_filter_block1d4_v8_avg_ssse3)
STUB(vpx_filter_block1d8_h2_avg_ssse3)
STUB(vpx_filter_block1d8_h2_ssse3)
STUB(vpx_filter_block1d8_h8_avg_ssse3)
STUB(vpx_filter_block1d8_v2_avg_ssse3)
STUB(vpx_filter_block1d8_v2_ssse3)
STUB(vpx_filter_block1d8_v8_avg_ssse3)
STUB(vpx_filter_block1d8_v8_intrin_ssse3)

static void prep(long n) {
  int16_t *c = (int16_t *)AUX; // signed coefficients for satd
  for (long i = 0; i < n + 64 && i < 16384; i++) c[i] = (int16_t)((i * 37) % 2001 - 1000);
}
static void c_subtract(long n) { vpx_subtract_block_c(1, (int)n, (int16_t *)OUT, 0, IN, 0, AUX, 0), SINK += OUT[n]; }
static void c_sad(long n) { SINK += sad(IN, 0, AUX, 0, (int)n, 1); }
static void c_variance(long n) {
  uint32_t sse;
  int sum;
  variance(IN, 0, AUX, 0, (int)n, 1, &sse, &sum);
  SINK += sse + (uint32_t)sum;
}
static void c_comp_avg(long n) { vpx_comp_avg_pred_c(OUT, IN, (int)n, 1, AUX, 0), SINK += OUT[n - 1]; }
static void s_comp_avg(long n) { vpx_comp_avg_pred_sse2(OUT, IN, (int)n, 1, AUX, 0), SINK += OUT[n - 1]; }
static void c_satd(long n) { SINK += (uint32_t)vpx_satd_c((const tran_low_t *)AUX, (int)n); }
static void s_satd(long n) { SINK += (uint32_t)vpx_satd_sse2((const tran_low_t *)AUX, (int)n); }
static void a_satd(long n) { SINK += (uint32_t)vpx_satd_avx2((const tran_low_t *)AUX, (int)n); }
static void s_intprocol(long n) { SINK += (uint16_t)vpx_int_pro_col_sse2(IN, (int)n); }
static const InterpKernel filt[1] = {{-1, 3, -10, 122, 18, -6, 2, 0}}; // 8-tap (outer taps non-zero)
static void a_conv8h(long n) {
  vpx_convolve8_horiz_avx2(IN + 8, 24, OUT, 16, filt, 0, 16, 0, 16, 16, (int)n), SINK += OUT[16 * n - 1];
}

const kernel KERNELS[] = {
  K("c_subtract", "vpx_subtract_block_c", 2, 2, 2048, 4096, prep, c_subtract),
  K("c_sad", "", 2, 0, 4096, 8192, prep, c_sad),
  K("c_variance", "", 2, 0, 4096, 8192, prep, c_variance),
  K("c_comp_avg", "vpx_comp_avg_pred_c", 2, 1, 4096, 8192, prep, c_comp_avg),
  K("s_comp_avg", "vpx_comp_avg_pred_sse2", 2, 1, 4096, 8192, prep, s_comp_avg),
  K("c_satd", "vpx_satd_c", 2, 0, 4096, 8192, prep, c_satd),
  K("s_satd", "vpx_satd_sse2", 2, 0, 4096, 8192, prep, s_satd),
  K("a_satd", "vpx_satd_avx2", 2, 0, 4096, 8192, prep, a_satd),
  K("s_intprocol", "vpx_int_pro_col_sse2", 1, 0, 4096, 8192, prep, s_intprocol),
  K("a_conv8h", "", 24, 16, 256, 512, prep, a_conv8h),
};
NK(KERNELS);
