/* SPDX-License-Identifier: MIT */ // opus (BSD-3-Clause), float build without run-time CPU detection: CELT pitch cross-correlation (C, SSE, AVX2+FMA), the SSE
// inner product and comb filter, fixed-point SILK DSP (biquad, 2x downsampler, analysis filter bank) and the float SILK inner
// product (C and AVX2). Each call: one loop of n units.
#include "harness.h"
#include "config.h"
#include "pitch.h"
#include "x86/pitch_sse.h"
#include "SigProc_FIX.h"
#include "SigProc_FLP.h"
double silk_inner_product_FLP_avx2(const silk_float *, const silk_float *, opus_int);
static float *X, *Y, *XC; // IN, IN + 8 KiB, OUT
static void r_xcorr_c(long n) { celt_pitch_xcorr_c(X, Y, XC, (int)n, 4, 0); SINK += *(uint32_t *)XC; }
static void r_xcorr_sse(long n) { float s[4] = {0, 0, 0, 0}; xcorr_kernel_sse(X, Y, s, (int)n); SINK += (uint64_t)s[0]; }
static void r_xcorr_avx2(long n) { celt_pitch_xcorr_avx2(X, Y, XC, (int)n, 8, 0); SINK += *(uint32_t *)XC; }
static void r_ip_sse(long n) { SINK += (uint64_t)celt_inner_prod_sse(X, Y, (int)n); }
static void r_comb_sse(long n) { comb_filter_const_sse(XC, Y + 64, 40, (int)n, 0.3f, 0.2f, 0.1f); SINK += *(uint32_t *)XC; }
static void r_flp_c(long n) { SINK += (uint64_t)silk_inner_product_FLP_c(X, Y, (int)n); }
static void r_flp_avx2(long n) { SINK += (uint64_t)silk_inner_product_FLP_avx2(X, Y, (int)n); }
// fixed point (opus_int16 / opus_int32); filter state reset each call
static const opus_int32 B_Q28[3] = {11086615, 22173230, 11086615}, A_Q28[2] = {-445916236, 220493696};
static void r_biquad(long n) { opus_int32 S[2] = {0, 0}; silk_biquad_alt_stride1((const opus_int16 *)IN, B_Q28, A_Q28, S, (opus_int16 *)OUT, (opus_int32)n); SINK += *(uint16_t *)OUT; }
static void r_down2(long n) { opus_int32 S[2] = {0, 0}; silk_resampler_down2(S, (opus_int16 *)OUT, (const opus_int16 *)IN, (opus_int32)(2 * n)); SINK += *(uint16_t *)OUT; }
static void r_anafb(long n) { opus_int32 S[2] = {0, 0}; silk_ana_filt_bank_1((const opus_int16 *)IN, S, (opus_int16 *)OUT, (opus_int16 *)(OUT + 8192), (opus_int32)(2 * n)); SINK += *(uint16_t *)OUT; }
static void prep_f(long n) {
  (void)n;
  X = (float *)IN, Y = (float *)(IN + 8192), XC = (float *)OUT;
  for (int i = 0; i < 4096; i++) X[i] = 0.25f + (float)((i * 37) % 101) / 128.0f; // X and Y (4096 floats from IN)
  for (int i = 0; i < 64; i++) XC[i] = 0;
}
static void prep_i(long n) {
  (void)n;
  opus_int16 *s = (opus_int16 *)IN;
  for (int i = 0; i < 8192; i++) s[i] = (opus_int16)(((i * 2654435761u) >> 19) & 0x3fff) - 0x2000;
}
// unit: one sample (bytes of IN / OUT per sample)
const kernel KERNELS[] = {
  K("pitch_xcorr_c", "celt_pitch_xcorr_c", 8, 0, 1024, 2048, prep_f, r_xcorr_c),
  K("xcorr_kernel_sse", "xcorr_kernel_sse", 8, 0, 1024, 2048, prep_f, r_xcorr_sse),
  K("pitch_xcorr_avx2", "celt_pitch_xcorr_avx2", 8, 0, 1024, 2048, prep_f, r_xcorr_avx2),
  K("inner_prod_sse", "celt_inner_prod_sse", 8, 0, 1024, 2048, prep_f, r_ip_sse),
  K("comb_filter_sse", "comb_filter_const_sse", 4, 4, 1024, 2048, prep_f, r_comb_sse),
  K("silk_ip_flp_c", "silk_inner_product_FLP_c", 8, 0, 1024, 2048, prep_f, r_flp_c),
  K("silk_ip_flp_avx2", "silk_inner_product_FLP_avx2", 8, 0, 1024, 2048, prep_f, r_flp_avx2),
  K("silk_biquad", "silk_biquad_alt_stride1", 2, 2, 2048, 4096, prep_i, r_biquad),
  K("silk_down2", "silk_resampler_down2", 4, 2, 1024, 2048, prep_i, r_down2),
  K("silk_ana_filt_bank", "silk_ana_filt_bank_1", 4, 4, 1024, 2048, prep_i, r_anafb),
};
NK(KERNELS);
