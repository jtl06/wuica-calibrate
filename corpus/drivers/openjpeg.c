/* SPDX-License-Identifier: MIT */ // openjpeg (BSD-2-Clause): multi-component transforms of mct.c (reversible integer and irreversible float, SSE2/SSE paths) and
// 9/7 forward-DWT lifting steps of dwt.c (static: dwt.c is included here, the rest of openjp2 is compiled as library objects).
// All kernels work in place, as in the library; the float ones run with FTZ/DAZ set (prep) so that repeated in-place calls cannot
// slow down on denormals.
#include "dwt.c"
#include "harness.h"
#include <xmmintrin.h>

static void prep(long n) {
  (void)n;
  _mm_setcsr(_mm_getcsr() | 0x8040); // FTZ | DAZ
}
#define I0 ((OPJ_INT32 *)IN)
#define I1 ((OPJ_INT32 *)OUT)
#define I2 ((OPJ_INT32 *)AUX)
#define F0 ((OPJ_FLOAT32 *)IN)
#define F1 ((OPJ_FLOAT32 *)OUT)
#define F2 ((OPJ_FLOAT32 *)AUX)
static void mct_enc(long n) { opj_mct_encode(I0, I1, I2, (OPJ_SIZE_T)n), SINK += (uint32_t)I2[n - 1]; }
static void mct_dec(long n) { opj_mct_decode(I0, I1, I2, (OPJ_SIZE_T)n), SINK += (uint32_t)I2[n - 1]; }
static void mct_enc_real(long n) { opj_mct_encode_real(F0, F1, F2, (OPJ_SIZE_T)n), SINK += (uint32_t)I2[n - 1]; }
static void mct_dec_real(long n) { opj_mct_decode_real(F0, F1, F2, (OPJ_SIZE_T)n), SINK += (uint32_t)I2[n - 1]; }
// horizontal 9/7 lifting on one interleaved row of n (low, high) pairs: fw = odd samples, fl = the first even sample
static void h97_step2(long n) {
  opj_dwt_encode_step2(F1, F1 + 1, (OPJ_UINT32)n, (OPJ_UINT32)n, opj_dwt_alpha), SINK += I1[2 * n - 1];
}
static void h97_step1(long n) {
  opj_dwt_encode_step1_combined(F1, (OPJ_UINT32)n, (OPJ_UINT32)n, opj_invK, opj_K), SINK += I1[2 * n - 1];
}
// vertical 9/7 lifting, 8 columns at a time (one opj_v8 = 8 floats per sample, 2 samples per step)
static void v97_step2(long n) {
  opj_v8dwt_encode_step2(F1, F1 + 16, (OPJ_UINT32)n, (OPJ_UINT32)n, opj_dwt_beta), SINK += I1[16 * n - 1];
}
static void v97_step1(long n) {
  opj_v8dwt_decode_step1_sse((opj_v8_t *)OUT, 0, (OPJ_UINT32)n, _mm_set1_ps(opj_K)), SINK += I1[16 * n - 1];
}

const kernel KERNELS[] = {
  K("mct_enc", "opj_mct_encode", 12, 12, 1024, 2048, prep, mct_enc),
  K("mct_dec", "opj_mct_decode", 12, 12, 1024, 2048, prep, mct_dec),
  K("mct_enc_real", "opj_mct_encode_real", 12, 12, 1024, 2048, prep, mct_enc_real),
  K("mct_dec_real", "opj_mct_decode_real", 12, 12, 1024, 2048, prep, mct_dec_real),
  K("h97_step2", "opj_dwt_encode_step2", 8, 8, 1024, 2048, prep, h97_step2),
  K("h97_step1", "", 8, 8, 1024, 2048, prep, h97_step1),
  K("v97_step2", "", 64, 64, 128, 256, prep, v97_step2),
  K("v97_step1_dec", "", 64, 64, 128, 256, prep, v97_step1),
};
NK(KERNELS);
