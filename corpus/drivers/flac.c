/* SPDX-License-Identifier: MIT */ // FLAC (libFLAC, BSD-3-Clause): encoder/decoder DSP loops called directly (no cpu.c dispatch): LPC windowing, autocorrelation
// (C with lag 8, SSE2 lag 8), LPC residual from quantized coefficients (C order 8, C 64-bit "wide" order 12, SSE4.1 order 12,
// AVX2 16-bit order 8), LPC restore (C order 8), fixed predictors (residual order 2, restore order 3, best-order search C and
// SSE2), AVX2 partition sums at partition order 0 (one partition of n samples) and the slice-by-8 CRC-16 over 32-bit words, and
// the Connes apodization window (double arithmetic, no libm; most other windows call cosf per sample). Samples are int32 in a
// 14-bit range; the history of order samples sits before each buffer.
#include "harness.h"
#include "config.h"
#include "FLAC/ordinals.h"
#include "private/cpu.h"
#include "private/float.h"
#include "private/lpc.h"
#include "private/fixed.h"
#include "private/crc.h"
#include "private/stream_encoder.h"
#include "private/window.h"
static FLAC__int32 *D, *R;  // D: samples at IN + 64 (16 history samples before); R: OUT + 64 (history before, for restore)
static FLAC__real *W, *F;   // W: window (AUX); F: float samples for the autocorrelations (the same AUX floats)
static double autoc[16];
static float rbps[FLAC__MAX_FIXED_ORDER + 1];
static FLAC__uint64 psums[4];
static const FLAC__int32 Q[12] = {1180, -410, 260, -150, 96, -61, 40, -25, 17, -11, 7, -4};
static void prep(long n) {
  (void)n;
  FLAC__int32 *in = (FLAC__int32 *)IN, *out = (FLAC__int32 *)OUT;
  for (int i = 0; i < 16 + 2048; i++) { // smooth-ish 14-bit signal
    unsigned h = (unsigned)i * 2654435761u;
    in[i] = (FLAC__int32)((i * 37) % 1024) * 6 - 3072 + (FLAC__int32)((h >> 22) & 255) - 128;
  }
  for (int i = 0; i < 16; i++) out[i] = in[i];
  D = in + 16, R = out + 16;
  W = (FLAC__real *)AUX, F = (FLAC__real *)AUX;
  for (int i = 0; i < 2048; i++) W[i] = 0.5f + (float)((i * 53) % 97) / 256.0f;
}
// unit: one sample
static void r_window(long n) { FLAC__lpc_window_data(D, W, (FLAC__real *)(OUT + 64), (uint32_t)n); SINK += *(uint32_t *)(OUT + 64); }
static void r_autoc_c(long n) { FLAC__lpc_compute_autocorrelation(F, (uint32_t)n, 8, autoc); SINK += (uint64_t)autoc[3]; }
static void r_autoc_sse2(long n) { FLAC__lpc_compute_autocorrelation_intrin_sse2_lag_8(F, (uint32_t)n, 8, autoc); SINK += (uint64_t)autoc[3]; }
static void r_res_c(long n) { FLAC__lpc_compute_residual_from_qlp_coefficients(D, (uint32_t)n, Q, 8, 10, R); SINK += (uint32_t)R[5]; }
static void r_res_wide(long n) { FLAC__lpc_compute_residual_from_qlp_coefficients_wide(D, (uint32_t)n, Q, 12, 10, R); SINK += (uint32_t)R[5]; }
static void r_res_sse41(long n) { FLAC__lpc_compute_residual_from_qlp_coefficients_intrin_sse41(D, (uint32_t)n, Q, 12, 10, R); SINK += (uint32_t)R[5]; }
static void r_res16_avx2(long n) { FLAC__lpc_compute_residual_from_qlp_coefficients_16_intrin_avx2(D, (uint32_t)n, Q, 8, 10, R); SINK += (uint32_t)R[5]; }
static void r_restore(long n) { FLAC__lpc_restore_signal(D, (uint32_t)n, Q, 8, 10, R); SINK += (uint32_t)R[n - 1]; }
static void r_fres(long n) { FLAC__fixed_compute_residual(D, (uint32_t)n, 2, R); SINK += (uint32_t)R[5]; }
static void r_frestore(long n) { FLAC__fixed_restore_signal(D, (uint32_t)n, 3, R); SINK += (uint32_t)R[n - 1]; }
static void r_fbest_c(long n) { SINK += FLAC__fixed_compute_best_predictor(D, (uint32_t)n, rbps); }
static void r_fbest_sse2(long n) { SINK += FLAC__fixed_compute_best_predictor_intrin_sse2(D, (uint32_t)n, rbps); }
static void r_psums(long n) { FLAC__precompute_partition_info_sums_intrin_avx2(D, psums, (uint32_t)n, 0, 0, 0, 16); SINK += psums[0]; }
static void r_connes(long n) { FLAC__window_connes((FLAC__real *)(OUT + 64), (FLAC__int32)n); SINK += *(uint32_t *)(OUT + 64); }
static void r_crc(long n) { SINK += FLAC__crc16_update_words32((const FLAC__uint32 *)IN, (uint32_t)n, 0); }
const kernel KERNELS[] = {
  K("lpc_window_data", "FLAC__lpc_window_data", 4, 4, 1024, 2048, prep, r_window),
  K("lpc_autocorrelation_c_lag8", "FLAC__lpc_compute_autocorrelation", 4, 0, 1024, 2048, prep, r_autoc_c),
  K("lpc_autocorrelation_sse2_lag8", "FLAC__lpc_compute_autocorrelation_intrin_sse2_lag_8", 4, 0, 1024, 2048, prep, r_autoc_sse2),
  K("lpc_residual_c_o8", "FLAC__lpc_compute_residual_from_qlp_coefficients", 4, 4, 1024, 2048, prep, r_res_c),
  K("lpc_residual_wide_c_o12", "FLAC__lpc_compute_residual_from_qlp_coefficients_wide", 4, 4, 1024, 2048, prep, r_res_wide),
  K("lpc_residual_sse41_o12", "FLAC__lpc_compute_residual_from_qlp_coefficients_intrin_sse41", 4, 4, 1024, 2048, prep, r_res_sse41),
  K("lpc_residual_16_avx2_o8", "FLAC__lpc_compute_residual_from_qlp_coefficients_16_intrin_avx2", 4, 4, 1024, 2048, prep, r_res16_avx2),
  K("lpc_restore_signal_c_o8", "FLAC__lpc_restore_signal", 4, 4, 1024, 2048, prep, r_restore),
  K("fixed_residual_o2", "FLAC__fixed_compute_residual", 4, 4, 1024, 2048, prep, r_fres),
  K("fixed_restore_signal_o3", "FLAC__fixed_restore_signal", 4, 4, 1024, 2048, prep, r_frestore),
  K("fixed_best_predictor_c", "FLAC__fixed_compute_best_predictor", 4, 0, 1024, 2048, prep, r_fbest_c),
  K("fixed_best_predictor_sse2", "FLAC__fixed_compute_best_predictor_intrin_sse2", 4, 0, 1024, 2048, prep, r_fbest_sse2),
  K("partition_sums_avx2", "FLAC__precompute_partition_info_sums_intrin_avx2", 4, 0, 1024, 2048, prep, r_psums),
  K("window_connes", "FLAC__window_connes", 0, 4, 1024, 2048, prep, r_connes),
  K("crc16_update_words32", "FLAC__crc16_update_words32", 4, 0, 1024, 2048, prep, r_crc),
};
NK(KERNELS);
